// The tracker itself. It knows nothing about the hardware: each frame it is
// told about the finger and the shake, and it draws one picture.
#pragma once
#include "canvas.h"
#include "map_view.h"
#include "weather.h"

struct Input { bool down; int x, y; bool shake; };   // x, y in canvas pixels

// Choices made in the drop-down menu. main.cpp saves them when they change.
struct Settings {
  bool background = true;      // moon and skyline behind the tap animation
  bool balance = false;        // keep the picture upright
  bool fahrenheit = false;
  bool operator!=(const Settings& o) const {
    return background != o.background || balance != o.balance || fahrenheit != o.fahrenheit;
  }
};

// What the phone screen needs to say. Filled in by src/board/phone.cpp.
struct PhoneInfo {
  bool online = false;         // joined to your Wi-Fi
  char wifi[33] = "", address[16] = "", setupPass[12] = "";
};

class App {
 public:
  enum Mode { MAP, POP, DIZZY, PHONE };

  void begin(uint16_t* canvas, uint16_t* spare, uint8_t* mapMemory, uint32_t ms);
  void frame(const Input& in, uint32_t ms);

  Canvas view{nullptr};
  MapView map;
  Mode mode = MAP;
  Settings settings;
  Weather weather;
  PhoneInfo phone;
  int dizzyCast() const { return dizzyWho; }
  bool peeking() const { return peekOn; }

  static const int MAX_SPOTS = 32;
  struct Sighting { bool on; uint32_t born; } seen[MAX_SPOTS] = {};

 private:
  Canvas spare{nullptr};
  uint32_t now = 0, last = 0, nextNew = 0;
  // finger
  bool down = false, moved = false;
  int startX = 0, startY = 0, lastX = 0, lastY = 0;
  uint32_t downAt = 0;
  float vx = 0, vy = 0;
  // scene
  uint32_t sceneAt = 0, closeAt = 0;
  int irisX = 0, irisY = 0, spot = 0;
  int dizzyWho = 0;                      // picked at random for each shake
  bool peekOn = false;                   // the visitor who pops in after a shake
  uint32_t peekAt = 0;
  int visitor = 0, peekX = 0, peekY = 0;
  float peekFrom = 0;                    // which side: 0 right, 90 bottom, 180 left, 270 top
  bool peekWeather = false;
  uint32_t peekTime() const { return peekWeather ? WEATHER_MS : PEEK_MS; }
  bool popBackground = true;             // the setting when this pop-up opened
  // menu
  bool menuOn = false;
  uint32_t menuAt = 0;
  // alert
  uint32_t alertAt = 0;
  int alertSpot = -1;

  void touch(const Input& in, float frames);
  void tap(int x, int y);
  void open(Mode m, int x, int y);
  void addSighting();
  int newest() const;
  void drawMap(Canvas& c);
  void drawHud(Canvas& c);
  void startPeek();
  void drawPeek(Canvas& c);
  void drawPhone(Canvas& c);
  void drawMenu(Canvas& c);
  bool tapMenu(int x, int y);
  void drawPop(Canvas& c, uint32_t t);
  void drawDizzy(Canvas& c, uint32_t t);
};
