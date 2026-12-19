// Praatrobotje - rond scherm (ST77916, QSPI) op de Waveshare ESP32-S3-LCD-1.85.
// Eigen kleine driver op esp_lcd (zit in de Arduino-core), naar de werkwijze van Waveshare's ESP-IDF-demo:
//   commando  = (0x02 << 24) | (cmd << 8), parameters 8 bit
//   pixels    = (0x32 << 24) | (0x2C << 8)
//   reset via de IO-uitbreider TCA9554 (EXIO2), achtergrondlicht op GPIO5 (PWM).
// Er wordt getekend op een doek van 360x360 in PSRAM (Adafruit_GFX, dus tekst, cirkels enz. werken),
// dat per strook van 24 regels via DMA naar het scherm gaat.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_heap_caps.h"
#include "freertos/semphr.h"
#include "bord.h"

// ---------------------------------------------------------------- doek in PSRAM
class Doek : public Adafruit_GFX {
 public:
  uint16_t *buf = nullptr;
  Doek(int16_t w, int16_t h) : Adafruit_GFX(w, h) {
    buf = (uint16_t *)heap_caps_malloc((size_t)w * h * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }
  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if ((uint16_t)x < (uint16_t)WIDTH && (uint16_t)y < (uint16_t)HEIGHT) buf[y * WIDTH + x] = c;
  }
  void fillScreen(uint16_t c) override {
    for (int i = 0; i < WIDTH * HEIGHT; i++) buf[i] = c;
  }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) override {
    if ((uint16_t)y >= (uint16_t)HEIGHT) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > WIDTH) w = WIDTH - x;
    for (int i = 0; i < w; i++) buf[y * WIDTH + x + i] = c;
  }
  uint16_t pixel(int x, int y) const { return buf[y * WIDTH + x]; }
};

