#include "phone.h"
#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <cJSON.h>
#include <esp_http_client.h>
#include "phone_page.h"

// The list of trusted web certificates built into the ESP32 software. Declared by hand
// because Arduino has its own file with the same name that hides it.
extern "C" esp_err_t esp_crt_bundle_attach(void* conf);

// ---- Shared with the drawing core. Only touch these while holding the lock. ----
static SemaphoreHandle_t lock;
static struct {
  Settings settings;
  bool settingsFromPhone = false;
  bool screenOpen = false;         // the PHONE instructions are showing
  Weather weather;
  PhoneInfo info;
} shared;
struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

// ---- Only used by the network task ----
static WebServer server(80);
static DNSServer dns;
static Preferences store;
static String ssid, pass, place, setupPass;
static double lat = 0, lon = 0;
static bool hasPlace = false, setupOn = false, wasOnline = false, weatherDue = true;
static uint32_t weatherAt = 0, joinAt = 0, setupIdleAt = 0;
static int weatherFails = 0;

// ---- Fetching from the internet ------------------------------------------
static esp_err_t collect(esp_http_client_event_t* e) {
  String* body = (String*)e->user_data;
  if (e->event_id == HTTP_EVENT_ON_DATA && body->length() + e->data_len < 16000)
    body->concat((const char*)e->data, e->data_len);
  return ESP_OK;
}

// Returns parsed JSON (free it with cJSON_Delete), or null if anything went wrong.
static cJSON* fetchJson(const String& url) {
  String body;
  esp_http_client_config_t cfg = {};
  cfg.url = url.c_str();
  cfg.event_handler = collect;
  cfg.user_data = &body;
  cfg.timeout_ms = 8000;
  cfg.buffer_size_tx = 1024;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;      // checks we really reached the right server
  esp_http_client_handle_t http = esp_http_client_init(&cfg);
  if (!http) return nullptr;
  esp_err_t err = esp_http_client_perform(http);
  int status = esp_http_client_get_status_code(http);
  esp_http_client_cleanup(http);
  if (err != ESP_OK || status != 200) {
    Serial.printf("Fetch failed: %s, status %d\n", esp_err_to_name(err), status);
    return nullptr;
  }
  return cJSON_Parse(body.c_str());
}

static float number(cJSON* object, const char* key, float fallback = 0) {
  cJSON* v = cJSON_GetObjectItem(object, key);
  return cJSON_IsNumber(v) ? (float)v->valuedouble : fallback;
}
static float highest(cJSON* object, const char* key) {
  float best = 0;
  cJSON* v;
  cJSON_ArrayForEach(v, cJSON_GetObjectItem(object, key))
    if (cJSON_IsNumber(v)) best = max(best, (float)v->valuedouble);
  return best;
}

static bool fetchWeather() {
  cJSON* root = fetchJson("https://api.open-meteo.com/v1/forecast?latitude=" + String(lat, 2) + "&longitude=" + String(lon, 2) +
      "&current=temperature_2m,apparent_temperature,weather_code,wind_speed_10m"
      "&hourly=precipitation_probability,uv_index&forecast_hours=6&timezone=auto");
  cJSON* now = cJSON_GetObjectItem(root, "current");
  cJSON* soon = cJSON_GetObjectItem(root, "hourly");
  bool ok = cJSON_IsNumber(cJSON_GetObjectItem(now, "temperature_2m"));
  if (ok) {
    Weather w;
    w.ready = true;
    // The screen font has no accents, so leave out anything it cannot draw.
    int n = 0;
    for (char ch : place) if (ch >= ' ' && ch <= '~' && n < (int)sizeof(w.place) - 2) w.place[n++] = ch;
    w.place[n] = 0;
    w.temp = number(now, "temperature_2m");
    w.feels = number(now, "apparent_temperature", w.temp);
    w.code = (int)number(now, "weather_code");
    w.wind = number(now, "wind_speed_10m");
    w.rain = (int)highest(soon, "precipitation_probability");
    w.uv = highest(soon, "uv_index");
    Guard g;
    shared.weather = w;
  }
  cJSON_Delete(root);
  Serial.println(ok ? "Weather updated" : "Weather update failed");
  return ok;
}

// ---- The phone page --------------------------------------------------------
static void sendJson(cJSON* root, int status = 200) {
  char* text = cJSON_PrintUnformatted(root);
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json", text ? text : "{}");
  cJSON_free(text);
  cJSON_Delete(root);
}
static void sendOk() { server.send(200, "application/json", "{\"ok\":true}"); }
static void sendError(const char* why) {
  cJSON* r = cJSON_CreateObject();
  cJSON_AddStringToObject(r, "error", why);
  sendJson(r, 400);
}

// Our page adds this header to every change. Other websites open on the phone
// cannot, so they cannot change the tracker behind your back.
static bool fromOurPage() {
  if (server.hasHeader("X-Tracker")) return true;
  server.send(403, "text/plain", "Forbidden");
  return false;
}

