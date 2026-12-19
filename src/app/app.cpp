#include "app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include "../generated/sprites.h"

static const int MID = CANVAS / 2;

// A shake shows one of these at random. Add more to assets/sprites.json, then list them here.
static const Sprite* const DIZZY_CAST[] = {&SPRITE_DIZZY_UNMASKED, &SPRITE_DIZZY_IRON};
static const int DIZZY_COUNT = sizeof(DIZZY_CAST) / sizeof(DIZZY_CAST[0]);
static const int RADAR_X = 170, RADAR_Y = 174, RADAR_R = 23;

// How far from the centre a visitor rests, and how fast they slide in.
static const int PEEK_R = 88, PEEK_SLIDE = 350;

// The name plate at the top. It grows to fit the name. Long names sit lower,
// where the round screen is wider. Tapping it opens the menu.
static const int PLATE_W = std::max<int>(80, (sizeof(HERO_NAME) - 1) * 6 + 24);
static const int PLATE_Y = PLATE_W > 84 ? 18 : 12, PLATE_H = 17;

// The drop-down menu. To add a switch: add it to struct Settings in app.h, then add a line here.
// A line with no value opens the phone screen instead.
struct MenuItem { const char* label; bool Settings::*value; };
static const MenuItem MENU[] = {
  {"BACKGROUND", &Settings::background},
  {"BALANCE", &Settings::balance},
  {"PHONE", nullptr},
};
static const int MENU_ITEMS = sizeof(MENU) / sizeof(MENU[0]);
static const int MENU_W = 124, MENU_Y = PLATE_Y + PLATE_H + 4, MENU_ROW = 26, MENU_H = MENU_ITEMS * MENU_ROW + 6;

static uint16_t ageColour(uint32_t age) {
  return age < FRESH_MS ? col::red : age < RECENT_MS ? col::green : col::grey;
}

void App::begin(uint16_t* canvas, uint16_t* spareMem, uint8_t* mapMemory, uint32_t ms) {
  view.px = canvas;
  spare.px = spareMem;
  now = last = ms;
  map.begin(mapMemory);
  // Start with a few sightings of different ages so the map is not empty.
  static const uint32_t ages[] = {5000, 60000, 130000, 70000, 200000};
  for (int i = 0; i < 5; i++) {
    int s = i * 5 % city.nSpots;
    seen[s] = {true, ms - ages[i]};
  }
  nextNew = ms + NEW_SIGHTING_MS / 2;
}

void App::frame(const Input& in, uint32_t ms) {
  float frames = std::min<uint32_t>(ms - last, 100) / 16.7f;   // 1.0 at 60 fps
  last = now = ms;

  if ((int32_t)(ms - nextNew) >= 0) { addSighting(); nextNew = ms + NEW_SIGHTING_MS; }
  if (in.shake) {
    if (mode == PHONE) {}                                  // leave the instructions up
    else if (mode == DIZZY) { if (!closeAt) sceneAt = std::max(sceneAt, ms - 1000); }   // keep him spinning
    else open(DIZZY, MID, MID);
  }
  touch(in, frames);
  map.step(frames);

  if (mode == MAP) { drawMap(view); drawPeek(view); drawMenu(view); return; }

  uint32_t t = ms - sceneAt;
  if (mode != PHONE && !closeAt && t > (mode == POP ? POP_MS : DIZZY_MS)) closeAt = ms;
  float k = std::min(1.0f, t / (float)IRIS_MS);
  if (closeAt) k = 1 - (ms - closeAt) / (float)IRIS_MS;
  if (closeAt && k <= 0) {
    if (mode == DIZZY && rand() % 100 < PEEK_CHANCE) startPeek();
    mode = MAP; closeAt = 0;
    drawMap(view);
    return;
  }

  bool overMap = mode == POP && !popBackground;      // no scene: he drops in over the live map
  if (overMap) drawMap(view);
  if (mode == POP) drawPop(view, t);
  else if (mode == DIZZY) drawDizzy(view, t);
  else drawPhone(view);
  if (k < 1 && !overMap) {                  // circle wipe: map outside, scene inside
    drawMap(spare);
    float r = k * k * 235;
    for (int y = 0; y < CANVAS; y++) {
      float d = r * r - (y - irisY) * (y - irisY);
      int half = d > 0 ? (int)sqrtf(d) : -1;
      int a = std::min(std::max(irisX - half, 0), CANVAS), b = std::max(std::min(irisX + half + 1, CANVAS), 0);
      if (half < 0) a = b = CANVAS;
      memcpy(view.px + y * CANVAS, spare.px + y * CANVAS, a * 2);
      memcpy(view.px + y * CANVAS + b, spare.px + y * CANVAS + b, (CANVAS - b) * 2);
    }
    if (r > 2) view.ring(irisX, irisY, (int)r, col::glow);
  }
}

