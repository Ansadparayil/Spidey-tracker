// Connects the hardware (src/board) to the tracker (src/app).
#include <Arduino.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include "app/app.h"
#include "app/balance.h"
#include "app/shake.h"
#include "board/display.h"
#include "board/phone.h"
#include "board/sensors.h"

static App app;
static ShakeDetector shake;
static Balance balance;
static Preferences saved;              // small storage that survives power-off

static void stop(const char* why) {
  for (;;) { Serial.println(why); delay(2000); }
}

// Fast internal memory if there is room, otherwise the big PSRAM chip.
static void* memory(size_t bytes, bool fast) {
  void* p = fast ? heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : nullptr;
  if (!p) p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  if (!p) stop("Out of memory. Is PSRAM enabled?");
  return p;
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);            // never wait for a computer that is not there
  delay(300);
  if (!displayBegin()) stop("Display failed to start");
  sensorsBegin();
  srand(esp_random());

  size_t canvasBytes = CANVAS * CANVAS * sizeof(uint16_t);
  app.begin((uint16_t*)memory(canvasBytes, true), (uint16_t*)memory(canvasBytes, false),
            (uint8_t*)memory(MapView::bytesNeeded(), false), millis());
  saved.begin("tracker");
  app.settings.background = saved.getBool("background", true);
  app.settings.balance = saved.getBool("balance", false);
  app.settings.fahrenheit = saved.getBool("fahrenheit", false);
  app.frame({false, 0, 0, false}, millis());
  displayShow(app.view.px);
  displayBrightness(BRIGHTNESS);
  phoneBegin(app.settings);
}

void loop() {
  uint32_t now = millis();
  Settings before = app.settings;
  phoneSync(app);                      // weather in, settings both ways

  float ax, ay, az;
  Input in = {};
  if (accelRead(ax, ay, az)) {
    in.shake = shake.feed(ax, ay, az, now);
    balance.feed(ax, ay, az);
  }
  displayTurn(app.settings.balance ? balance.angle - SCREEN_ROTATION : 0);

  int px, py;
  in.down = touchRead(px, py);
  displayToCanvas(px, py, in.x, in.y); // undo any turn, so taps land where you see things

  app.frame(in, now);
  if (app.settings != before) {
    saved.putBool("background", app.settings.background);
    saved.putBool("balance", app.settings.balance);
    saved.putBool("fahrenheit", app.settings.fahrenheit);
  }
  displayShow(app.view.px);

  static uint32_t frames = 0, since = 0;
  frames++;
  if (now - since >= 5000) {
    Serial.printf("%.1f fps, free memory %u KB\n", frames * 1000.0f / (now - since), ESP.getFreeHeap() / 1024);
    frames = 0; since = now;
  }
}
