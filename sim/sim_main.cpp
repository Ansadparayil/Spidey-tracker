// Runs the real src/app code on a Mac, with a window in place of the AMOLED.
//   ./sim/run.sh                 window: drag, click a badge, S = shake, W = change the weather
//   ./sim/run.sh --check         automatic tests, no window
//   ./sim/run.sh --shots DIR     saves pictures of every screen, no window
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../src/app/app.h"
#include "../src/app/shake.h"

static std::vector<uint16_t> canvasMem(CANVAS * CANVAS), spareMem(CANVAS * CANVAS);
static std::vector<uint8_t> mapMem(MapView::bytesNeeded());
static App* app;
static uint32_t ms;

static void restart() {
  srand(4);
  delete app;
  app = new App;
  ms = 1000000;
  app->begin(canvasMem.data(), spareMem.data(), mapMem.data(), ms);
}
// Made-up weather to try, as the simulator has no Wi-Fi. The last one is "not set up yet".
static void nextWeather() {
  static const struct { float temp, feels, wind, uv; int rain, code; } days[] = {
    {8, 6, 8, 0, 90, 61}, {24, 24, 10, 6, 0, 0}, {11, 10, 12, 1, 10, 3}, {-1, -5, 9, 1, 30, 73},
    {19, 19, 48, 2, 10, 2}, {21, 21, 8, 2, 0, 1}, {17, 17, 20, 1, 80, 95}};
  static int i = 0;
  const int n = sizeof days / sizeof days[0];
  Weather w;
  if (i < n) { w.ready = true; strcpy(w.place, "LONDON"); w.temp = days[i].temp; w.feels = days[i].feels;
               w.wind = days[i].wind; w.uv = days[i].uv; w.rain = days[i].rain; w.code = days[i].code; }
  app->weather = w;
  printf("Weather: %s\n", w.ready ? weatherAdvice(w) : "not set up");
  i = (i + 1) % (n + 1);
}

static void run(int duration, Input in = {}) {
  for (int t = 0; t < duration; t += 16) { ms += 16; app->frame(in, ms); in.shake = false; }
}
static void press(int x, int y) { run(64, {true, x, y, false}); run(16); }
static void swipe(int x0, int y0, int x1, int y1) {
  for (int i = 0; i <= 12; i++) run(16, {true, x0 + (x1 - x0) * i / 12, y0 + (y1 - y0) * i / 12, false});
  run(16);
}
static bool onGlass(int x, int y) { int m = CANVAS / 2; return (x-m)*(x-m) + (y-m)*(y-m) <= m*m + m; }

static void save(const std::string& path) {
  SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, CANVAS * 2, CANVAS * 2, 16, SDL_PIXELFORMAT_RGB565);
  for (int y = 0; y < CANVAS * 2; y++)
    for (int x = 0; x < CANVAS * 2; x++)
      ((uint16_t*)((uint8_t*)s->pixels + y * s->pitch))[x] = onGlass(x / 2, y / 2) ? canvasMem[y / 2 * CANVAS + x / 2] : 0;
  SDL_SaveBMP(s, path.c_str());
  SDL_FreeSurface(s);
}

static int shots(std::string d) {
  d += "/";
  restart(); run(600);              save(d + "1_map.bmp");
  press(205 - (int)app->map.x, 317 - (int)app->map.y); run(170); save(d + "2_iris.bmp");
  run(350);                         save(d + "3_swoop.bmp");
  run(1300);                        save(d + "4_pop.bmp");
  restart(); run(16, {false, 0, 0, true}); run(1500); save(d + "5_dizzy.bmp");
  restart(); press(CANVAS / 2, 26); run(300); save(d + "9_menu.bmp");
  press(CANVAS / 2 + 36, 55); press(20, 150); run(100);      // background off, close the menu
  press(205 - (int)app->map.x, 317 - (int)app->map.y); run(600); save(d + "9_over1.bmp");
  run(1800); save(d + "9_over2.bmp");
  restart(); strcpy(app->phone.setupPass, "48201573");       // made-up password for the picture
  press(CANVAS / 2, 26); press(CANVAS / 2 + 36, 110); run(600); save(d + "a_phone1.bmp");
  app->phone.online = true; strcpy(app->phone.wifi, "HOME WIFI"); strcpy(app->phone.address, "192.168.1.42");
  run(100); save(d + "a_phone2.bmp");
  for (int i = 0; i < 6; i++) {
    restart(); srand(i * 7 + 3); if (i < 4) nextWeather();
    run(16, {false, 0, 0, true}); run(DIZZY_MS + IRIS_MS + 900); save(d + "b_visit" + std::to_string(i) + ".bmp");
  }
  restart(); run(NEW_SIGHTING_MS / 2 + 1000); save(d + "6_alert.bmp");
  restart(); for (int i = 0; i < 6; i++) swipe(60, 180, 180, 60); run(1500); save(d + "7_corner.bmp");
  restart(); for (int i = 0; i < 6; i++) swipe(180, 60, 60, 180); run(1500); save(d + "8_corner.bmp");
  return 0;
}