// ---- Touch ---------------------------------------------------------------
void App::touch(const Input& in, float frames) {
  if (in.down && !down) {
    startX = lastX = in.x; startY = lastY = in.y;
    downAt = now; moved = false; vx = vy = 0;
    if (mode == MAP) map.grab();
  } else if (in.down) {
    int dx = in.x - lastX, dy = in.y - lastY;
    if (!moved && abs(in.x - startX) + abs(in.y - startY) > TAP_SLOP) moved = true;
    if (moved && mode == MAP) {
      map.drag(dx, dy);
      float f = std::max(frames, 0.2f);
      vx = vx * 0.6f + dx / f * 0.4f;
      vy = vy * 0.6f + dy / f * 0.4f;
    }
    if (moved) { lastX = in.x; lastY = in.y; }
  } else if (down) {
    map.release(moved ? vx : 0, moved ? vy : 0);
    if (!moved && now - downAt < TAP_TIME_MS) tap(startX, startY);
  }
  down = in.down;
}

void App::tap(int x, int y) {
  if (mode != MAP) {
    if (!closeAt && now - sceneAt > IRIS_MS) closeAt = now;
    return;
  }
  if (tapMenu(x, y)) return;
  int px = x - peekX, py = y - peekY;                       // tap the visitor or the card: they duck out
  bool onCard = peekWeather && y > 150 && y < 196 && abs(x - MID) < 76;
  if (peekOn && (onCard || px * px + py * py < 50 * 50)) {
    if (now - peekAt < peekTime() - PEEK_SLIDE) peekAt = now - (peekTime() - PEEK_SLIDE);
    return;
  }
  bool onAlert = alertSpot >= 0 && now - alertAt < ALERT_MS && y > 36 && y < 72 && abs(x - MID) < 70;
  if (onAlert) { map.centreOn(city.spots[alertSpot].x, city.spots[alertSpot].y); alertSpot = -1; return; }

  int dx = x - RADAR_X, dy = y - RADAR_Y;
  if (dx * dx + dy * dy <= RADAR_R * RADAR_R) {
    int s = newest();
    if (s >= 0) map.centreOn(city.spots[s].x, city.spots[s].y);
    return;
  }
  int best = -1, bestD = BADGE_HIT * BADGE_HIT + 1;
  for (int i = 0; i < city.nSpots; i++) {
    if (!seen[i].on) continue;
    int ex = city.spots[i].x - (int)lroundf(map.x) - x, ey = city.spots[i].y - (int)lroundf(map.y) - y;
    if (ex * ex + ey * ey < bestD) { bestD = ex * ex + ey * ey; best = i; }
  }
  if (best >= 0) { spot = best; open(POP, x, y); }
}

// Returns true if the tap belonged to the menu.
bool App::tapMenu(int x, int y) {
  bool onPlate = abs(x - MID) <= PLATE_W / 2 + 4 && y <= PLATE_Y + PLATE_H + 3;
  if (onPlate) { menuOn = !menuOn; menuAt = now; return true; }
  if (!menuOn) return false;
  int row = (y - MENU_Y - 3) / MENU_ROW;
  bool inside = abs(x - MID) <= MENU_W / 2 && y >= MENU_Y && y < MENU_Y + MENU_H;
  if (inside) {
    const MenuItem& item = MENU[std::min(std::max(row, 0), MENU_ITEMS - 1)];
    if (item.value) settings.*item.value = !(settings.*item.value);
    else open(PHONE, x, y);
  } else menuOn = false;                                    // tap anywhere else to close it
  return true;
}

