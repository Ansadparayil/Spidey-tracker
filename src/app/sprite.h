// The shape of the data that tools/make_sprites.py writes.
#pragma once
#include <stdint.h>

struct Sprite {
  uint16_t w, h;
  uint8_t frames, fps, loopFrom;   // plays once, then repeats from loopFrom
  const uint16_t* palette;         // RGB565; entry 0 is transparent
  const uint32_t* offsets;         // where each frame starts in rle
  const uint8_t* rle;              // (count, colour) pairs

  int frameAt(uint32_t ms) const {
    uint32_t f = ms * fps / 1000;
    return f < frames ? f : loopFrom + (f - loopFrom) % (frames - loopFrom);
  }
};
