// cardputer_minkowski_test.cpp — prueba en el computador del adaptador de MINKOWSKI para Cardputer
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//
//   g++ -std=c++11 -O2 -fno-exceptions -fno-rtti -Inucleos -Icardputer/comun -Icardputer/minkowski/src
//       test/cardputer_minkowski_test.cpp -o /tmp/cmt && /tmp/cmt
#include <stdio.h>
#include <stdlib.h>
#include "Interfaz.hpp"

using namespace mcard;
static int fallas = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fallas; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main() {
  // ---- de fábrica: serie armónica, 3:2 adelante, 220 Hz
  Ajustes a; a.deFabrica();
  CHECK(strstr(AFINACIONES[AFIN_ARMONICA].nombre, "Serie arm") == AFINACIONES[AFIN_ARMONICA].nombre, "afinación de fábrica: %s", AFINACIONES[AFIN_ARMONICA].nombre);
  static mink::Nucleo n; aplicar(a, n);
  CHECK(fabsf(n.baseHz - 220.f) < 0.01f && n.modo == mink::INTERVALOS && n.fuentes == 6 && n.armonicas, "aplicar");
  int k; CHECK(fabsf(mink::betaArmonica(a.v[P_BETA], &k) - 5.f / 13.f) < 1e-6f && k == 3, "3:2");
  int total = 0; Param lista[N_PARAMS];
  for (int g = 0; g < N_GRUPOS; ++g) total += paramsDe((Grupo)g, lista);
  CHECK(total == N_PARAMS, "grupos");
  for (int p = 0; p < N_PARAMS; ++p) for (int d = 0; d < 60; ++d) {
    char val[48], desc[64]; textoValor(a, (Param)p, val, sizeof val, desc, sizeof desc); a.mover((Param)p, 1);
    CHECK(strlen(val) < 47 && strlen(desc) < 63, "texto largo");
  }
  a.deFabrica(); a.v[P_NIVEL] = 9; a.sanear(); CHECK(a.v[P_NIVEL] == DEFS[P_NIVEL].def, "sanear");

  // ---- con ARMÓNICAS, las flechas saltan de razón en razón y no pasan de 3:1
  a.deFabrica();
  a.mover(P_BETA, 1); CHECK(fabsf(a.v[P_BETA] - 0.6f) < 1e-6f, "3:2 → 2:1: %f", a.v[P_BETA]);
  a.mover(P_BETA, 5); CHECK(fabsf(a.v[P_BETA] - 0.8f) < 1e-6f, "tope 3:1");
  a.mover(P_BETA, -5); CHECK(fabsf(a.v[P_BETA]) < 1e-6f, "reposo: %f", a.v[P_BETA]);
  a.mover(P_BETA, -1); CHECK(fabsf(a.v[P_BETA] + 9.f / 41.f) < 1e-6f, "−5:4");
  a.v[P_ARMON] = 0; a.v[P_BETA] = 0.5f; a.mover(P_BETA, 1); CHECK(fabsf(a.v[P_BETA] - 0.51f) < 1e-5f, "libre: pasos de 0,01");

  // ---- MIDI: RELOJES = cada reloj en su canal, saltando el 10
  a.deFabrica(); SalidaNotas s; configurar(s, a);
  CHECK(s.modo == MS_UNICO && s.porGrupo && s.grupos == 8, "relojes");
  Bytes b; s.preparar(b); CHECK(b.n == 8 * 23, "preparar 8 canales: %d", b.n);
  a.v[P_MCANAL] = 7; configurar(s, a);
  b.limpiar(); s.nota(330.f, 0.7f, 0.f, b, 3); CHECK((b.b[0] & 15) == 10, "reloj 4 desde el canal 7 → canal 11 (salta el 10): %d", (b.b[0] & 15) + 1);
  CHECK(fabsf(bendABeta(8192)) < 1e-6f && fabsf(bendABeta(16383) - 0.97f) < 0.01f && fabsf(bendABeta(0) + 0.97f) < 1e-4f, "bend → β");
  CHECK(notaABase(57) == 12.f, "La3 → base 220");

  // ---- el núcleo con Slendro y atracción total: los ticks en INTERVALOS caen en la escala
  a.deFabrica(); a.v[P_AFIN] = 1; a.v[P_ATRACCION] = 1; aplicar(a, n); cargarAfinacion(n, 1); n.init(32000.f);
  int ticks = 0, fuera = 0; float pico = 0, dMin = 9, dMax = 0;
  for (int i = 0; i < 32000 * 30; ++i) {
    float I, D; n.process(I, D);
    if (!(I == I)) { CHECK(false, "NaN"); break; }
    pico = fmaxf(pico, fmaxf(fabsf(I), fabsf(D)));
    for (int j = 0; j < n.nNotas; ++j) {
      ++ticks;
      const float c = 1200.f * log2f(n.notas[j].hz / n.afin.raizHz);
      if (fabsf(n.afin.snapCents(c) - c) > 0.5f) ++fuera;
      const float dd = dopplerDeNota(n, n.notas[j].fuente); dMin = fminf(dMin, dd); dMax = fmaxf(dMax, dd);
    }
  }
  CHECK(ticks > 100, "ticks %d", ticks);
  CHECK(fuera == 0, "%d ticks fuera de la afinación", fuera);
  CHECK(pico < 0.99f, "pico %.3f", pico);
  CHECK(dMax > 1.3f && dMin < 0.8f, "Doppler de los ticks %.2f–%.2f", dMin, dMax);
  printf("30 s a 3:2 con Slendro: %d ticks en la escala, Doppler %.2f–%.2f, pico %.2f\n", ticks, dMin, dMax, pico);
  printf(fallas ? "\n%d FALLAS\n" : "cardputer minkowski: todo bien\n", fallas);
  return fallas ? 1 : 0;
}