void App::open(Mode m, int x, int y) {
  mode = m; sceneAt = now; closeAt = 0; irisX = x; irisY = y;
  peekOn = menuOn = false;
  popBackground = settings.background;
  if (m == DIZZY) dizzyWho = rand() % DIZZY_COUNT;
}

// ---- Sightings -----------------------------------------------------------
int App::newest() const {
  int best = -1;
  for (int i = 0; i < city.nSpots; i++)
    if (seen[i].on && (best < 0 || now - seen[i].born < now - seen[best].born)) best = i;
  return best;
}

void App::addSighting() {
  int on = 0, oldest = -1;
  for (int i = 0; i < city.nSpots; i++)
    if (seen[i].on) { on++; if (oldest < 0 || now - seen[i].born > now - seen[oldest].born) oldest = i; }
  if (on >= city.nSpots * 2 / 3) seen[oldest].on = false;   // keep some places free
  int s = rand() % city.nSpots;
  while (seen[s].on) s = (s + 1) % city.nSpots;
  seen[s] = {true, now};
  alertSpot = s; alertAt = now;
}

// ---- Drawing: the map screen ---------------------------------------------
void App::drawMap(Canvas& c) {
  map.draw(c);
  int ox = (int)lroundf(map.x), oy = (int)lroundf(map.y), fresh = newest();
  for (int pass = 0; pass < 2; pass++)               // newest badge goes on top
    for (int i = 0; i < city.nSpots; i++) {
      if (!seen[i].on || (i == fresh) != (pass == 1)) continue;
      int x = city.spots[i].x - ox, y = city.spots[i].y - oy;
      if (x < -40 || y < -40 || x > CANVAS + 40 || y > CANVAS + 40) continue;
      uint32_t age = now - seen[i].born;
      uint16_t face = ageColour(age);
      if (age < FRESH_MS) {                          // pulse: two widening rings
        for (int k = 0; k < 2; k++) c.ring(x, y, 13 + (now / 40 + k * 10) % 20, face);
      }
      int drop = age < 300 ? (int)(300 - age) / 12 : 0;   // a new badge falls into place
      const Sprite& badge = age < FRESH_MS ? SPRITE_BADGE_FRESH : age < RECENT_MS ? SPRITE_BADGE_RECENT : SPRITE_BADGE_OLD;
      c.sprite(badge, 0, x, y - drop);
    }
  drawHud(c);
}

