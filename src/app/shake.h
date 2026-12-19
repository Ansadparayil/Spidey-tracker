// Decides whether accelerometer readings look like a deliberate shake.
// A knock is one push. A shake is several pushes in opposite directions.
#pragma once
#include <stdint.h>
#include "../config.h"

class ShakeDetector {
  float gx = 0, gy = 0, gz = 1;      // slow average: which way is down
  float px = 0, py = 0, pz = 0;      // direction of the last strong push
  uint32_t first = 0;
  int swings = 0;
 public:
  // Readings in g (1.0 = gravity). Returns true once per detected shake.
  bool feed(float ax, float ay, float az, uint32_t ms) {
    gx += (ax - gx) * 0.08f; gy += (ay - gy) * 0.08f; gz += (az - gz) * 0.08f;
    float dx = ax - gx, dy = ay - gy, dz = az - gz;
    if (swings && ms - first > SHAKE_WINDOW_MS) swings = 0;
    if (dx * dx + dy * dy + dz * dz < SHAKE_G * SHAKE_G) return false;
    bool reversed = dx * px + dy * py + dz * pz < 0;
    if (swings && !reversed) return false;           // still the same push
    if (!swings) first = ms;
    swings++;
    px = dx; py = dy; pz = dz;
    if (swings <= SHAKE_SWINGS) return false;
    swings = 0;
    return true;
  }
};
