#include "display.h"

#define LGFX_USE_V1
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <lvgl.h>

#include "config.h"
#include "pins.h"
#include "settings.h"

namespace {

constexpr int WIDTH = 240;
constexpr int HEIGHT = 240;
constexpr int BUFFER_LINES = 40;  // LVGL zeichnet in Streifen von 40 Zeilen
constexpr uint8_t BACKLIGHT_CHANNEL = 0;

// Konfiguration aus Elecrows Beispielcode uebernommen
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01 panel;
  lgfx::Bus_SPI bus;

 public:
  LGFX() {
    {
      auto cfg = bus.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 80000000;
      cfg.freq_read = 20000000;
      cfg.spi_3wire = true;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = PIN_LCD_SCLK;
      cfg.pin_mosi = PIN_LCD_MOSI;
      cfg.pin_miso = -1;
      cfg.pin_dc = PIN_LCD_DC;
      bus.config(cfg);
      panel.setBus(&bus);
    }
    {
      auto cfg = panel.config();
      cfg.pin_cs = PIN_LCD_CS;
      cfg.pin_rst = PIN_LCD_RST;
      cfg.pin_busy = -1;
      cfg.memory_width = WIDTH;
      cfg.memory_height = HEIGHT;
      cfg.panel_width = WIDTH;
      cfg.panel_height = HEIGHT;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = false;
      cfg.invert = true;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      panel.config(cfg);
    }
    setPanel(&panel);
  }
};

LGFX gfx;
lv_disp_draw_buf_t drawBuf;
lv_disp_drv_t dispDrv;

void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *pixels) {
  const uint32_t w = area->x2 - area->x1 + 1;
  const uint32_t h = area->y2 - area->y1 + 1;
  gfx.startWrite();
  gfx.pushImageDMA(area->x1, area->y1, w, h, reinterpret_cast<lgfx::rgb565_t *>(&pixels->full));
  gfx.endWrite();  // wartet, bis der DMA-Transfer fertig ist
  lv_disp_flush_ready(drv);
}

}  // namespace

namespace display {

void begin() {
  // Stromversorgung des Displays einschalten
  pinMode(PIN_POWER_1, OUTPUT);
  digitalWrite(PIN_POWER_1, HIGH);
  pinMode(PIN_POWER_2, OUTPUT);
  digitalWrite(PIN_POWER_2, HIGH);
  pinMode(PIN_POWER_LED, OUTPUT);
  digitalWrite(PIN_POWER_LED, LOW);

  gfx.init();
  gfx.initDMA();
  gfx.fillScreen(TFT_BLACK);

  // Hintergrundbeleuchtung erst einschalten, wenn das Bild schwarz ist
  ledcSetup(BACKLIGHT_CHANNEL, 5000, 8);
  ledcAttachPin(PIN_LCD_BL, BACKLIGHT_CHANNEL);
  setBrightness(settings::get().brightness);

  lv_init();

  // Zwei Zeichenpuffer im internen, DMA-faehigen RAM (je 240 x 40 Pixel)
  const size_t pixels = WIDTH * BUFFER_LINES;
  auto *buf1 = static_cast<lv_color_t *>(heap_caps_malloc(pixels * sizeof(lv_color_t), MALLOC_CAP_DMA));
  auto *buf2 = static_cast<lv_color_t *>(heap_caps_malloc(pixels * sizeof(lv_color_t), MALLOC_CAP_DMA));
  lv_disp_draw_buf_init(&drawBuf, buf1, buf2, pixels);

  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res = WIDTH;
  dispDrv.ver_res = HEIGHT;
  dispDrv.flush_cb = flush;
  dispDrv.draw_buf = &drawBuf;
  lv_disp_drv_register(&dispDrv);
}

void setBrightness(uint8_t percent) {
  if (percent > 100) percent = 100;
  ledcWrite(BACKLIGHT_CHANNEL, (percent * 255u) / 100u);
}

}  // namespace display