// ---------------------------------------------------------------- init-tabel van Waveshare (vendor_specific_init_new)
struct InitCmd { uint8_t cmd; uint8_t data[14]; uint8_t len; uint8_t wacht; };
static const InitCmd ST77916_INIT[] = {
  {0xF0, {0x28}, 1, 0}, {0xF2, {0x28}, 1, 0}, {0x73, {0xF0}, 1, 0}, {0x7C, {0xD1}, 1, 0},
  {0x83, {0xE0}, 1, 0}, {0x84, {0x61}, 1, 0}, {0xF2, {0x82}, 1, 0}, {0xF0, {0x00}, 1, 0},
  {0xF0, {0x01}, 1, 0}, {0xF1, {0x01}, 1, 0}, {0xB0, {0x56}, 1, 0}, {0xB1, {0x4D}, 1, 0},
  {0xB2, {0x24}, 1, 0}, {0xB4, {0x87}, 1, 0}, {0xB5, {0x44}, 1, 0}, {0xB6, {0x8B}, 1, 0},
  {0xB7, {0x40}, 1, 0}, {0xB8, {0x86}, 1, 0}, {0xBA, {0x00}, 1, 0}, {0xBB, {0x08}, 1, 0},
  {0xBC, {0x08}, 1, 0}, {0xBD, {0x00}, 1, 0}, {0xC0, {0x80}, 1, 0}, {0xC1, {0x10}, 1, 0},
  {0xC2, {0x37}, 1, 0}, {0xC3, {0x80}, 1, 0}, {0xC4, {0x10}, 1, 0}, {0xC5, {0x37}, 1, 0},
  {0xC6, {0xA9}, 1, 0}, {0xC7, {0x41}, 1, 0}, {0xC8, {0x01}, 1, 0}, {0xC9, {0xA9}, 1, 0},
  {0xCA, {0x41}, 1, 0}, {0xCB, {0x01}, 1, 0}, {0xD0, {0x91}, 1, 0}, {0xD1, {0x68}, 1, 0},
  {0xD2, {0x68}, 1, 0}, {0xF5, {0x00, 0xA5}, 2, 0}, {0xDD, {0x4F}, 1, 0}, {0xDE, {0x4F}, 1, 0},
  {0xF1, {0x10}, 1, 0}, {0xF0, {0x00}, 1, 0}, {0xF0, {0x02}, 1, 0},
  {0xE0, {0xF0, 0x0A, 0x10, 0x09, 0x09, 0x36, 0x35, 0x33, 0x4A, 0x29, 0x15, 0x15, 0x2E, 0x34}, 14, 0},
  {0xE1, {0xF0, 0x0A, 0x0F, 0x08, 0x08, 0x05, 0x34, 0x33, 0x4A, 0x39, 0x15, 0x15, 0x2D, 0x33}, 14, 0},
  {0xF0, {0x10}, 1, 0}, {0xF3, {0x10}, 1, 0}, {0xE0, {0x07}, 1, 0}, {0xE1, {0x00}, 1, 0},
  {0xE2, {0x00}, 1, 0}, {0xE3, {0x00}, 1, 0}, {0xE4, {0xE0}, 1, 0}, {0xE5, {0x06}, 1, 0},
  {0xE6, {0x21}, 1, 0}, {0xE7, {0x01}, 1, 0}, {0xE8, {0x05}, 1, 0}, {0xE9, {0x02}, 1, 0},
  {0xEA, {0xDA}, 1, 0}, {0xEB, {0x00}, 1, 0}, {0xEC, {0x00}, 1, 0}, {0xED, {0x0F}, 1, 0},
  {0xEE, {0x00}, 1, 0}, {0xEF, {0x00}, 1, 0}, {0xF8, {0x00}, 1, 0}, {0xF9, {0x00}, 1, 0},
  {0xFA, {0x00}, 1, 0}, {0xFB, {0x00}, 1, 0}, {0xFC, {0x00}, 1, 0}, {0xFD, {0x00}, 1, 0},
  {0xFE, {0x00}, 1, 0}, {0xFF, {0x00}, 1, 0}, {0x60, {0x40}, 1, 0}, {0x61, {0x04}, 1, 0},
  {0x62, {0x00}, 1, 0}, {0x63, {0x42}, 1, 0}, {0x64, {0xD9}, 1, 0}, {0x65, {0x00}, 1, 0},
  {0x66, {0x00}, 1, 0}, {0x67, {0x00}, 1, 0}, {0x68, {0x00}, 1, 0}, {0x69, {0x00}, 1, 0},
  {0x6A, {0x00}, 1, 0}, {0x6B, {0x00}, 1, 0}, {0x70, {0x40}, 1, 0}, {0x71, {0x03}, 1, 0},
  {0x72, {0x00}, 1, 0}, {0x73, {0x42}, 1, 0}, {0x74, {0xD8}, 1, 0}, {0x75, {0x00}, 1, 0},
  {0x76, {0x00}, 1, 0}, {0x77, {0x00}, 1, 0}, {0x78, {0x00}, 1, 0}, {0x79, {0x00}, 1, 0},
  {0x7A, {0x00}, 1, 0}, {0x7B, {0x00}, 1, 0}, {0x80, {0x48}, 1, 0}, {0x81, {0x00}, 1, 0},
  {0x82, {0x06}, 1, 0}, {0x83, {0x02}, 1, 0}, {0x84, {0xD6}, 1, 0}, {0x85, {0x04}, 1, 0},
  {0x86, {0x00}, 1, 0}, {0x87, {0x00}, 1, 0}, {0x88, {0x48}, 1, 0}, {0x89, {0x00}, 1, 0},
  {0x8A, {0x08}, 1, 0}, {0x8B, {0x02}, 1, 0}, {0x8C, {0xD8}, 1, 0}, {0x8D, {0x04}, 1, 0},
  {0x8E, {0x00}, 1, 0}, {0x8F, {0x00}, 1, 0}, {0x90, {0x48}, 1, 0}, {0x91, {0x00}, 1, 0},
  {0x92, {0x0A}, 1, 0}, {0x93, {0x02}, 1, 0}, {0x94, {0xDA}, 1, 0}, {0x95, {0x04}, 1, 0},
  {0x96, {0x00}, 1, 0}, {0x97, {0x00}, 1, 0}, {0x98, {0x48}, 1, 0}, {0x99, {0x00}, 1, 0},
  {0x9A, {0x0C}, 1, 0}, {0x9B, {0x02}, 1, 0}, {0x9C, {0xDC}, 1, 0}, {0x9D, {0x04}, 1, 0},
  {0x9E, {0x00}, 1, 0}, {0x9F, {0x00}, 1, 0}, {0xA0, {0x48}, 1, 0}, {0xA1, {0x00}, 1, 0},
  {0xA2, {0x05}, 1, 0}, {0xA3, {0x02}, 1, 0}, {0xA4, {0xD5}, 1, 0}, {0xA5, {0x04}, 1, 0},
  {0xA6, {0x00}, 1, 0}, {0xA7, {0x00}, 1, 0}, {0xA8, {0x48}, 1, 0}, {0xA9, {0x00}, 1, 0},
  {0xAA, {0x07}, 1, 0}, {0xAB, {0x02}, 1, 0}, {0xAC, {0xD7}, 1, 0}, {0xAD, {0x04}, 1, 0},
  {0xAE, {0x00}, 1, 0}, {0xAF, {0x00}, 1, 0}, {0xB0, {0x48}, 1, 0}, {0xB1, {0x00}, 1, 0},
  {0xB2, {0x09}, 1, 0}, {0xB3, {0x02}, 1, 0}, {0xB4, {0xD9}, 1, 0}, {0xB5, {0x04}, 1, 0},
  {0xB6, {0x00}, 1, 0}, {0xB7, {0x00}, 1, 0}, {0xB8, {0x48}, 1, 0}, {0xB9, {0x00}, 1, 0},
  {0xBA, {0x0B}, 1, 0}, {0xBB, {0x02}, 1, 0}, {0xBC, {0xDB}, 1, 0}, {0xBD, {0x04}, 1, 0},
  {0xBE, {0x00}, 1, 0}, {0xBF, {0x00}, 1, 0}, {0xC0, {0x10}, 1, 0}, {0xC1, {0x47}, 1, 0},
  {0xC2, {0x56}, 1, 0}, {0xC3, {0x65}, 1, 0}, {0xC4, {0x74}, 1, 0}, {0xC5, {0x88}, 1, 0},
  {0xC6, {0x99}, 1, 0}, {0xC7, {0x01}, 1, 0}, {0xC8, {0xBB}, 1, 0}, {0xC9, {0xAA}, 1, 0},
  {0xD0, {0x10}, 1, 0}, {0xD1, {0x47}, 1, 0}, {0xD2, {0x56}, 1, 0}, {0xD3, {0x65}, 1, 0},
  {0xD4, {0x74}, 1, 0}, {0xD5, {0x88}, 1, 0}, {0xD6, {0x99}, 1, 0}, {0xD7, {0x01}, 1, 0},
  {0xD8, {0xBB}, 1, 0}, {0xD9, {0xAA}, 1, 0}, {0xF3, {0x01}, 1, 0}, {0xF0, {0x00}, 1, 0},
  {0x21, {0x00}, 1, 0}, {0x11, {0x00}, 1, 120}, {0x29, {0x00}, 1, 0},
};
static const uint32_t ST77916_ID_NIEUW = 0x00027F7F;   // reg 0x04 = 00 02 7F 7F: dan gebruikt Waveshare deze tabel

