// cardputer_salida_test.cpp — la etapa de salida al parlante (SalidaParlante) nunca recorta
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//   g++ -std=c++11 -O2 -Inucleos -Icardputer/comun -Icardputer/lyapunov/src -Icardputer/minkowski/src
//       test/cardputer_salida_test.cpp -o /tmp/cst && /tmp/cst
#include <stdio.h>
#include <stdlib.h>
#include "SalidaParlante.hpp"
#include "lyapunov/Nucleo.hpp"
#include "minkowski/Nucleo.hpp"
#include "ganglio/Nucleo.hpp"
#include "rydberg/Nucleo.hpp"
#include "comun/Sonoridades.hpp"
using namespace comun;
static int fallas = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fallas; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const float SR = 32000.f;

struct Medida { int pico = 0, enTope = 0, saltos = 0; int prev = 0; double suma2 = 0; long n = 0;
  void operator()(int16_t v) { const int a = abs(v); if (a > pico) pico = a; if (a >= 31100) ++enTope; if (abs(v - prev) > 16384) ++saltos; prev = v; suma2 += (double)v * v; ++n; }
  double rms() const { return sqrt(suma2 / n) / 32767.0; } };

int main() {
  // ---- señales extremas al 200 %: cuadrada a escala completa, impulsos, ruido, NaN
  const char* nombres[4] = {"cuadrada 1,0", "impulsos 3,0", "ruido 2,0", "NaN"};
  for (int caso = 0; caso < 4; ++caso) {
    SalidaParlante sp; sp.volumen(2.f); sp.init(SR);
    Medida m; uint32_t r = 1;
    for (int i = 0; i < (int)SR * 4; ++i) {
      float x = 0;
      if (caso == 0) x = ((i / 40) & 1) ? 1.f : -1.f;
      else if (caso == 1) x = (i % 4000 == 0) ? 3.f : 0.f;
      else if (caso == 2) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; x = 2.f * ((int32_t)r / 2147483648.f); }
      else x = (i % 100 == 0) ? NAN : 0.3f;
      m(sp(x));
    }
    CHECK(m.pico <= 31130, "%s: pico %d", nombres[caso], m.pico);
    printf("%-13s al 200 %%: pico %.3f de la escala\n", nombres[caso], m.pico / 32767.0);
  }
  // ---- el volumen se desliza: un salto de 0 a 200 % no produce escalón
  { SalidaParlante sp; sp.volumen(0.f); sp.init(SR); Medida m; for (int i = 0; i < 3200; ++i) m(sp(0.5f * sinf(i * 0.05f))); sp.volumen(2.f);
    for (int i = 0; i < 32000; ++i) m(sp(0.5f * sinf(i * 0.05f)));
    CHECK(m.saltos == 0, "escalón de volumen: %d saltos", m.saltos); }

  // ---- LYAPUNOV con su cadena completa (sonoridad pulsada, paso alto) y MINKOWSKI, al 100 % y al 200 %
  for (int vol = 1; vol <= 2; ++vol) {
    static lyap::Nucleo n; static espectros::Sonoridades<8, 4, 2> so; espectros::Biquad hp; SalidaParlante sp; Medida m;
    n.sonido = lyap::FM; n.f0 = 0.354f; n.baseHz = 220.f; n.notasMelodia = true;
    const float sl[5] = {0, 231, 474, 717, 955}; n.afin.n = 5; for (int i = 0; i < 5; ++i) n.afin.cents[i] = sl[i]; n.afin.raizHz = 220.f;
    n.init(SR); so.afin = &n.afin; so.init(SR); so.elegir(9); hp.highpass(SR, 110.f); sp.volumen((float)vol); sp.init(SR);
    for (int i = 0; i < (int)SR * 30; ++i) {
      float A, B, M; n.process(A, B, M);
      if (n.notaA.on) so.nota(n.notaA.hz, n.notaA.vel, 0.25f);
      if (n.notaB.on) so.nota(n.notaB.hz, n.notaB.vel, 0.25f);
      if (n.tonos) { so.tono(0, n.tonoA.hz, n.tonoA.amp); so.tono(1, n.tonoB.hz, n.tonoB.amp); }
      m(sp(hp.process(so.process(M))));
    }
    CHECK(m.pico <= 31130 && m.saltos == 0, "LYAPUNOV %d00 %%: pico %d saltos %d", vol, m.pico, m.saltos);
    printf("LYAPUNOV  al %d00 %%: pico %.2f, rms %.3f, %d muestras en el limitador, %d saltos\n", vol, m.pico / 32767.0, m.rms(), m.enTope, m.saltos);
  }
  for (int vol = 1; vol <= 2; ++vol) {
    static mink::Nucleo n; SalidaParlante sp; Medida m;
    n.betaObj = 0.8f; n.fuentes = 8; n.init(SR); sp.volumen((float)vol); sp.init(SR);
    for (int i = 0; i < (int)SR * 30; ++i) { float I, D; n.process(I, D); m(sp(0.5f * (I + D))); }
    CHECK(m.pico <= 31130 && m.saltos == 0, "MINKOWSKI %d00 %%: pico %d saltos %d", vol, m.pico, m.saltos);
    printf("MINKOWSKI al %d00 %%: pico %.2f, rms %.3f, %d saltos\n", vol, m.pico / 32767.0, m.rms(), m.saltos);
  }
  for (int vol = 1; vol <= 2; ++vol) {
    static ganglio::Nucleo n; SalidaParlante sp; Medida m;
    n.init(SR); sp.volumen((float)vol); sp.init(SR);
    for (int i = 0; i < (int)SR * 30; ++i) { float I, D; n.process(I, D); m(sp(0.5f * (I + D))); }
    CHECK(m.pico <= 31130, "GANGLIO %d00 %%: pico %d", vol, m.pico);
    printf("GANGLIO   al %d00 %%: pico %.2f, rms %.3f, %d saltos\n", vol, m.pico / 32767.0, m.rms(), m.saltos);
  }
  for (int vol = 1; vol <= 2; ++vol) {
    static rydberg::Nucleo n; SalidaParlante sp; Medida m;
    n.init(SR); sp.volumen((float)vol); sp.init(SR);
    for (int i = 0; i < (int)SR * 30; ++i) { float I, D; n.process(I, D); m(sp(0.5f * (I + D))); }
    CHECK(m.pico <= 31130, "RYDBERG %d00 %%: pico %d", vol, m.pico);
    printf("RYDBERG   al %d00 %%: pico %.2f, rms %.3f, %d saltos\n", vol, m.pico / 32767.0, m.rms(), m.saltos);
  }
  printf(fallas ? "\n%d FALLAS\n" : "salida al parlante: todo bien\n", fallas);
  return fallas ? 1 : 0;
}
