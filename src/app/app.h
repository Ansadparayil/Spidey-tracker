// The tracker itself. It knows nothing about the hardware: each frame it is
// told about the finger and the shake, and it draws one picture.
#pragma once
#include "canvas.h"
#include "map_view.h"

struct Input { bool down; int x, y; bool shake; };   // x, y in canvas pixels

class App {
 public:
  enum Mode { MAP, POP, DIZZY };

  void begin(uint16_t* canvas, uint16_t* spare, uint8_t* mapMemory, uint32_t ms);
  void frame(const Input& in, uint32_t ms);

  Canvas view{nullptr};
  MapView map;
  Mode mode = MAP;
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
  void drawPeek(Canvas& c);
  void drawPop(Canvas& c, uint32_t t);
  void drawDizzy(Canvas& c, uint32_t t);
};