// ---------------------------------------------------------------- scherm
class RondScherm {
 public:
  Doek *doek = nullptr;
  bool ok = false, uitbreiderOk = false;
  uint32_t paneelId = 0;

  bool begin() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    // IO-uitbreider: alles uitgang, alles hoog, dan het scherm resetten (EXIO2: 10 ms laag, 50 ms hoog)
    uitbreiderOk = schrijfTca(0x03, 0x00) && schrijfTca(0x01, exioUit);
    exio(EXIO_BIT_LCD_RST, false); delay(10);
    exio(EXIO_BIT_LCD_RST, true); delay(50);
    ledcAttach(PIN_LCD_BL, 4000, 13);              // 19-12: 5000 Hz x 13 bit past niet op de 40 MHz-klok, scherm bleef zwart
    ledcWrite(PIN_LCD_BL, 0);

    vrij = xSemaphoreCreateCounting(2, 2);
    for (int i = 0; i < 2; i++)
      strook[i] = (uint16_t *)heap_caps_malloc(SCHERM_B * STROOK * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    doek = new Doek(SCHERM_B, SCHERM_H);
    if (!strook[0] || !strook[1] || !doek->buf) return false;

    spi_bus_config_t bus = {};
    bus.data0_io_num = PIN_LCD_D0; bus.data1_io_num = PIN_LCD_D1; bus.sclk_io_num = PIN_LCD_SCK;
    bus.data2_io_num = PIN_LCD_D2; bus.data3_io_num = PIN_LCD_D3;
    bus.data4_io_num = -1; bus.data5_io_num = -1; bus.data6_io_num = -1; bus.data7_io_num = -1;
    bus.max_transfer_sz = SCHERM_B * STROOK * 2 + 64;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

    // net als de demo: eerst langzaam het paneel-ID lezen, dan snel verder
    if (!maakIo(3 * 1000 * 1000)) return false;
    uint8_t id[4] = {0};
    if (esp_lcd_panel_io_rx_param(io, (0x0B << 24) | (0x04 << 8), id, 4) == ESP_OK)
      paneelId = ((uint32_t)id[0] << 24) | ((uint32_t)id[1] << 16) | ((uint32_t)id[2] << 8) | id[3];
    esp_lcd_panel_io_del(io); io = nullptr;
    if (!maakIo(80 * 1000 * 1000)) return false;

    uint8_t v = 0x00; cmd(0x36, &v, 1);          // MADCTL: RGB, geen spiegeling
    v = 0x55; cmd(0x3A, &v, 1);                  // 16 bit per pixel
    for (const auto &c : ST77916_INIT) { cmd(c.cmd, c.data, c.len); if (c.wacht) delay(c.wacht); }

    doek->fillScreen(0);
    ok = true;
    toon();
    return true;
  }