void App::drawHud(Canvas& c) {
  // Arrow on the rim that points to the newest sighting when it is off screen.
  int s = newest();
  if (s >= 0) {
    float dx = city.spots[s].x - map.x - MID, dy = city.spots[s].y - map.y - MID, d = sqrtf(dx * dx + dy * dy);
    if (d > 108) {
      dx /= d; dy /= d;
      int bob = (now / 250) % 2;
      for (int edge = 1; edge >= 0; edge--)            // dark outline first, then the arrow
        for (float k = 0; k <= 10; k += 0.5f)
          for (float w = -k * 0.7f; w <= k * 0.7f; w += 0.5f) {
            int x = MID + (int)lroundf(dx * (104 + bob - k) - dy * w);
            int y = MID + (int)lroundf(dy * (104 + bob - k) + dx * w);
            c.rect(x - edge, y - edge, 1 + 2 * edge, 1 + 2 * edge, edge ? col::ink : col::glow);
          }
    }
  }

  // Bezel: everything outside radius 112, with a thin amber line and ticks.
  for (int y = 0; y < CANVAS; y++) {
    int d = 112 * 112 - (y - MID) * (y - MID), half = d > 0 ? (int)sqrtf(d) : 0;
    c.hline(0, MID - half - 1, y, col::plum);
    c.hline(MID + half + 1, CANVAS - 1, y, col::plum);
  }
  c.ring(MID, MID, 112, col::amber);
  for (int k = 0; k < 60; k++) {
    float a = k * (float)M_PI / 30, ca = cosf(a), sa = sinf(a);
    int len = k % 5 ? 2 : 5;
    c.line(MID + (int)(ca * 111), MID + (int)(sa * 111), MID + (int)(ca * (111 - len)), MID + (int)(sa * (111 - len)), col::amber);
  }

  // Name plate, with a little arrow underneath to show that it pulls down
  for (int i = 0; i < 4; i++) c.hline(MID - 5 + i, MID + 5 - i, PLATE_Y + PLATE_H + i, col::amber);
  c.panel(MID - PLATE_W / 2, PLATE_Y, PLATE_W, PLATE_H, col::plum, col::amber);
  c.text(MID - 4, PLATE_Y + 5, HERO_NAME, col::cream);
  c.disc(MID + PLATE_W / 2 - 9, PLATE_Y + 8, 2, (now / 500) % 2 ? col::glow : col::rust);

  // Radar: the whole city, with the part you are looking at boxed
  c.disc(RADAR_X, RADAR_Y, RADAR_R + 2, col::amber);
  c.disc(RADAR_X, RADAR_Y, RADAR_R, col::ink);
  c.ring(RADAR_X, RADAR_Y, RADAR_R / 2, col::plum);
  c.line(RADAR_X - RADAR_R, RADAR_Y, RADAR_X + RADAR_R, RADAR_Y, col::plum);
  c.line(RADAR_X, RADAR_Y - RADAR_R, RADAR_X, RADAR_Y + RADAR_R, col::plum);
  float a = now / 500.0f;
  c.line(RADAR_X, RADAR_Y, RADAR_X + (int)(cosf(a) * RADAR_R), RADAR_Y + (int)(sinf(a) * RADAR_R), col::teal);
  float k = RADAR_R * 1.35f / city.w;
  int bx = RADAR_X + (int)((map.x - city.w / 2) * k), by = RADAR_Y + (int)((map.y - city.h / 2) * k), bw = (int)(CANVAS * k);
  c.line(bx, by, bx + bw, by, col::grey); c.line(bx, by + bw, bx + bw, by + bw, col::grey);
  c.line(bx, by, bx, by + bw, col::grey); c.line(bx + bw, by, bx + bw, by + bw, col::grey);
  for (int i = 0; i < city.nSpots; i++)
    if (seen[i].on)
      c.rect(RADAR_X + (int)((city.spots[i].x - city.w / 2) * k), RADAR_Y + (int)((city.spots[i].y - city.h / 2) * k),
             2, 2, ageColour(now - seen[i].born));

  // Alert card: drops in, waits, lifts away
  uint32_t t = now - alertAt;
  if (alertSpot >= 0 && t < ALERT_MS) {
    float in = std::min(1.0f, std::min(t, ALERT_MS - t) / 220.0f);
    int y = 38 - (int)((1 - in) * 34);
    const char* name = city.spots[alertSpot].name;
    int w = std::max(92, (int)strlen(name) * 6 + 18);
    c.panel(MID - w / 2, y, w, 32, col::amber, col::ink);
    c.text(MID, y + 6, "NEW SIGHTING", col::rust);
    c.text(MID, y + 18, name, col::ink);
  }
}

void App::drawMenu(Canvas& c) {
  float k = std::min(1.0f, (now - menuAt) / 160.0f);
  if (!menuOn) k = 1 - k;
  if (k <= 0 || (!menuOn && !menuAt)) return;
  c.panel(MID - MENU_W / 2, MENU_Y, MENU_W, std::max(8, (int)(MENU_H * k)), col::plum, col::amber);
  if (k < 1) return;                                        // words appear once it is fully open
  for (int i = 0; i < MENU_ITEMS; i++) {
    int y = MENU_Y + 3 + i * MENU_ROW + MENU_ROW / 2;
    c.text(MID - MENU_W / 2 + 8 + (int)strlen(MENU[i].label) * 3, y - 3, MENU[i].label, col::cream);
    int sx = MID + 36;                                      // the switch
    if (!MENU[i].value) {
      c.panel(sx - 17, y - 8, 34, 16, col::ink, col::amber);
      c.text(sx, y - 3, phone.online ? "ON" : "SET", col::glow);
      continue;
    }
    bool on = settings.*MENU[i].value;
    c.panel(sx - 17, y - 8, 34, 16, on ? rgb(30, 110, 80) : col::ink, on ? col::green : col::grey);
    c.disc(on ? sx + 9 : sx - 9, y - 1, 4, on ? col::cream : col::grey);
    c.text(on ? sx - 5 : sx + 5, y - 3, on ? "ON" : "OFF", on ? col::cream : col::grey);
  }
}

