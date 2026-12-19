// CITY FILE: midtown Manhattan, simplified and drawn by hand.
//
// Coordinates are pixels on a 560x560 map: x goes right, y goes down, and
// shapes may run off the edge. Areas paint in order, so later ones go on top.
// To add another city, copy this file, rename things, then change the #include
// and CITY line at the top of map_view.cpp.
#pragma once
#include "map_types.h"

namespace midtown {

// ---- Land ----
static const Pt manhattan[] = {{441,-270},{322,-86},{235,41},{160,166},{60,320},{5,456},{-29,538},
  {-103,764},{-64,869},{68,775},{191,676},{245,589},{258,505},{294,450},{358,360},{408,296},
  {488,182},{536,116},{550,40},{638,-161}};
static const Pt westShore[] = {{390,-466},{200,-154},{42,101},{-56,256},{-159,482},{-291,743},{-580,583},{92,-630}};
static const Pt eastShore[] = {{835,-52},{677,27},{611,116},{555,210},{474,332},{416,425},{359,519},
  {339,575},{274,722},{304,906},{753,654},{1071,79}};
static const Pt riverIsland[] = {{393,396},{405,361},{456,281},{520,191},{552,150},{548,173},{492,258},{419,369}};

// ---- Parks and ponds ----
static const Pt centralPark[] = {{231,206},{295,241},{511,-148},{447,-183}};
static const Pt lake[] = {{293,132},{320,114},{338,107},{333,129},{311,141}};
static const Pt reservoir[] = {{347,45},{377,61},{409,4},{379,-13}};
static const Pt bryant[] = {{207,351},{224,361},{232,348},{214,338}};
static const Pt queensPark[] = {{500,372},{528,388},{516,410},{488,394}};

static const Area areas[] = {
  //  shape             ground   angle  street  avenue
  {PTS(westShore),      LAND_B,   38,    16,     30},
  {PTS(eastShore),      LAND_C,   64,    15,     26},
  {PTS(manhattan),      LAND_A,   29,    13,     24},
  {PTS(riverIsland),    LAND_B,   29,    30,      0},
  {PTS(centralPark),    PARK,      0,     0,      0},
  {PTS(queensPark),     PARK,      0,     0,      0},
  {PTS(bryant),         PARK,      0,     0,      0},
  {PTS(lake),           WATER,     0,     0,      0},
  {PTS(reservoir),      WATER,     0,     0,      0},
};

// ---- Named roads ----
static const Pt broadway[] = {{410,-204},{278,65},{231,206},{196,328},{186,389},{168,471},{148,536},{102,627}};
static const Pt riverBridge[] = {{300,236},{386,284},{517,356},{600,372}};
static const Pt eastTunnel[] = {{262,398},{300,419},{402,493},{580,520}};
static const Pt westTunnel[] = {{160,333},{111,306},{-61,203}};
static const Pt westHighway[] = {{330,-86},{243,41},{168,166},{68,320},{13,456},{-21,538}};
static const Pt eastHighway[] = {{238,589},{251,505},{287,448},{351,358},{401,294},{481,180},{529,114},{543,40}};
static const Pt parkDrive[] = {{258,214},{300,196},{318,160},{352,120},{372,80},{420,20}};
static const Pt parkPath[] = {{250,172},{284,160},{330,168}};

static const Road roads[] = {
  {PTS(parkDrive),   STREET,  1}, {PTS(parkPath),    STREET,  1},
  {PTS(broadway),    AVENUE,  2}, {PTS(westHighway), HIGHWAY, 1}, {PTS(eastHighway), HIGHWAY, 1},
  {PTS(riverBridge), HIGHWAY, 3}, {PTS(eastTunnel),  HIGHWAY, 1}, {PTS(westTunnel),  HIGHWAY, 1},
};

static const Label labels[] = {
  {66,200,"HUDSON"}, {66,210,"RIVER"}, {312,70,"CENTRAL"}, {312,80,"PARK"},
  {398,340,"EAST"}, {366,440,"RIVER"}, {470,450,"QUEENS"}, {150,440,"CHELSEA"},
  {36,30,"NEW JERSEY"}, {214,292,"MIDTOWN"},
};

static const Spot spots[] = {
  {205,317,"TIMES SQUARE"},   {207,401,"34TH STREET"},    {260,355,"GRAND CENTRAL"},
  {290,170,"THE PARK LAKE"},  {118,252,"HUDSON PIERS"},   {373,101,"MUSEUM MILE"},
  {467,268,"RIVER ISLAND"},   {60,425,"WEST SIDE RAILS"}, {150,505,"UNION SQUARE"},
  {492,430,"QUEENS YARDS"},   {446,322,"RIVER BRIDGE"},   {410,170,"UPPER EAST SIDE"},
};

static const City CITY = {560, 560, {272, 288}, PTS(areas), PTS(roads), PTS(labels), PTS(spots)};
}  // namespace midtown
