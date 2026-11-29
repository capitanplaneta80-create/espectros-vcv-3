// minkowski_test.cpp — prueba del núcleo de MINKOWSKI sin adaptador: la física, el audio y el CPU
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//   g++ -std=c++11 -O2 -fno-exceptions -fno-rtti -Inucleos test/minkowski_test.cpp -o /tmp/mt && /tmp/mt
#include <stdio.h>
#include <time.h>
#include "minkowski/Nucleo.hpp"

static int fallas = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fallas; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const float SR = 32000.f;

static void correr(mink::Nucleo& n, float seg, float* pico = nullptr, int* notas = nullptr) {
  const int N = (int)(seg * SR);
  for (int i = 0; i < N; ++i) {
    float a, b; n.process(a, b);
    if (!(a == a) || !(b == b)) { CHECK(false, "NaN"); return; }
    if (pico) *pico = fmaxf(*pico, fmaxf(fabsf(a), fabsf(b)));
    if (notas) *notas += n.nNotas;
  }
}

int main() {
  // ---- β armónicas: D = n exacto
  for (int i = 1; i < mink::N_ARMONICAS; ++i) {
    const float b = mink::BETA_ARMONICA[i], D = sqrtf((1 + b) / (1 - b));
    const float esperado[6] = {1, 1.25f, 4.f / 3.f, 1.5f, 2, 3};
    CHECK(fabsf(D - esperado[i]) < 1e-5f, "D(%s) = %f", mink::RAZON_ARMONICA[i], D);
  }
  CHECK(fabsf(mink::betaArmonica(0.62f) - 0.6f) < 1e-6f && fabsf(mink::betaArmonica(-0.4f) + 5.f / 13.f) < 1e-6f, "ajuste armónico");

  // ---- Doppler medido con β = 0,6: un reloj que se acerca llega ×2, uno que se aleja ×0,5
  static mink::Nucleo n;
  n.fuentes = 1; n.betaObj = 0.6f; n.armonicas = false; n.inercia = 0.01f; n.afin.atraccion = 0.f;
  n.init(SR);
  correr(n, 0.2f);
  float dMax = 0, dMin = 99;
  for (int k = 0; k < 600; ++k) { correr(n, 0.02f); dMax = fmaxf(dMax, n.f[0].D); dMin = fminf(dMin, n.f[0].D); }
  CHECK(fabsf(dMax - 2.f) < 0.03f, "D al acercarse %.3f (2)", dMax);
  CHECK(fabsf(dMin - 0.5f) < 0.03f, "D al alejarse %.3f (0,5)", dMin);
  CHECK(fabsf(n.gamma - 1.25f) < 1e-3f, "γ %.4f", n.gamma);
  CHECK(fabs(n.tObs / n.tauObs - 1.25) < 0.01, "dilatación %.4f", n.tObs / n.tauObs);
  CHECK(n.ticksCasa > n.ticksPropio, "el reloj de casa adelanta al propio: %u > %u", n.ticksCasa, n.ticksPropio);
  printf("β 0,6: D %.3f / %.3f, γ %.3f, casa %u ticks, propio %u\n", dMax, dMin, n.gamma, n.ticksCasa, n.ticksPropio);

  // ---- los tres modos, 60 s cada uno, con todas las fuentes: sin NaN, sin saturar, con notas
  const char* nombres[3] = {"INTERVALOS", "HIPÉRBOLAS", "GEMELOS"};
  for (int m = 0; m < 3; ++m) {
    static mink::Nucleo q;
    q.modo = m; q.fuentes = 8; q.betaObj = 0.8f; q.viaje = 8.f;
    q.afin.n = 5; q.afin.atraccion = 1.f; const float sl[5] = {0, 231, 474, 717, 955};
    for (int i = 0; i < 5; ++i) q.afin.cents[i] = sl[i];
    q.init(SR);
    float pico = 0; int notas = 0;
    const clock_t c0 = clock();
    correr(q, 60.f, &pico, &notas);
    const double cpu = (double)(clock() - c0) / CLOCKS_PER_SEC / 60.0 * 100.0;
    CHECK(pico < 0.99f, "%s pico %.3f", nombres[m], pico);
    CHECK(notas > 30, "%s solo %d notas", nombres[m], notas);
    if (m == 2) {
      CHECK(q.ciclos >= 4, "gemelos: %u ciclos", q.ciclos);
      CHECK(q.tauViajero < q.tc || q.tc < 1, "el viajero envejece menos");
    }
    printf("%-11s 60 s: %4d notas, pico %.2f, en otra parte %.1f, cpu %.2f %%\n", nombres[m], notas, pico, q.enOtraParte, cpu);
  }

  // ---- gemelos: al reencontrarse, el viajero tiene T/γ
  {
    static mink::Nucleo g;
    g.modo = mink::GEMELOS; g.betaObj = 0.6f; g.armonicas = false; g.viaje = 10.f; g.init(SR);
    bool visto = false; int acorde = 0;
    for (int i = 0; i < (int)(12 * SR); ++i) {
      float a, b; g.process(a, b);
      for (int k = 0; k < g.nNotas; ++k) if (g.notas[k].fuente < 0) ++acorde;
      if (g.reencuentro && !visto) { visto = true; CHECK(fabsf(g.tauViajero - 8.f) < 0.05f, "τ viajero %.3f (8)", g.tauViajero); }
    }
    CHECK(visto && acorde == 2, "reencuentro %d, notas del acorde %d", visto, acorde);
  }
  printf("estado del núcleo: %u bytes\n", (unsigned)sizeof(mink::Nucleo));
  printf(fallas ? "\n%d FALLAS\n" : "minkowski: todo bien\n", fallas);
  return fallas ? 1 : 0;
}
