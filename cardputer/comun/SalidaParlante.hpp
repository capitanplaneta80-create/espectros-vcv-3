// SalidaParlante.hpp — ESPECTROS para Cardputer · la última etapa antes del parlante: volumen y limitador
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// El parlante del Cardputer (M5Unified, magnification 16) multiplica cada muestra por (volumen/64)²: con el volumen
// en 64 la ganancia es 1, y por encima se recorta en seco (saturación y clics). Por eso el volumen del parlante queda
// fijo en VOLUMEN_UNIDAD y el VOLUMEN se aplica aquí, en digital, seguido de un limitador con anticipación: puede
// subir el nivel (hasta 200 %) pero nunca pasa del 90 % de la escala. Sin dependencias de plataforma: se prueba en
// el computador.
#pragma once
#include <math.h>
#include <stdint.h>
#include "comun/Salida.hpp"

namespace comun {

static const uint8_t VOLUMEN_UNIDAD = 64;   // ganancia 1 en el parlante del Cardputer

class SalidaParlante {
 public:
  void init(float sr) {
    lim_.init(sr); lim_.techo = 0.9f;
    a_ = 1.f - expf(-1.f / (0.03f * sr));   // el volumen se desliza en 30 ms: sin escalones
    g_ = gObj_;
  }
  void volumen(float v) { if (v < 0.f) v = 0.f; if (v > 2.f) v = 2.f; gObj_ = v; }   // 100 % = ganancia 1 · 200 % = el doble (+6 dB)
  void silencio(bool si) { mudo_ = si; }
  // una muestra (±1 nominal) → int16 para el parlante, sin recortes
  inline int16_t operator()(float x) {
    float objetivo = gObj_; if (mudo_) objetivo = 0.f;
    g_ += (objetivo - g_) * a_;
    if (!(x == x)) x = 0.f;                // nunca un NaN al parlante
    float y = lim_.process(x * g_);
    if (y > 0.95f) y = 0.95f;
    if (y < -0.95f) y = -0.95f;
    pico_ = fmaxf(pico_ * 0.99995f, fabsf(y));
    return (int16_t)(y * 32767.f);
  }
  float pico() const { return pico_; }     // para el medidor de la pantalla
  float reduccion() const { return lim_.g; }   // < 1 cuando el limitador trabaja

 private:
  espectros::Limitador lim_;
  float g_ = 1.f, gObj_ = 1.f, a_ = 0.001f, pico_ = 0.f;
  bool mudo_ = false;
};

}  // namespace comun