  bool nieuweTabelPast() const { return paneelId == ST77916_ID_NIEUW; }

  void helderheid(int procent) {                 // 0..100, zelfde formule als de Waveshare-demo
    procent = constrain(procent, 0, 100);
    ledcWrite(PIN_LCD_BL, procent == 0 ? 0 : 8191 - 81 * (100 - procent));
  }

  // het hele doek naar het scherm
  void toon() {
    if (!ok) return;
    int k = 0;
    for (int y = 0; y < SCHERM_H; y += STROOK) {
      int n = min(STROOK, SCHERM_H - y);
      xSemaphoreTake(vrij, portMAX_DELAY);
      uint16_t *s = strook[k]; k ^= 1;
      const uint16_t *bron = doek->buf + y * SCHERM_B;
      for (int i = 0; i < SCHERM_B * n; i++) s[i] = __builtin_bswap16(bron[i]);   // scherm wil hoge byte eerst
      venster(0, y, SCHERM_B - 1, y + n - 1);
      esp_lcd_panel_io_tx_color(io, (0x32 << 24) | (0x2C << 8), s, SCHERM_B * n * 2);
    }
  }

 private:
  static constexpr int STROOK = 24;      // constexpr: mag via min() gebruikt worden zonder losse definitie
  esp_lcd_panel_io_handle_t io = nullptr;
  uint16_t *strook[2] = {nullptr, nullptr};
  SemaphoreHandle_t vrij = nullptr;
  uint8_t exioUit = 0xFF;

  static bool klaar(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *ctx) {
    BaseType_t wakker = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &wakker);
    return wakker == pdTRUE;
  }
  bool maakIo(int hz) {
    esp_lcd_panel_io_spi_config_t c = {};
    c.cs_gpio_num = (gpio_num_t)PIN_LCD_CS; c.dc_gpio_num = (gpio_num_t)-1;   // IDF 6.1: gpio_num_t, IDF 5.x: int
    c.spi_mode = 0; c.pclk_hz = hz;
    c.trans_queue_depth = 10; c.on_color_trans_done = klaar; c.user_ctx = vrij;
    c.lcd_cmd_bits = 32; c.lcd_param_bits = 8; c.flags.quad_mode = 1;
    return esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &c, &io) == ESP_OK;
  }
  void cmd(uint8_t c, const uint8_t *d, size_t n) {
    esp_lcd_panel_io_tx_param(io, (0x02 << 24) | ((uint32_t)c << 8), d, n);
  }
  void venster(int x0, int y0, int x1, int y1) {
    uint8_t k[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
    cmd(0x2A, k, 4);
    uint8_t r[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
    cmd(0x2B, r, 4);
  }
  bool schrijfTca(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(TCA9554_ADRES); Wire.write(reg); Wire.write(val);
    return Wire.endTransmission() == 0;
  }
  void exio(uint8_t bit, bool hoog) {
    if (hoog) exioUit |= (1 << bit); else exioUit &= ~(1 << bit);
    schrijfTca(0x01, exioUit);
  }
};