static void apiState() {
  cJSON* r = cJSON_CreateObject();
  bool online = WiFi.status() == WL_CONNECTED;
  cJSON_AddBoolToObject(r, "online", online);
  cJSON_AddBoolToObject(r, "joining", !online && joinAt && millis() - joinAt < 20000);
  cJSON_AddStringToObject(r, "wifi", ssid.c_str());
  cJSON_AddStringToObject(r, "address", online ? WiFi.localIP().toString().c_str() : "");
  cJSON_AddStringToObject(r, "place", hasPlace ? place.c_str() : "");
  Guard g;
  cJSON_AddBoolToObject(r, "background", shared.settings.background);
  cJSON_AddBoolToObject(r, "balance", shared.settings.balance);
  cJSON_AddBoolToObject(r, "fahrenheit", shared.settings.fahrenheit);
  const Weather& w = shared.weather;
  cJSON_AddBoolToObject(r, "hasWeather", w.ready);
  if (w.ready) {
    cJSON_AddNumberToObject(r, "temp", w.temp);
    cJSON_AddStringToObject(r, "sky", weatherName(w.code));
    cJSON_AddStringToObject(r, "advice", weatherAdvice(w));
  }
  sendJson(r);
}

static void apiScan() {
  cJSON* list = cJSON_CreateArray();
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n && i < 20; i++)
    if (WiFi.SSID(i).length()) cJSON_AddItemToArray(list, cJSON_CreateString(WiFi.SSID(i).c_str()));
  WiFi.scanDelete();
  sendJson(list);
}

static void join() {
  if (!ssid.length()) return;
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  joinAt = millis();
}

static void apiWifi() {
  if (!fromOurPage()) return;
  String s = server.arg("ssid"), p = server.arg("pass");
  if (!s.length() || s.length() > 32) return sendError("Choose a Wi-Fi network");
  if (p.length() && (p.length() < 8 || p.length() > 63)) return sendError("Wi-Fi passwords have 8 to 63 characters");
  ssid = s; pass = p;
  store.putString("ssid", ssid);
  store.putString("pass", pass);
  sendOk();
  delay(200);                        // let the reply leave before the radio changes channel
  WiFi.disconnect();
  join();
}

static void apiForget() {
  if (!fromOurPage()) return;
  store.remove("ssid"); store.remove("pass");
  ssid = pass = "";
  sendOk();
  delay(200);
  WiFi.disconnect();
  joinAt = 0;
}

static String urlEncode(const String& s) {
  String out;
  char hex[4];
  for (unsigned char c : s)
    if (isalnum(c)) out += (char)c;
    else { snprintf(hex, sizeof hex, "%%%02X", c); out += hex; }
  return out;
}

static void apiSearch() {
  String q = server.arg("q");
  if (q.length() < 2 || q.length() > 60) return sendError("Type a town or city");
  if (WiFi.status() != WL_CONNECTED) return sendError("Connect to Wi-Fi first");
  cJSON* found = fetchJson("https://geocoding-api.open-meteo.com/v1/search?count=6&language=en&format=json&name=" + urlEncode(q));
  if (!found) return sendError("Could not search. Try again");
  cJSON *list = cJSON_CreateArray(), *f;
  cJSON_ArrayForEach(f, cJSON_GetObjectItem(found, "results")) {
    cJSON* item = cJSON_CreateObject();
    for (const char* key : {"name", "admin1", "country"}) {
      cJSON* v = cJSON_GetObjectItem(f, key);
      cJSON_AddStringToObject(item, key, cJSON_IsString(v) ? v->valuestring : "");
    }
    cJSON_AddNumberToObject(item, "lat", number(f, "latitude"));
    cJSON_AddNumberToObject(item, "lon", number(f, "longitude"));
    cJSON_AddItemToArray(list, item);
  }
  cJSON_Delete(found);
  sendJson(list);
}

static void apiPlace() {
  if (!fromOurPage()) return;
  String name = server.arg("name");
  double la = server.arg("lat").toDouble(), lo = server.arg("lon").toDouble();
  if (!name.length() || name.length() > 60 || !(fabs(la) <= 90) || !(fabs(lo) <= 180)) return sendError("That place did not work");
  place = name; lat = la; lon = lo; hasPlace = true;
  store.putString("place", place);
  store.putDouble("lat", lat);
  store.putDouble("lon", lon);
  { Guard g; shared.weather = Weather(); }          // do not show the old town's weather
  weatherDue = true;
  weatherFails = 0;
  sendOk();
}

static void apiSettings() {
  if (!fromOurPage()) return;
  {
    Guard g;
    Settings& s = shared.settings;
    if (server.hasArg("background")) s.background = server.arg("background") == "1";
    if (server.hasArg("balance")) s.balance = server.arg("balance") == "1";
    if (server.hasArg("fahrenheit")) s.fahrenheit = server.arg("fahrenheit") == "1";
    shared.settingsFromPhone = true;
  }
  sendOk();
}