static int failures = 0;
static void check(const char* what, bool ok) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); failures += !ok; }

static int checks() {
  restart(); run(100);
  int bx = 205 - (int)app->map.x, by = 317 - (int)app->map.y;
  press(bx, by);                           check("tapping a badge opens the pop-up", app->mode == App::POP);
  run(1000); press(116, 116); run(600);    check("tapping the pop-up closes it", app->mode == App::MAP);
  press(bx, by); run(POP_MS + 600);        check("the pop-up closes by itself", app->mode == App::MAP);
  float x0 = app->map.x;
  swipe(bx, by, bx - 50, by);              check("a drag that starts on a badge scrolls", app->mode == App::MAP && app->map.x > x0 + 20);
  int maxX = city.w - CANVAS + SCROLL_MARGIN, maxY = city.h - CANVAS + SCROLL_MARGIN;
  for (int i = 0; i < 10; i++) swipe(200, 200, 20, 20);
  run(2000);                               check("scrolling stops at the bottom right", app->map.x == maxX && app->map.y == maxY);
  for (int i = 0; i < 10; i++) swipe(20, 20, 200, 200);
  run(2000);                               check("scrolling stops at the top left", app->map.x == -SCROLL_MARGIN && app->map.y == -SCROLL_MARGIN);
  run(16, {false, 0, 0, true});            check("a shake opens the dizzy scene", app->mode == App::DIZZY);
  run(DIZZY_MS + 600);                     check("the dizzy scene ends", app->mode == App::MAP);
  restart(); run(100); press(bx, by); run(500); run(16, {false, 0, 0, true});
                                           check("a shake interrupts the pop-up", app->mode == App::DIZZY);

  int cast[8] = {0}, visits = 0;
  for (int i = 0; i < 300; i++) {
    run(16, {false, 0, 0, true}); cast[app->dizzyCast()]++;
    run(DIZZY_MS + 600); visits += app->peeking();
    run(WEATHER_MS);
  }
  check("shakes pick both characters", cast[0] > 90 && cast[1] > 90 && cast[0] + cast[1] == 300);
  check("the visitor pops in after a shake, then leaves", visits >= 300 * PEEK_CHANCE / 100 - 60 && !app->peeking());

  auto shook = [](auto accel) {
    ShakeDetector d;
    for (uint32_t t = 0; t < 3000; t += 25) if (d.feed(accel(t), 0, 1, t + 1)) return true;
    return false;
  };
  check("shaking by hand counts", shook([](uint32_t t) { return 2.2f * sinf(t * 0.0251f); }));
  check("one knock does not", !shook([](uint32_t t) { return t > 500 && t < 560 ? 3.0f : 0.0f; }));
  check("walking does not", !shook([](uint32_t t) { return 0.4f * sinf(t * 0.0126f); }));

  restart();
  for (int i = 0; i < 4000; i++) {                          // an hour of random poking
    if (rand() % 12 == 0) run(16, {false, 0, 0, true});
    else if (rand() % 2) press(rand() % CANVAS, rand() % CANVAS);
    else swipe(rand() % CANVAS, rand() % CANVAS, rand() % CANVAS, rand() % CANVAS);
    run(rand() % 1500);
  }
  check("survives an hour of random input", true);
  printf(failures ? "\n%d FAILED\n" : "\nAll passed\n", failures);
  return failures != 0;
}

int main(int argc, char** argv) {
  if (argc > 2 && !strcmp(argv[1], "--shots")) return shots(argv[2]);
  if (argc > 1 && !strcmp(argv[1], "--check")) return checks();
  restart();
  nextWeather();
  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window* w = SDL_CreateWindow("Tracker simulator: drag, click, S = shake, W = weather", SDL_WINDOWPOS_CENTERED,
                                   SDL_WINDOWPOS_CENTERED, CANVAS * 3, CANVAS * 3, 0);
  SDL_Renderer* r = SDL_CreateRenderer(w, -1, SDL_RENDERER_PRESENTVSYNC);
  SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, CANVAS, CANVAS);
  std::vector<uint16_t> shown(CANVAS * CANVAS);
  uint32_t base = SDL_GetTicks();
  for (bool quit = false; !quit;) {
    Input in = {};
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) quit = true;
      if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_s) in.shake = true;
      if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_w) nextWeather();
      if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) quit = true;
    }
    int mx, my;
    in.down = SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK;
    in.x = mx / 3; in.y = my / 3;
    app->frame(in, 1000000 + SDL_GetTicks() - base);
    for (int i = 0; i < CANVAS * CANVAS; i++) shown[i] = onGlass(i % CANVAS, i / CANVAS) ? canvasMem[i] : 0;
    SDL_UpdateTexture(tex, nullptr, shown.data(), CANVAS * 2);
    SDL_RenderCopy(r, tex, nullptr, nullptr);
    SDL_RenderPresent(r);
  }
  SDL_Quit();
  return 0;
}
