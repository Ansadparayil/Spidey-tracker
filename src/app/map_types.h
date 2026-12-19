// The building blocks a city file is made from. See city_midtown.h.
#pragma once
#include <stdint.h>

struct Pt { int16_t x, y; };

// What is at each map pixel. The colours are in map_view.cpp.
enum Ground : uint8_t { WATER, LAND_A, LAND_B, LAND_C, BLOCK, PARK, SHORE, STREET, AVENUE, HIGHWAY, LABEL, GROUNDS };

struct Area {            // a filled shape
  const Pt* pts; uint8_t n;
  Ground fill;
  float angle;           // street direction in degrees
  uint8_t streetGap;     // pixels between streets; 0 = no streets
  uint8_t avenueGap;     // pixels between the wider roads across them
};
struct Road  { const Pt* pts; uint8_t n; Ground kind; uint8_t width; };
struct Label { int16_t x, y; const char* text; };
struct Spot  { int16_t x, y; const char* name; };   // somewhere the hero can be seen

struct City {
  int16_t w, h;          // map size in canvas pixels
  Pt start;              // where the map is centred at power-on
  const Area* areas;   uint8_t nAreas;
  const Road* roads;   uint8_t nRoads;
  const Label* labels; uint8_t nLabels;
  const Spot* spots;   uint8_t nSpots;
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define PTS(a) a, COUNT(a)
