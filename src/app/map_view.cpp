#include "map_view.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

// ---- Pick the city here ------------------------------------------------
#include "city_midtown.h"
const City& city = midtown::CITY;

// ---- Map colours, in the same order as enum Ground ---------------------
static const uint16_t COLOURS[GROUNDS] = {
  rgb(10, 20, 38),    // WATER
  rgb(24, 60, 66),    // LAND_A
  rgb(22, 46, 58),    // LAND_B
  rgb(30, 52, 62),    // LAND_C
  rgb(34, 74, 82),    // BLOCK (a few lighter city blocks)
  rgb(34, 92, 62),    // PARK
  rgb(104, 196, 176), // SHORE
  rgb(40, 92, 94),    // STREET
  rgb(84, 134, 112),  // AVENUE
  rgb(206, 138, 60),  // HIGHWAY
  rgb(216, 206, 176), // LABEL
};

int MapView::bytesNeeded() { return city.w * city.h; }

void MapView::set(int px, int py, uint8_t g, int only) {
  if (px < 0 || py < 0 || px >= city.w || py >= city.h) return;
  uint8_t& cell = map[py * city.w + px];
  if (only < 0 || cell == only) cell = g;
}

// only: when >= 0, paint just the pixels that currently hold that ground type.
// That is how streets stop neatly at the water's edge.
void MapView::line(Pt a, Pt b, uint8_t g, int width, int only) {
  int dx = abs(b.x - a.x), dy = abs(b.y - a.y), n = std::max(std::max(dx, dy), 1);
  for (int i = 0; i <= n; i++) {
    int px = a.x + (int)lroundf((float)(b.x - a.x) * i / n);
    int py = a.y + (int)lroundf((float)(b.y - a.y) * i / n);
    for (int w = 0; w < width; w++) dx > dy ? set(px, py + w, g, only) : set(px + w, py, g, only);
  }
}

void MapView::area(const Area& a) {
  // Fill: on each row, find where the outline crosses it and paint between pairs.
  for (int py = 0; py < city.h; py++) {
    float cross[32];
    int n = 0;
    for (int i = 0; i < a.n; i++) {
      Pt p = a.pts[i], q = a.pts[(i + 1) % a.n];
      if ((p.y > py) != (q.y > py) && n < 32)
        cross[n++] = p.x + (float)(py - p.y) * (q.x - p.x) / (q.y - p.y);
    }
    std::sort(cross, cross + n);
    for (int i = 0; i + 1 < n; i += 2)
      for (int px = std::max(0, (int)ceilf(cross[i])); px <= std::min<int>(city.w - 1, (int)cross[i + 1]); px++)
        set(px, py, a.fill);
  }
  // Streets: parallel lines in both directions, kept inside this area.
  float t = a.angle * (float)M_PI / 180, ux = cosf(t), uy = sinf(t);
  const int far = 900;
  float mx = city.w / 2.0f, my = city.h / 2.0f;
  auto family = [&](float dx, float dy, int gap, uint8_t kind) {
    if (!gap) return;
    for (int k = -far / gap; k <= far / gap; k++) {
      float ox = mx - dy * k * gap, oy = my + dx * k * gap;
      line({(int16_t)(ox - dx * far), (int16_t)(oy - dy * far)},
           {(int16_t)(ox + dx * far), (int16_t)(oy + dy * far)}, kind, 1, a.fill);
    }
  };
  family(ux, uy, a.streetGap, STREET);
  family(-uy, ux, a.avenueGap, AVENUE);
  // Lighten roughly one city block in four, so the grid does not look flat.
  if (a.streetGap && a.avenueGap)
    for (int py = 0; py < city.h; py++)
      for (int px = 0; px < city.w; px++) {
        int along = (int)floorf(((px - mx) * ux + (py - my) * uy) / a.avenueGap);
        int across = (int)floorf(((py - my) * ux - (px - mx) * uy) / a.streetGap);
        uint32_t h = (uint32_t)along * 73856093u ^ (uint32_t)across * 19349663u;
        if ((h >> 5) % 4 == 0) set(px, py, BLOCK, a.fill);
      }
  if (a.fill != PARK)
    for (int i = 0; i < a.n; i++) line(a.pts[i], a.pts[(i + 1) % a.n], SHORE, 1);
}

