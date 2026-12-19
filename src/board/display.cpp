#include "display.h"
#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <math.h>
#include "../config.h"

// Waveshare fits one of two controller chips. They need slightly different
// start-up commands, and the CO5300's picture begins 6 pixels in.
static const int PANEL = CANVAS * 2, STRIPE_ROWS = 12;   // canvas rows per transfer
static spi_device_handle_t spi;
static uint16_t* stripe[2];
static int columnOffset = 6;

// ---- Which chip is it? Ask over slow hand-made SPI before the real SPI starts.
static void bitOut(uint8_t v) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_LCD_D0, v >> i & 1);
    digitalWrite(PIN_LCD_CLK, LOW);
    digitalWrite(PIN_LCD_CLK, HIGH);
  }
}
static uint8_t readChipId() {
  for (int p : {PIN_LCD_CS, PIN_LCD_CLK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3}) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  for (uint8_t b : {0x03, 0x00, 0xDA, 0x00}) bitOut(b);   // read register 0xDA
  uint8_t v = 0;
  for (int i = 0; i < 8; i++) {
    digitalWrite(PIN_LCD_CLK, LOW);
    pinMode(PIN_LCD_D0, INPUT_PULLUP);
    delayMicroseconds(1);
    v = v << 1 | digitalRead(PIN_LCD_D0);
    digitalWrite(PIN_LCD_CLK, HIGH);
    delayMicroseconds(1);
  }
  digitalWrite(PIN_LCD_CS, HIGH);
  return v;
}

static void resetPanel() {
  digitalWrite(PIN_LCD_RST, HIGH); delay(20);
  digitalWrite(PIN_LCD_RST, LOW);  delay(120);
  digitalWrite(PIN_LCD_RST, HIGH); delay(120);
}

// A command travels on one wire: 0x02, then the command in the middle of a 24-bit address.
static void command(uint8_t cmd, std::initializer_list<uint8_t> data = {}) {
  spi_transaction_t t = {};
  if (data.size()) t.flags = SPI_TRANS_USE_TXDATA;       // the driver rejects this flag with no data
  t.cmd = 0x02;
  t.addr = (uint32_t)cmd << 8;
  t.length = data.size() * 8;
  int i = 0;
  for (uint8_t b : data) t.tx_data[i++] = b;
  ESP_ERROR_CHECK(spi_device_polling_transmit(spi, &t));
}

bool displayBegin() {
  displayTurn(0);
  pinMode(PIN_LCD_EN, OUTPUT);
  digitalWrite(PIN_LCD_EN, HIGH);                        // panel power
  pinMode(PIN_LCD_RST, OUTPUT);
  resetPanel();
  uint8_t id = readChipId();
  bool sh8601 = id == 0x86;
  columnOffset = sh8601 ? 0 : 6;
  Serial.printf("Display id 0x%02X: %s\n", id, sh8601 ? "SH8601" : "CO5300");

  for (auto& s : stripe) {
    s = (uint16_t*)heap_caps_malloc(PANEL * STRIPE_ROWS * 2 * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s) return false;
  }
  spi_bus_config_t bus = {};
  bus.sclk_io_num = PIN_LCD_CLK;
  bus.data0_io_num = PIN_LCD_D0;
  bus.data1_io_num = PIN_LCD_D1;
  bus.data2_io_num = PIN_LCD_D2;
  bus.data3_io_num = PIN_LCD_D3;
  bus.max_transfer_sz = PANEL * STRIPE_ROWS * 2 * 2;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

  spi_device_interface_config_t dev = {};
  dev.command_bits = 8;
  dev.address_bits = 24;
  dev.mode = 0;
  dev.clock_speed_hz = 40 * 1000 * 1000;
  dev.spics_io_num = PIN_LCD_CS;
  dev.flags = SPI_DEVICE_HALFDUPLEX;
  dev.queue_size = 1;
  if (spi_bus_add_device(SPI2_HOST, &dev, &spi) != ESP_OK) return false;

  resetPanel();
  command(0x36, {0x00});                                 // normal orientation, RGB
  command(0x3A, {0x55});                                 // 16 bits per pixel
  command(0x11); delay(120);                             // wake up
  if (sh8601) { command(0x44, {0x01, 0xD1}); command(0x35, {0x00}); }
  else command(0xC4, {0x80});
  command(0x53, {0x20}); delay(10);
  if (!sh8601) command(0x63, {0xFF});
  command(0x51, {0x00});                                 // stay dark until the first picture
  command(0x29); delay(10);                              // display on
  return true;
}

