// The latest weather, and the advice that goes with it.
// No networking here: src/board/phone.cpp fills this in.
#pragma once
#include <stdint.h>

struct Weather {
  bool ready = false;        // false until the first report arrives
  char place[24] = "";
  float temp = 0, feels = 0; // always Celsius; converted only when shown
  float wind = 0;            // km/h
  float uv = 0;              // highest UV index in the next few hours
  int rain = 0;              // highest chance of rain in the next few hours, %
  int code = 0;              // WMO weather code
};

// WMO codes: 0 clear, 1-3 cloud, 45-48 fog, 51-67 rain, 71-77 snow, 80-82 showers, 85-86 snow, 95+ thunder
inline bool isSnow(int c) { return (c >= 71 && c <= 77) || c == 85 || c == 86; }
inline bool isRain(int c) { return (c >= 51 && c <= 67) || (c >= 80 && c <= 82); }

inline const char* weatherName(int c) {
  if (c >= 95) return "THUNDER";
  if (isSnow(c)) return "SNOW";
  if (c >= 80) return "SHOWERS";
  if (c >= 61) return "RAIN";
  if (c >= 51) return "DRIZZLE";
  if (c >= 45) return "FOG";
  return c == 0 ? "CLEAR" : c == 1 ? "MOSTLY CLEAR" : c == 2 ? "PART CLOUDY" : "CLOUDY";
}

// The first rule that fits wins, so the most important ones come first. Max 22 letters.
inline const char* weatherAdvice(const Weather& w) {
  if (w.code >= 95) return "STAY INDOORS!";
  if (isSnow(w.code)) return "WRAP UP WARM!";
  if (isRain(w.code)) return "TAKE A RAINCOAT!";
  if (w.rain >= 60) return "RAIN SOON: TAKE A COAT";
  if (w.feels < 5) return "TAKE A WARM JACKET!";
  if (w.uv >= 3) return "TAKE SUNSCREEN!";
  if (w.feels < 14) return "TAKE A JACKET!";
  if (w.wind >= 40) return "HOLD ON TO YOUR HAT!";
  if (w.feels >= 28) return "DRINK SOME WATER!";
  return "NICE OUT. GO EXPLORE!";
}
