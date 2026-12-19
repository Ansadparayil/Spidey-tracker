// Balance mode: works out how far to turn the picture so it stays upright.
#pragma once
#include <math.h>
#include <stdint.h>

class Balance {
  float sx = 0, sy = 1;      // smoothed "down" direction, in screen terms
 public:
  float angle = 0;           // degrees clockwise to turn the picture

  // Readings in g. On this board the chip's x and y run opposite to the screen's.
  void feed(float ax, float ay, float az) {
    float total = sqrtf(ax * ax + ay * ay + az * az);
    if (fabsf(total - 1) > 0.25f) return;                  // being shaken: wait
    if (ax * ax + ay * ay < 0.3f * 0.3f) return;           // lying flat: no "down" to follow
    sx += (-ax - sx) * 0.15f;
    sy += (-ay - sy) * 0.15f;
    float target = atan2f(-sx, sy) * 57.29578f;
    // Close to a quarter turn? Settle exactly on it, where pixels look sharpest.
    float quarter = roundf(target / 90) * 90;
    if (fabsf(target - quarter) < 5) target = quarter;
    if (fabsf(remainderf(target - angle, 360)) > 0.7f || target == quarter) angle = target;
  }
};
