// A 233x233 picture in memory, and the simple shapes we can draw on it.
#pragma once
#include <stdint.h>
#include "../config.h"
#include "sprite.h"

constexpr uint16_t rgb(int r, int g, int b) {
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

namespace col {
constexpr uint16_t ink = rgb(24, 14, 34), plum = rgb(60, 30, 78), violet = rgb(122, 72, 140),
                   cream = rgb(246, 230, 200), amber = rgb(246, 168, 60), glow = rgb(255, 216, 96),
                   teal = rgb(60, 180, 166), red = rgb(226, 52, 44), green = rgb(50, 206, 150), grey = rgb(132, 134, 146), rust = rgb(150, 78, 44),
                   night = rgb(14, 16, 34);
}

struct Canvas {
  uint16_t* px;
  void dot(int x, int y, uint16_t c) {
    if ((unsigned)x < CANVAS && (unsigned)y < CANVAS) px[y * CANVAS + x] = c;
  }
  void fill(uint16_t c);
  void hline(int x0, int x1, int y, uint16_t c);
  void rect(int x, int y, int w, int h, uint16_t c);
  void panel(int x, int y, int w, int h, uint16_t face, uint16_t edge);  // clipped corners
  void disc(int cx, int cy, int r, uint16_t c);
  void ring(int cx, int cy, int r, uint16_t c);
  void line(int x0, int y0, int x1, int y1, uint16_t c);
  void text(int cx, int y, const char* s, uint16_t c, int scale = 1);    // centred on cx
  // Enlarged and turned to any angle (degrees clockwise). For sprites up to 64x64.
  void spriteTurned(const Sprite& s, int frame, int cx, int cy, float scale, float angle);
  void sprite(const Sprite& s, int frame, int cx, int cy, float wave = 0, float phase = 0);
};

const uint8_t* glyph(char c);   // 7 rows of 5 bits
