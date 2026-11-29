// Term512.hpp — ESPECTROS para Cardputer · la pantalla TERM512 (ILI9341 o ST7789, 320×240) en el bus SPI2
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Cableado de la guía de Prokuon/term512: SCL G40 · SDA G14 · DC G6 · CS G5 · RES G3 (la SD comparte el bus).
// Solo para el aparato (usa el bus SPI del ESP32).
#pragma once
#include <M5Cardputer.h>
#if __has_include(<lgfx/v1/panel/Panel_ILI9341.hpp>)
#include <lgfx/v1/panel/Panel_ILI9341.hpp>   // LovyanGFX completo
#else
#include "Panel_ILI9341.hpp"                 // M5GFX no lo trae: copia de LovyanGFX (vía AREA512)
#endif
#include <lgfx/v1/panel/Panel_ST7789.hpp>

namespace comun {

class Term512 {
 public:
  static const int TFT_SCLK = 40, TFT_MOSI = 14, TFT_MISO = 39, TFT_DC = 6, TFT_CS = 5, TFT_RST = 3, SD_CS = 12;
  lgfx::LGFX_Device dispositivo;

  // st7789: el otro chip posible · invertir: colores en negativo · hz: velocidad del bus
  void iniciar(bool st7789, bool invertir, uint32_t hz) {
    pinMode(SD_CS, OUTPUT); digitalWrite(SD_CS, HIGH);   // la SD comparte el bus: deseleccionada
    auto bc = bus_.config();
    bc.spi_host = SPI2_HOST; bc.spi_mode = 0;
    bc.freq_write = hz; bc.freq_read = 8000000;
    bc.pin_sclk = TFT_SCLK; bc.pin_mosi = TFT_MOSI; bc.pin_miso = TFT_MISO; bc.pin_dc = TFT_DC;
    bc.spi_3wire = false; bc.use_lock = true; bc.dma_channel = SPI_DMA_CH_AUTO;
    bus_.config(bc);
    st_ = st7789;
    lgfx::Panel_Device* panel = st7789 ? (lgfx::Panel_Device*)&panelST_ : (lgfx::Panel_Device*)&panelILI_;
    panel->setBus(&bus_);
    auto pc = panel->config();
    pc.pin_cs = TFT_CS; pc.pin_rst = TFT_RST; pc.pin_busy = -1;
    pc.memory_width = 240; pc.memory_height = 320; pc.panel_width = 240; pc.panel_height = 320;
    pc.offset_x = 0; pc.offset_y = 0;
    pc.offset_rotation = st7789 ? 0 : 2;   // igual que AREA512 para la ILI9341
    pc.readable = false; pc.rgb_order = false; pc.dlen_16bit = false;
    pc.invert = st7789;                    // la ST7789 suele venir invertida; INVERTIR se aplica encima
    pc.bus_shared = true;
    panel->config(pc);
    dispositivo.setPanel(panel);
    dispositivo.init();
    dispositivo.setRotation(1);            // 320×240 apaisada, como la usa la carcasa
    dispositivo.invertDisplay(invertir);
    dispositivo.fillScreen(TFT_BLACK);
  }
  void invertir(bool si) { dispositivo.invertDisplay(si); }   // relativa a la de config

 private:
  lgfx::Bus_SPI bus_;
  lgfx::Panel_ILI9341 panelILI_;
  lgfx::Panel_ST7789 panelST_;
  bool st_ = false;
};

}  // namespace comun
