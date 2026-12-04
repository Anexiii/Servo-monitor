// PANTALLA: LovyanGFX para la ST7789 1.3" 240x240 (versión SIN pin CS).
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "config.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM luz;

 public:
  LGFX() {
    {
      auto cfg = bus.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 3;  // obligatorio en las pantallas sin pin CS
      cfg.freq_write = VELOCIDAD_SPI;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = true;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = PIN_SCK;
      cfg.pin_mosi = PIN_MOSI;
      cfg.pin_miso = -1;
      cfg.pin_dc = PIN_DC;
      bus.config(cfg);
      panel.setBus(&bus);
    }
    {
      auto cfg = panel.config();
      cfg.pin_cs = -1;
      cfg.pin_rst = PIN_RES;
      cfg.pin_busy = -1;
      cfg.panel_width = 240;
      cfg.panel_height = 240;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = false;
      cfg.invert = INVERTIR_COLORES;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      panel.config(cfg);
    }
    {
      auto cfg = luz.config();
      cfg.pin_bl = PIN_BLK;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      luz.config(cfg);
      panel.setLight(&luz);
    }
    setPanel(&panel);
  }
};