// After a shake a visitor leans in from a random side, then slides back out.
void App::startPeek() {
  peekOn = true; peekAt = now;
  visitor = VISITORS_COUNT < 2 || rand() % 100 < GWEN_CHANCE ? 0 : 1 + rand() % (VISITORS_COUNT - 1);
  peekWeather = weather.ready;
  // The weather card sits at the bottom, so weather visitors come from the sides or the top.
  peekFrom = peekWeather ? 170 + rand() % 200 : rand() % 360;
  float a = peekFrom * (float)M_PI / 180;
  peekX = MID + (int)(cosf(a) * PEEK_R);
  peekY = MID + (int)(sinf(a) * PEEK_R);
}

void App::drawPeek(Canvas& c) {
  if (!peekOn) return;
  uint32_t t = now - peekAt, stay = peekTime();
  if (t >= stay) { peekOn = false; return; }
  float in = std::min(1.0f, std::min<uint32_t>(t, stay - t) / (float)PEEK_SLIDE);
  in = 1 - (1 - in) * (1 - in);
  float away = (1 - in) * 125 + (in == 1 ? 2 * sinf(t / 260.0f) : 0);     // slides outwards, then bobs
  float a = peekFrom * (float)M_PI / 180;
  // Feet point at the edge: upright from the bottom, upside down from the top, and a
  // friendly lean (not flat on their side) from the left or right.
  float turn = 90 - peekFrom + 35 * sinf((peekFrom - 90) * (float)M_PI / 180);
  const Sprite& who = *VISITORS[visitor];
  c.spriteTurned(who, who.frameAt(t), peekX + (int)(cosf(a) * away), peekY + (int)(sinf(a) * away),
                 VISITOR_SIZE, -turn);

  if (!peekWeather || in < 1) return;
  char line[32];
  int degrees = (int)lroundf(settings.fahrenheit ? weather.temp * 1.8f + 32 : weather.temp);
  snprintf(line, sizeof line, "%d%c %s", degrees, settings.fahrenheit ? 'F' : 'C', weatherName(weather.code));
  const char* advice = weatherAdvice(weather);
  int w = std::max(std::max(strlen(weather.place), strlen(line)), strlen(advice)) * 6 + 16;
  c.panel(MID - w / 2, 151, w, 43, col::plum, col::amber);
  c.text(MID, 157, weather.place, col::cream);
  c.text(MID, 169, line, col::glow);
  c.text(MID, 181, advice, col::cream);
}

// ---- Drawing: the two scenes ----------------------------------------------
static void caption(Canvas& c, const char* a, const char* b) {
  int w = std::max((int)strlen(a), (int)strlen(b)) * 6 + 16;
  c.panel(MID - w / 2, 172, w, 32, col::plum, col::amber);
  c.text(MID, 178, a, col::glow);
  c.text(MID, 190, b, col::cream);
}

static void drawNightCity(Canvas& c, uint32_t t) {
  c.fill(col::night);
  int r = 74 + (int)(3 * sinf(t / 300.0f));               // lantern-lit moon
  c.disc(MID, 92, r + 14, rgb(40, 28, 60));
  c.disc(MID, 92, r + 6, rgb(84, 50, 78));
  c.disc(MID, 92, r, rgb(226, 148, 74));
  c.disc(MID, 92, r - 8, rgb(244, 180, 92));
  for (int i = 0; i < 22; i++) {                          // stars
    int x = (i * 97 + 31) % CANVAS, y = (i * 53 + 11) % 130;
    int dx = x - MID, dy = y - 92;
    if (dx * dx + dy * dy > 92 * 92) c.dot(x, y, (t / 300 + i) % 5 ? col::cream : col::violet);
  }
  static const uint8_t roofs[] = {34, 52, 28, 60, 44, 26, 30, 24, 32, 48, 66, 38, 56, 30, 46};
  for (int i = 0; i < 15; i++) {                          // skyline with lit windows
    int x = i * 16 - 3, top = 196 - roofs[i];
    c.rect(x, top, 16, CANVAS - top, i % 2 ? col::ink : rgb(34, 22, 48));
    for (int wy = top + 5; wy < 190; wy += 8)
      for (int wx = x + 3; wx < x + 13; wx += 5)
        if ((wx * 7 + wy * 3 + i) % 4 == 0) c.rect(wx, wy, 2, 3, col::amber);
  }
}