void displayBrightness(uint8_t level) { command(0x51, {level}); }

// ---- Turning the picture. SCREEN_ROTATION plus whatever Balance mode asks for.
static float turnCos = 1, turnSin = 0;
static bool turned = false;

void displayTurn(float degrees) {
  degrees = remainderf(degrees + SCREEN_ROTATION, 360);
  turned = degrees != 0;
  turnCos = cosf(degrees * DEG_TO_RAD);
  turnSin = sinf(degrees * DEG_TO_RAD);
}

void displayToCanvas(int px, int py, int& x, int& y) {
  float dx = px - (PANEL - 1) / 2.0f, dy = py - (PANEL - 1) / 2.0f;
  x = constrain((int)((dx * turnCos + dy * turnSin + PANEL / 2) / 2), 0, CANVAS - 1);
  y = constrain((int)((dy * turnCos - dx * turnSin + PANEL / 2) / 2), 0, CANVAS - 1);
}

// Copies canvas rows into a stripe: double each pixel and swap its bytes.
static void fillStripe(uint16_t* out, const uint16_t* canvas, int row, int rows) {
  if (!turned) {
    for (int y = row; y < row + rows; y++, out += PANEL * 2) {
      const uint16_t* p = canvas + y * CANVAS;
      uint16_t* o = out;
      for (int x = 0; x < CANVAS; x++) {
        uint16_t c = __builtin_bswap16(*p++);
        *o++ = c; *o++ = c;
      }
      memcpy(out + PANEL, out, PANEL * 2);
    }
    return;
  }
  // Turned: for each screen pixel inside the glass circle, look up where it came from.
  // Positions are whole numbers with 16 extra bits of fraction, which is faster than floats.
  const int stepU = (int)(turnCos * 32768), stepV = (int)(-turnSin * 32768);   // half a canvas pixel
  const float mid = (PANEL - 1) / 2.0f, r = mid - 1;
  for (int y = row * 2; y < (row + rows) * 2; y++, out += PANEL) {
    float dy = y - mid, d = r * r - dy * dy;
    int half = d > 0 ? (int)sqrtf(d) : 0, x0 = (int)mid - half, x1 = (int)mid + half;
    memset(out, 0, PANEL * 2);
    float dx = x0 - mid;
    int u = (int)((dx * turnCos + dy * turnSin + PANEL / 2) * 32768);
    int v = (int)((dy * turnCos - dx * turnSin + PANEL / 2) * 32768);
    for (int x = x0; x <= x1; x++, u += stepU, v += stepV)
      out[x] = __builtin_bswap16(canvas[(v >> 16) * CANVAS + (u >> 16)]);
  }
}

void displayShow(const uint16_t* canvas) {
  static spi_transaction_t t;
  bool busy = false;
  int which = 0;
  for (int row = 0; row < CANVAS; row += STRIPE_ROWS, which ^= 1) {
    int rows = min(STRIPE_ROWS, CANVAS - row);
    fillStripe(stripe[which], canvas, row, rows);        // prepare while the last one is sending
    spi_transaction_t* done;
    if (busy) ESP_ERROR_CHECK(spi_device_get_trans_result(spi, &done, portMAX_DELAY));
    int x0 = columnOffset, x1 = x0 + PANEL - 1, y0 = row * 2, y1 = y0 + rows * 2 - 1;
    command(0x2A, {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1});
    command(0x2B, {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1});
    t = {};
    t.flags = SPI_TRANS_MODE_QIO;                        // pixels use all four wires
    t.cmd = 0x32;
    t.addr = 0x2C << 8;
    t.length = PANEL * rows * 2 * 16;
    t.tx_buffer = stripe[which];
    ESP_ERROR_CHECK(spi_device_queue_trans(spi, &t, portMAX_DELAY));
    busy = true;
  }
  spi_transaction_t* done;
  ESP_ERROR_CHECK(spi_device_get_trans_result(spi, &done, portMAX_DELAY));
}
