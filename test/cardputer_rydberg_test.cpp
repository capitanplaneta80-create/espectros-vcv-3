// cardputer_rydberg_test.cpp — prueba en el computador del adaptador de RYDBERG para Cardputer
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//
//   g++ -std=c++11 -O2 -fno-exceptions -fno-rtti -Inucleos -Icardputer/comun -Icardputer/rydberg/src
//       test/cardputer_rydberg_test.cpp -o /tmp/crt && /tmp/crt
#include <stdio.h>
#include <stdlib.h>
#include "Interfaz.hpp"

using namespace rcard;
static int fallas = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fallas; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main() {
  // ---- parámetros de fábrica = los del núcleo
  Ajustes a; a.deFabrica();
  rydberg::Nucleo n; aplicar(a, n);
  CHECK(n.modo == rydberg::CASCADA && n.nmax == 6 && n.atomos == 2, "fábrica");
  CHECK(fabsf(n.refHz - 440.f) < 0.01f, "H-alfa 440");
  CHECK(fabsf(n.temperatura - 1.19f) < 0.01f, "temperatura %.3f", n.temperatura);
  a.v[P_HALFA] = -36; aplicar(a, n); CHECK(fabsf(n.refHz - 55.f) < 0.01f, "H-alfa 55");
  a.v[P_HALFA] = 24; aplicar(a, n); CHECK(fabsf(n.refHz - 1760.f) < 0.05f, "H-alfa 1760");
  a.deFabrica(); a.mover(P_MODO, -1); CHECK(a.entero(P_MODO) == rydberg::ZEEMAN, "la lista da la vuelta");
  for (int k = 0; k < 50; ++k) a.mover(P_TEMP, 1);
  CHECK(fabsf(temperatura(a.v[P_TEMP]) - exp2f(LOG2_T_MAX)) < 0.01f, "tope de temperatura");
  int total = 0; Param lista[N_PARAMS];
  for (int g = 0; g < N_GRUPOS; ++g) total += paramsDe((Grupo)g, lista);
  CHECK(total == N_PARAMS, "grupos");
  a.deFabrica();
  for (int p = 0; p < N_PARAMS; ++p) for (int d = 0; d < 40; ++d) {
    char val[40], desc[64]; textoValor(a, (Param)p, val, sizeof val, desc, sizeof desc); a.mover((Param)p, 1);
  }
  a.v[P_NIVEL] = 99; a.sanear(); CHECK(a.v[P_NIVEL] == DEFS[P_NIVEL].def, "sanear");

  // ---- un fotón H-alfa (3→2) con H-alfa en 440 Hz: La4 justo, bend al centro
  SalidaFotones s; s.modo = MS_OCHO; s.base = 1; s.rango = 2; s.duracion = 0.5f;
  Bytes b;
  s.foton(3, 2, 440.f, 0.f, b);
  CHECK(b.n == 6 && b.b[0] == 0xE0 && b.b[3] == 0x90 && b.b[4] == 69, "Ha en canal 1: %02X %02X %d", b.b[0], b.b[3], b.b[4]);
  CHECK((b.b[1] | (b.b[2] << 7)) == 8192, "bend centro");
  // la siguiente voz rota al canal 2
  b.limpiar(); s.foton(4, 2, 440.f * 27.f / 20.f, 0.1f, b);   // H-beta = Ha · (3/16)/(5/36)
  CHECK(b.b[0] == 0xE1 && b.b[3] == 0x91, "rota al canal 2");
  // H-beta: 594 Hz → Re5 (587,3 Hz) +20 cents aprox.
  int nota; float cents; hzAMidi(440.f * 27.f / 20.f, nota, cents);
  CHECK(nota == 74 && cents > 15 && cents < 25, "H-beta = Re5 %+.1fc (nota %d)", cents, nota);
  // a las 8 voces la novena vuelve al canal 1 y apaga lo que tenía
  for (int k = 0; k < 6; ++k) { b.limpiar(); s.foton(5, 2, 600.f, 0.2f, b); }
  b.limpiar(); s.foton(3, 2, 440.f, 0.25f, b);
  CHECK(b.n == 9 && b.b[0] == 0x80 && b.b[3] == 0xE0, "novena voz: off + bend + on (%d)", b.n);
  // las notas se apagan solas tras la duración
  b.limpiar(); s.tick(0.3f, b); CHECK(b.n == 0, "aún suenan");
  b.limpiar(); s.tick(0.9f, b); CHECK(b.n == 8 * 3 && s.sonando() == 0, "se apagan solas (%d bytes)", b.n);
  // nunca el canal 10
  for (int k = 0; k < 8; ++k) CHECK(canalSinPercusion(5, k) != 9, "sin canal 10");
  // un canal / semitonos / apagada
  SalidaFotones u; u.modo = MS_UNICO; u.base = 3;
  b.limpiar(); u.foton(3, 2, 452.f, 0.f, b); CHECK(b.b[0] == 0xE2 && b.b[3] == 0x92, "un canal");
  SalidaFotones m; m.modo = MS_SEMI;
  b.limpiar(); m.foton(3, 2, 452.f, 0.f, b); CHECK(b.n == 3 && b.b[0] == 0x90, "semitonos sin bend");
  SalidaFotones z; z.modo = MS_NO; b.limpiar(); z.foton(3, 2, 440.f, 0.f, b); CHECK(b.n == 0, "apagada");
  // preparar y pánico
  b.limpiar(); s.preparar(b); CHECK(b.n == 8 * 23, "preparar 8 canales: %d", b.n);
  b.limpiar(); s.foton(3, 2, 440.f, 5.f, b); b.limpiar(); s.panico(b); CHECK(b.n == 3 + 8 * 3, "pánico: %d", b.n);

  // ---- entrada: una nota pasa a ser H-alfa, dentro del rango
  CHECK(notaAHalfa(69) == 0.f && notaAHalfa(81) == 12.f, "La4 → 0, La5 → 12");
  CHECK(notaAHalfa(120) <= DEFS[P_HALFA].max && notaAHalfa(10) >= DEFS[P_HALFA].min, "rango");
  CHECK(fabsf(ccAValor(P_NMAX, 127) - 12.f) < 1e-4f && fabsf(ccAValor(P_NMAX, 0) - 2.f) < 1e-4f, "CC a nivel máximo");

  // ---- el núcleo entrega fotones por su anillo: el adaptador los lee todos aunque lleguen juntos
  rydberg::Nucleo nn; Ajustes aa; aa.deFabrica(); aa.v[P_ATOMOS] = 4; aa.v[P_TEMP] = 3.f; aplicar(aa, nn); nn.init(32000.f);
  uint32_t visto = 0, leidos = 0, maxPorBloque = 0;
  for (int k = 0; k < 32000 * 20; ++k) {
    float l, r; nn.process(l, r);
    if (!(l == l) || fabsf(l) > 1.f) { CHECK(false, "audio fuera de rango"); break; }
    if ((k & 255) == 255) {
      uint32_t nuevos = nn.emitidos - visto;
      if (nuevos > maxPorBloque) maxPorBloque = nuevos;
      CHECK(nuevos <= (uint32_t)rydberg::NFOTON, "el anillo no se desborda en un bloque");
      leidos += nuevos; visto = nn.emitidos;
    }
  }
  CHECK(leidos == nn.emitidos && leidos > 50, "leídos %u de %u", leidos, nn.emitidos);
  printf("fotones en 20 s con 4 átomos: %u (máx. %u por bloque de 8 ms)\n", leidos, maxPorBloque);

  printf(fallas ? "\n%d FALLAS\n" : "cardputer rydberg: todo bien\n", fallas);
  return fallas ? 1 : 0;
}
