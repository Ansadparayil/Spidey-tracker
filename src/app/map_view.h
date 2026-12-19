// The scrolling map: draws the city once, then shows a 233x233 window onto it.
#pragma once
#include "canvas.h"
#include "map_types.h"

extern const City& city;

class MapView {
 public:
  float x = 0, y = 0;                    // top-left corner of the window

  static int bytesNeeded();
  void begin(uint8_t* memory);           // draws the whole city into memory
  void draw(Canvas& c) const;
  void centreOn(float mx, float my) { glide = true; goalX = mx - CANVAS / 2; goalY = my - CANVAS / 2; clampGoal(); }

  void grab();                           // finger down
  void drag(int dx, int dy);             // finger moved
  void release(float vx, float vy);      // finger up, speed in px per frame
  void step(float frames);               // glide, and spring back inside the limits

 private:
  uint8_t* map = nullptr;
  float vx = 0, vy = 0, goalX = 0, goalY = 0;
  bool held = false, glide = false;

  void clampGoal();
  void set(int px, int py, uint8_t g, int only = -1);
  void area(const Area& a);
  void line(Pt a, Pt b, uint8_t g, int width, int only = -1);
};
