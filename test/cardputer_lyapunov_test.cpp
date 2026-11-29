// cardputer_lyapunov_test.cpp — prueba en el computador del adaptador de LYAPUNOV para Cardputer
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//
//   g++ -std=c++11 -O2 -fno-exceptions -fno-rtti -Inucleos -Icardputer/comun -Icardputer/lyapunov/src
//       test/cardputer_lyapunov_test.cpp -o /tmp/clt && /tmp/clt
#include <stdio.h>
#include <stdlib.h>
#include "Interfaz.hpp"

using namespace lcard;
static int fallas = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fallas; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main() {
  // ---- parámetros de fábrica = los del módulo de VCV
  Ajustes a; a.deFabrica();
  lyap::Nucleo n; aplicar(a, n);
  CHECK(n.regimen == lyap::GRANDES && n.sonido == lyap::AUDIFICACION, "régimen y sonido");
  CHECK(fabsf(n.f0 - 30.27f) < 0.1f, "f0 %.2f", n.f0);
  CHECK(fabsf(n.baseHz - 110.f) < 0.01f && fabsf(n.d0Grados - 0.1f) < 1e-4f, "base y δ0");
  CHECK(fabsf(f0Hz(DEFS[P_F0].min) - 0.0526f) < 0.001f && fabsf(f0Hz(DEFS[P_F0].max) - 215.3f) < 0.5f, "rango f0");
  int total = 0; Param lista[N_PARAMS];
  for (int g = 0; g < N_GRUPOS; ++g) total += paramsDe((Grupo)g, lista);
  CHECK(total == N_PARAMS, "grupos");
  for (int p = 0; p < N_PARAMS; ++p) for (int d = 0; d < 60; ++d) {
    char val[48], desc[64]; textoValor(a, (Param)p, val, sizeof val, desc, sizeof desc); a.mover((Param)p, 1);
  }
  a.deFabrica(); a.mover(P_AFIN, -2); CHECK(a.entero(P_AFIN) == N_AFINACIONES - 1, "la afinación da la vuelta");
  a.v[P_NIVEL] = 9; a.sanear(); CHECK(a.v[P_NIVEL] == DEFS[P_NIVEL].def, "sanear");

  // ---- salida GEMELOS: A al canal base, B al siguiente, cada uno con su bend
  a.deFabrica(); SalidaNotas s; configurar(s, a);
  CHECK(s.modo == MS_UNICO && s.porGrupo && s.grupos == 2, "gemelos");
  Bytes b; s.preparar(b); CHECK(b.n == 2 * 23, "preparar 2 canales: %d", b.n);
  b.limpiar(); s.nota(440.f, 1.f, 0.f, b, 0); CHECK(b.n == 6 && b.b[0] == 0xE0 && b.b[3] == 0x90 && b.b[4] == 69 && b.b[5] == 127, "A en canal 1");
  b.limpiar(); s.nota(446.f, 0.5f, 0.f, b, 1);   // La4 +23 cents
  CHECK(b.b[0] == 0xE1 && b.b[3] == 0x91, "B en canal 2");
  CHECK(b.b[4] == 69 && (b.b[1] | (b.b[2] << 7)) > 8192 + 900, "B lleva su bend (+23c)");
  b.limpiar(); s.nota(330.f, 0.5f, 0.1f, b, 0); CHECK(b.n == 9 && b.b[0] == 0x80, "el nuevo vuelco de A apaga el anterior de A");
  b.limpiar(); s.tick(5.f, b); CHECK(s.sonando() == 0 && b.n == 6, "se apagan solas");
  // 8 canales
  a.v[P_MSAL] = SL_OCHO; configurar(s, a); CHECK(s.modo == MS_OCHO && !s.porGrupo, "ocho");
  b.limpiar(); s.preparar(b); CHECK(b.n == 8 * 23, "preparar 8");
  a.v[P_MSAL] = SL_NO; configurar(s, a); b.limpiar(); s.nota(440.f, 1.f, 0.f, b); CHECK(b.n == 0, "apagada");

  // ---- entrada
  CHECK(notaABase(45) == 0.f && notaABase(57) == 12.f, "La2 → base 110, La3 → 220");
  CHECK(notaABase(127) <= DEFS[P_BASE].max && notaABase(0) >= DEFS[P_BASE].min, "rango de la base");

  // ---- el núcleo con la afinación: los vuelcos caen en la escala y el audio no satura
  a.deFabrica(); a.v[P_F0] = 1.f; aplicar(a, n); cargarAfinacion(n, a.entero(P_AFIN)); n.init(32000.f);
  int vuelcos = 0, fuera = 0; float pico = 0;
  for (int k = 0; k < 32000 * 30; ++k) {
    float A, B, M; n.process(A, B, M);
    if (!(M == M)) { CHECK(false, "NaN"); break; }
    pico = fmaxf(pico, fabsf(M));
    const lyap::Nucleo::Nota* nt[2] = {&n.notaA, &n.notaB};
    for (int g = 0; g < 2; ++g) if (nt[g]->on) {
      ++vuelcos;
      const float c = 1200.f * log2f(nt[g]->hz / n.afin.raizHz);
      if (fabsf(n.afin.snapCents(c) - c) > 0.5f) ++fuera;
    }
  }
  CHECK(vuelcos > 10, "vuelcos %d", vuelcos);
  CHECK(fuera == 0, "%d notas fuera de la afinación", fuera);
  CHECK(pico < 0.99f, "pico %.3f", pico);
  printf("30 s con f0 = 2 Hz: %d vuelcos, todos en %s, pico %.2f, lambda %.3f\n", vuelcos, AFINACIONES[a.entero(P_AFIN)].nombre, pico, n.lambda);
  printf(fallas ? "\n%d FALLAS\n" : "cardputer lyapunov: todo bien\n", fallas);
  return fallas ? 1 : 0;
}