void App::drawPop(Canvas& c, uint32_t t) {
  if (popBackground) drawNightCity(c, t);
  // Without a background there is no circle wipe, so he is pulled back up instead.
  int lift = !popBackground && closeAt ? (int)(std::min(1.0f, (now - closeAt) / (float)IRIS_MS) * 190) : 0;
  // First he slides down a line, upside down. Then he flips the right way up with a small hop.
  const uint32_t DROP = 1300;
  if (t < DROP) {
    float k = std::min(1.0f, t / 900.0f), ease = 1 - (1 - k) * (1 - k);
    int y = -80 + (int)(ease * 178) - lift;
    c.line(MID, 0, MID, y - 50, col::cream);
    c.sprite(SPRITE_POP_DROP, SPRITE_POP_DROP.frameAt(t), MID, y);
  } else {
    float k = std::min(1.0f, (t - DROP) / 350.0f);
    if (lift) c.line(MID, 0, MID, 40 - lift, col::cream);
    c.sprite(SPRITE_POP, SPRITE_POP.frameAt(t - DROP), MID, 98 - (int)(sinf(k * (float)M_PI) * 16) - lift);
  }
  if (t > DROP && !lift) {
    char line[40];
    unsigned min = (now - seen[spot].born) / 60000;
    if ((t / 2000) % 2 == 0) snprintf(line, sizeof line, "%s", city.spots[spot].name);
    else if (min) snprintf(line, sizeof line, "%u MIN AGO", min);
    else snprintf(line, sizeof line, "JUST NOW!");
    caption(c, POP_TITLE, line);
  }
}

void App::drawDizzy(Canvas& c, uint32_t t) {
  float a = t / 260.0f;
  for (int k = 0; k < 9; k++) {                           // off-centre rings look like a whirlpool
    int r = 170 - k * 19;
    float b = a + k * 0.55f, off = k * 2.2f;
    c.disc(MID + (int)(cosf(b) * off), MID - 8 + (int)(sinf(b) * off), r, k % 2 ? rgb(38, 96, 100) : rgb(26, 60, 78));
  }
  // Sparks circle his head: the far half is drawn behind him, the near half in front.
  auto sparks = [&](bool front) {
    for (int i = 0; i < 6; i++) {
      float b = a * 1.3f + i * (float)M_PI / 3;
      if ((sinf(b) > 0) != front) continue;
      int x = MID + (int)(cosf(b) * 52), y = 46 + (int)(sinf(b) * 13), r = front ? 4 : 2;
      uint16_t k = i % 2 ? col::glow : col::cream;
      c.line(x - r, y, x + r, y, k); c.line(x, y - r, x, y + r, k);
      c.rect(x - 1, y - 1, 3, 3, k);
    }
  };
  const Sprite& who = *DIZZY_CAST[dizzyWho];
  sparks(false);
  c.sprite(who, who.frameAt(t), MID, 98, 4, t / 180.0f);
  sparks(true);
  caption(c, DIZZY_TITLE, DIZZY_LINE);
}

// ---- Drawing: how to connect a phone ---------------------------------------
void App::drawPhone(Canvas& c) {
  c.fill(col::night);
  c.disc(MID, MID, 112, col::amber);
  c.disc(MID, MID, 110, col::plum);
  if (phone.online) {
    c.text(MID, 40, "CONNECTED TO", col::grey);
    c.text(MID, 52, phone.wifi, col::cream);
    c.text(MID, 80, "ON YOUR PHONE, OPEN", col::grey);
    c.text(MID, 96, DEVICE_NAME ".LOCAL", col::glow, 2);
    c.text(MID, 124, "OR", col::grey);
    c.text(MID, 138, phone.address, col::cream);
  } else {
    c.text(MID, 34, "1. JOIN THIS WI-FI", col::grey);
    c.text(MID, 48, SETUP_WIFI, col::glow, 2);
    c.text(MID, 74, "PASSWORD", col::grey);
    c.text(MID, 88, phone.setupPass, col::glow, 2);
    c.text(MID, 116, "2. OPEN IN YOUR BROWSER", col::grey);
    c.text(MID, 130, "192.168.4.1", col::glow, 2);
  }
  c.text(MID, 176, "TAP TO CLOSE", col::cream);
}
