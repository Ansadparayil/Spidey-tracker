// Every number you are likely to want to change lives here.
#pragma once

// ---- Text -------------------------------------------------------------
// Lowercase is shown as capitals. Longest that fits the round screen:
// HERO_NAME 14 letters, the other three 22.
#define HERO_NAME    "Spidey tracker"
#define POP_TITLE    "Spidey tracker SPOTTED"
#define DIZZY_TITLE  "WHOA, TOO DIZZY!"
#define DIZZY_LINE   "STOP SHAKING ME"

// ---- Screen -----------------------------------------------------------
// We draw on a 233x233 canvas and double every pixel to fill 466x466.
#define CANVAS          233
#define SCREEN_ROTATION 0      // 0, 90, 180 or 270 degrees clockwise
#define BRIGHTNESS      200    // 0-255

// ---- Map scrolling ----------------------------------------------------
#define SCROLL_MARGIN   0      // canvas px you may scroll past the map edge
#define RUBBER_BAND     0.35f  // how far a drag stretches past the limit (0 = hard stop)
#define FRICTION        0.94f  // glide after a flick: closer to 1 = longer
#define TAP_SLOP        7      // finger may wander this far and still be a tap
#define TAP_TIME_MS     450
#define BADGE_HIT       18     // how close to a badge a tap must land

// ---- Sightings --------------------------------------------------------
#define NEW_SIGHTING_MS 25000  // a new one appears this often
#define FRESH_MS        40000  // red until this old...
#define RECENT_MS       100000 // ...then green, then grey
#define ALERT_MS        4500   // how long the alert card stays

// ---- Scenes -----------------------------------------------------------
#define POP_MS          6500   // closes by itself after this (or tap to close)
#define DIZZY_MS        4500
#define PEEK_CHANCE     100    // % of shakes after which someone pops in over the map
#define PEEK_MS         3200   // how long a visitor stays (tap to send them away)
#define WEATHER_MS      7000   // ...and when they are telling you the weather
#define VISITOR_SIZE    2.4f   // how much visitors are enlarged
#define GWEN_CHANCE     40     // % of visits that are Gwen (the first visitor); the rest are random
#define IRIS_MS         380    // circle wipe open and close

// ---- Shake ------------------------------------------------------------
#define SHAKE_G         0.9f   // push needed, in g. Lower = more sensitive
#define SHAKE_SWINGS    3      // back-and-forth swings needed...
#define SHAKE_WINDOW_MS 900    // ...within this time

// ---- Phone and weather ------------------------------------------------
#define DEVICE_NAME      "spidey"          // the phone page is http://spidey.local
#define SETUP_WIFI       "SPIDEY-TRACKER"  // Wi-Fi the board makes for first-time setup
#define WEATHER_EVERY_MS 900000            // fetch the weather every 15 minutes

// ---- Pins (fixed by the board, from Waveshare's pin table) ------------
#define PIN_LCD_CS   9
#define PIN_LCD_CLK  10
#define PIN_LCD_D0   11
#define PIN_LCD_D1   12
#define PIN_LCD_D2   13
#define PIN_LCD_D3   14
#define PIN_LCD_RST  21
#define PIN_LCD_EN   42
#define PIN_I2C_SDA  47
#define PIN_I2C_SCL  48
