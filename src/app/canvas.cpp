#include "canvas.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// 5x7 pixel font: each number is one row, its 5 lowest bits are the pixels.
static const char ORDER[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ!.,:-'?";
static const uint8_t FONT[][7] = {
  {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},      {14,17,1,2,4,8,31},     {31,2,4,2,1,17,14},
  {2,6,10,18,31,2,2},     {31,16,30,1,1,17,14},   {6,8,16,30,17,17,14},   {31,1,2,4,8,8,8},
  {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},   {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
  {14,17,16,16,16,17,14}, {28,18,17,17,17,18,28}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
  {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},      {7,2,2,2,2,18,12},
  {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
  {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
  {15,16,16,14,1,1,30},   {31,4,4,4,4,4,4},       {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
  {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17},  {17,17,10,4,4,4,4},     {31,1,2,4,8,16,31},
  {4,4,4,4,4,0,4},        {0,0,0,0,0,12,12},      {0,0,0,0,12,4,8},       {0,12,12,0,12,12,0},
  {0,0,0,31,0,0,0},       {4,4,8,0,0,0,0},        {14,17,1,2,4,0,4},
};

const uint8_t* glyph(char c) {
  static const uint8_t blank[7] = {0};
  if (c >= 'a' && c <= 'z') c -= 32;          // the font only has capitals
  const char* p = c ? strchr(ORDER, c) : nullptr;
  return p ? FONT[p - ORDER] : blank;
}

void Canvas::fill(uint16_t c) {
  for (int i = 0; i < CANVAS * CANVAS; i++) px[i] = c;
}

void Canvas::hline(int x0, int x1, int y, uint16_t c) {
  if ((unsigned)y >= CANVAS) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= CANVAS) x1 = CANVAS - 1;
  for (uint16_t* p = px + y * CANVAS + x0; x0 <= x1; x0++) *p++ = c;
}

void Canvas::rect(int x, int y, int w, int h, uint16_t c) {
  for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c);
}

void Canvas::panel(int x, int y, int w, int h, uint16_t face, uint16_t edge) {
  for (int j = 0; j < h; j++) {
    int cut = j < 3 ? 3 - j : (j > h - 4 ? j - (h - 4) : 0);
    hline(x + cut, x + w - 1 - cut, y + j, edge);
    if (j > 1 && j < h - 2) hline(x + cut + 2, x + w - 3 - cut, y + j, face);
  }
}

void Canvas::disc(int cx, int cy, int r, uint16_t c) {
  for (int dy = -r; dy <= r; dy++) {
    int half = (int)sqrtf(r * r + r - dy * dy);
    hline(cx - half, cx + half, cy + dy, c);
  }
}

void Canvas::ring(int cx, int cy, int r, uint16_t c) {
  for (int x = r, y = 0, e = 1 - r; x >= y; y++) {
    dot(cx + x, cy + y, c); dot(cx - x, cy + y, c); dot(cx + x, cy - y, c); dot(cx - x, cy - y, c);
    dot(cx + y, cy + x, c); dot(cx - y, cy + x, c); dot(cx + y, cy - x, c); dot(cx - y, cy - x, c);
    if (e < 0) e += 2 * y + 3;
    else { e += 2 * (y - x) + 5; x--; }
  }
}

void Canvas::line(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  for (int e = dx + dy;;) {
    dot(x0, y0, c);
    if (x0 == x1 && y0 == y1) return;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
}

void Canvas::text(int cx, int y, const char* s, uint16_t c, int k) {
  int x = cx - ((int)strlen(s) * 6 - 1) * k / 2;
  for (; *s; s++, x += 6 * k) {
    const uint8_t* g = glyph(*s);
    for (int r = 0; r < 7; r++)
      for (int b = 0; b < 5; b++)
        if (g[r] & (16 >> b)) rect(x + b * k, y + r * k, k, k, c);
  }
}

// wave slides each row sideways along a sine curve: the woozy look.
void Canvas::sprite(const Sprite& s, int frame, int cx, int cy, float wave, float phase) {
  const uint8_t* p = s.rle + s.offsets[frame];
  int x = 0, y = 0, left = cx - s.w / 2, top = cy - s.h / 2, shift = 0;
  if (wave) shift = (int)lroundf(wave * sinf(phase));
  while (y < s.h) {
    int n = *p++;
    uint8_t c = *p++;
    while (n > 0 && y < s.h) {
      int run = n < s.w - x ? n : s.w - x;
      if (c) hline(left + x + shift, left + x + shift + run - 1, top + y, s.palette[c]);
      x += run;
      n -= run;
      if (x == s.w) {
        x = 0;
        y++;
        if (wave) shift = (int)lroundf(wave * sinf(phase + y * 0.09f));
      }
    }
  }
}

// For each canvas pixel nearby, work backwards to the sprite pixel that lands there.
void Canvas::spriteTurned(const Sprite& s, int frame, int cx, int cy, float scale, float angle) {
  static uint8_t cell[64 * 64];
  int total = s.w * s.h;
  if (total > (int)sizeof cell) return;
  const uint8_t* p = s.rle + s.offsets[frame];
  for (int i = 0; i < total; p += 2)
    for (int n = p[0]; n > 0 && i < total; n--) cell[i++] = p[1];

  float a = angle * (float)M_PI / 180, ca = cosf(a) / scale, sa = sinf(a) / scale;
  int reach = (int)(sqrtf(s.w * s.w + s.h * s.h) * scale / 2) + 1;
  for (int dy = -reach; dy <= reach; dy++)
    for (int dx = -reach; dx <= reach; dx++) {
      int u = (int)floorf(dx * ca + dy * sa + s.w / 2.0f), v = (int)floorf(dy * ca - dx * sa + s.h / 2.0f);
      if ((unsigned)u >= s.w || (unsigned)v >= s.h) continue;
      uint8_t c = cell[v * s.w + u];
      if (c) dot(cx + dx, cy + dy, s.palette[c]);
    }
}