// ---- The setup Wi-Fi: only on while it is needed --------------------------------
static void setupWifi(bool on) {
  if (on == setupOn) return;
  setupOn = on;
  if (on) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(SETUP_WIFI, setupPass.c_str(), 1, 0, 2);
    dns.start(53, "*", WiFi.softAPIP());            // any address leads to our page
    setupIdleAt = millis();
  } else {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
  }
  Serial.printf("Setup Wi-Fi %s\n", on ? "on" : "off");
}

static void task(void*) {
  store.begin("phone");
  ssid = store.getString("ssid");
  pass = store.getString("pass");
  place = store.getString("place");
  lat = store.getDouble("lat");
  lon = store.getDouble("lon");
  hasPlace = place.length() > 0;

  WiFi.persistent(false);
  WiFi.setHostname(DEVICE_NAME);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  // Every board gets its own random setup password, made once.
  setupPass = store.getString("setup");
  if (setupPass.length() != 8) {
    setupPass = "";
    for (int i = 0; i < 8; i++) setupPass += (char)('0' + esp_random() % 10);
    store.putString("setup", setupPass);
  }
  { Guard g; strlcpy(shared.info.setupPass, setupPass.c_str(), sizeof shared.info.setupPass); }
  join();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PHONE_PAGE); });
  server.on("/api/state", HTTP_GET, apiState);
  server.on("/api/scan", HTTP_GET, apiScan);
  server.on("/api/search", HTTP_GET, apiSearch);
  server.on("/api/wifi", HTTP_POST, apiWifi);
  server.on("/api/forget", HTTP_POST, apiForget);
  server.on("/api/place", HTTP_POST, apiPlace);
  server.on("/api/settings", HTTP_POST, apiSettings);
  server.onNotFound([] {                            // makes phones offer to open the page
    if (!setupOn) { server.send(404, "text/plain", "Not found"); return; }
    server.sendHeader("Location", "http://192.168.4.1/");
    server.send(302, "text/plain", "");
  });
  static const char* headers[] = {"X-Tracker"};
  server.collectHeaders(headers, 1);
  server.begin();

  for (;;) {
    uint32_t now = millis();
    bool online = WiFi.status() == WL_CONNECTED, screen;
    {
      Guard g;
      screen = shared.screenOpen;
      shared.info.online = online;
      strlcpy(shared.info.wifi, online ? ssid.c_str() : "", sizeof shared.info.wifi);
      strlcpy(shared.info.address, online ? WiFi.localIP().toString().c_str() : "", sizeof shared.info.address);
    }
    if (online && !wasOnline) {
      Serial.printf("Online: http://%s.local or http://%s\n", DEVICE_NAME, WiFi.localIP().toString().c_str());
      MDNS.end();
      if (MDNS.begin(DEVICE_NAME)) MDNS.addService("http", "tcp", 80);
      weatherDue = true;
    }
    wasOnline = online;
    if (!online && ssid.length() && now - joinAt > 30000 && !(setupOn && WiFi.softAPgetStationNum())) join();

    // Turn the setup Wi-Fi on from the PHONE screen; off a minute after the last use.
    if (screen && !online) setupWifi(true);
    if (setupOn) {
      if ((screen && !online) || WiFi.softAPgetStationNum()) setupIdleAt = now;
      else if (now - setupIdleAt > 60000) setupWifi(false);
      dns.processNextRequest();
    }

    // After a failure wait a little longer each time, up to the normal interval.
    uint32_t wait = weatherFails ? min<uint32_t>(15000u << min(weatherFails - 1, 6), WEATHER_EVERY_MS) : WEATHER_EVERY_MS;
    if (online && hasPlace && (weatherDue || now - weatherAt > wait)) {
      weatherFails = fetchWeather() ? 0 : weatherFails + 1;
      weatherDue = false;
      weatherAt = millis();
    }
    // Weather more than two hours old is worse than none.
    if (weatherFails && now - weatherAt < 0x7FFFFFFF) {
      static uint32_t goodAt = 0;
      if (weatherFails == 1) goodAt = weatherAt;
      if (now - goodAt > 7200000) { Guard g; shared.weather.ready = false; }
    }
    server.handleClient();
    delay(5);
  }
}

void phoneBegin(const Settings& settings) {
  lock = xSemaphoreCreateMutex();
  shared.settings = settings;
  xTaskCreatePinnedToCore(task, "phone", 12 * 1024, nullptr, 1, nullptr, 0);
}

bool phoneSync(App& app) {
  if (xSemaphoreTake(lock, 0) != pdTRUE) return false;   // busy: try again next frame
  bool changed = shared.settingsFromPhone;
  if (changed) app.settings = shared.settings; else shared.settings = app.settings;
  shared.settingsFromPhone = false;
  shared.screenOpen = app.mode == App::PHONE;
  app.weather = shared.weather;
  app.phone = shared.info;
  xSemaphoreGive(lock);
  return changed;
}