void MapView::begin(uint8_t* memory) {
  map = memory;
  memset(map, WATER, bytesNeeded());
  for (int i = 0; i < city.nAreas; i++) area(city.areas[i]);
  for (int i = 0; i < city.nRoads; i++)
    for (int k = 0; k + 1 < city.roads[i].n; k++)
      line(city.roads[i].pts[k], city.roads[i].pts[k + 1], city.roads[i].kind, city.roads[i].width);
  for (int i = 0; i < city.nLabels; i++) {
    const Label& l = city.labels[i];
    int px = l.x - (int)strlen(l.text) * 3;
    // First a dark halo one pixel around each letter, then the letter itself.
    for (int pass = 0; pass < 2; pass++)
      for (int k = 0; l.text[k]; k++) {
        const uint8_t* g = glyph(l.text[k]);
        for (int r = 0; r < 7; r++)
          for (int b = 0; b < 5; b++) {
            if (!(g[r] & (16 >> b))) continue;
            int gx = px + k * 6 + b, gy = l.y + r;
            if (pass) set(gx, gy, LABEL);
            else for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) set(gx + ox, gy + oy, WATER);
          }
      }
  }
  centreOn(city.start.x, city.start.y);
  x = goalX; y = goalY; glide = false;
}

void MapView::draw(Canvas& c) const {
  int left = (int)lroundf(x), top = (int)lroundf(y);
  for (int j = 0; j < CANVAS; j++) {
    uint16_t* out = c.px + j * CANVAS;
    int my = top + j;
    for (int i = 0; i < CANVAS; i++) {
      int mx = left + i;
      bool inside = mx >= 0 && my >= 0 && mx < city.w && my < city.h;
      out[i] = inside ? COLOURS[map[my * city.w + mx]] : col::night;
    }
  }
}

// ---- Scrolling -----------------------------------------------------------
static float limit(float v, int size) {
  return std::min(std::max(v, (float)-SCROLL_MARGIN), (float)(size - CANVAS + SCROLL_MARGIN));
}
void MapView::clampGoal() { goalX = limit(goalX, city.w); goalY = limit(goalY, city.h); }

void MapView::grab() { held = true; glide = false; vx = vy = 0; }

void MapView::drag(int dx, int dy) {
  // Inside the limits the map follows the finger. Outside, it drags behind.
  x -= dx * (x == limit(x, city.w) ? 1.0f : RUBBER_BAND);
  y -= dy * (y == limit(y, city.h) ? 1.0f : RUBBER_BAND);
  const float stretch = RUBBER_BAND * 80;
  float lx = limit(x, city.w), ly = limit(y, city.h);
  x = std::min(std::max(x, lx - stretch), lx + stretch);
  y = std::min(std::max(y, ly - stretch), ly + stretch);
}

void MapView::release(float sx, float sy) { held = false; vx = -sx; vy = -sy; }

void MapView::step(float f) {
  if (held) return;
  if (glide) {
    float k = 1 - powf(0.86f, f);
    x += (goalX - x) * k; y += (goalY - y) * k;
    if (fabsf(goalX - x) + fabsf(goalY - y) < 0.5f) { x = goalX; y = goalY; glide = false; }
    return;
  }
  x += vx * f; y += vy * f;
  float slow = powf(FRICTION, f), spring = 1 - powf(0.78f, f);
  vx *= slow; vy *= slow;
  float lx = limit(x, city.w), ly = limit(y, city.h);
  if (x != lx) { vx = 0; x += (lx - x) * spring; if (fabsf(lx - x) < 0.5f) x = lx; }
  if (y != ly) { vy = 0; y += (ly - y) * spring; if (fabsf(ly - y) < 0.5f) y = ly; }
}
