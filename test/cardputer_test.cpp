// cardputer_test.cpp — prueba en el computador del adaptador de GANGLIO para Cardputer (sin el aparato)
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//
//   g++ -std=c++11 -O2 -fno-exceptions -fno-rtti -Inucleos -Icardputer/ganglio/src test/cardputer_test.cpp -o /tmp/ct && /tmp/ct
#include <stdio.h>
#include <stdlib.h>
#include "Interfaz.hpp"

using namespace gcard;
static int fallas = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fallas; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main() {
  // ---- canales: 8 desde el 1 saltan el 10
  int ch[8]; for (int i = 0; i < 8; ++i) ch[i] = canalDeNeurona(1, i);
  CHECK(ch[0] == 0 && ch[7] == 7, "canales desde 1");
  for (int i = 0; i < 8; ++i) ch[i] = canalDeNeurona(5, i);
  CHECK(ch[0] == 4 && ch[4] == 8 && ch[5] == 10 && ch[7] == 12, "desde 5 salta el 10: %d %d %d", ch[4], ch[5], ch[7]);
  for (int i = 0; i < 8; ++i) CHECK(canalDeNeurona(14, i) != 9, "nunca el 10");

  // ---- bend
  CHECK(valorBend(0, 2) == 8192, "centro");
  CHECK(valorBend(50, 2) == 8192 + 2048, "+50c con ±2 = %d", valorBend(50, 2));
  CHECK(valorBend(-200, 2) == 0 && valorBend(200, 2) == 16383, "extremos");

  // ---- un evento del canto en 8 canales: bend, note on; luego note off
  SalidaCanto s; s.modo = MS_OCHO; s.base = 1; s.rango = 2;
  Bytes b;
  ganglio::Evento e; e.neurona = 3; e.on = 1; e.hz = 440.f * exp2f(0.25f / 12.f); e.vel = 1.f;   // La4 + 25 cents
  s.evento(e, b);
  CHECK(b.n == 6, "6 bytes: %d", b.n);
  CHECK(b.b[0] == 0xE3 && b.b[3] == 0x93 && b.b[4] == 69 && b.b[5] == 127, "bend+on canal 4: %02X %02X %d %d", b.b[0], b.b[3], b.b[4], b.b[5]);
  const int v = b.b[1] | (b.b[2] << 7);
  CHECK(abs(v - (8192 + 1024)) <= 1, "bend +25c = %d", v);
  b.limpiar(); e.on = 0; s.evento(e, b);
  CHECK(b.n == 3 && b.b[0] == 0x83 && b.b[1] == 69, "note off");
  b.limpiar(); s.evento(e, b);
  CHECK(b.n == 0, "un off sin on no manda nada");

  // ---- semitonos: sin bend
  s.modo = MS_SEMI; b.limpiar(); e.on = 1; s.evento(e, b);
  CHECK(b.n == 3 && (b.b[0] & 0xF0) == 0x90, "semitonos sin bend");
  // re-disparo de la misma neurona: apaga la anterior primero
  b.limpiar(); s.evento(e, b);
  CHECK(b.n == 6 && (b.b[0] & 0xF0) == 0x80, "no se superpone");
  // pánico
  b.limpiar(); s.panico(b);
  CHECK(b.n == 6 && b.b[3] == 0xB0 && b.b[4] == 123, "pánico: off + CC123 (%d)", b.n);
  // apagada
  s.modo = MS_NO; b.limpiar(); e.on = 1; s.evento(e, b); CHECK(b.n == 0, "apagada");
  // preparar: RPN, programa y bend al centro en cada canal
  s.modo = MS_UNICO; b.limpiar(); s.preparar(b); CHECK(b.n == 23 && b.b[2] == 0 && b.b[8] == 2, "RPN un canal (%d)", b.n);
  s.modo = MS_OCHO; b.limpiar(); s.preparar(b); CHECK(b.n == 8 * 23, "RPN en 8 canales: %d bytes", b.n);
  CHECK(b.b[7 * 23] == (0xB0 | 7), "último canal");

  // ---- lector MIDI
  LectorMidi L; Mensaje m; int n = 0;
  const uint8_t flujo[] = {0x90, 60, 100, 62, 0 /* running status, vel 0 = off */, 0xF8, 0xB1, 74, 64, 0xC2, 5, 0xF0, 1, 2, 3, 0xF7, 64, 0x80, 60, 0};
  Mensaje r[8];
  for (uint8_t x : flujo) if (L.byte(x, m)) r[n++] = m;
  CHECK(n == 6, "mensajes: %d", n);
  CHECK(r[0].tipo == 0x90 && r[0].d1 == 60 && r[0].d2 == 100, "on");
  CHECK(r[1].tipo == 0x80 && r[1].d1 == 62, "running status y vel 0");
  CHECK(r[2].tipo == 0xF8, "reloj");
  CHECK(r[3].tipo == 0xB0 && r[3].canal == 1 && r[3].d1 == 74, "CC");
  CHECK(r[4].tipo == 0xC0 && r[4].d1 == 5, "programa");
  CHECK(r[5].tipo == 0x80 && r[5].d1 == 60, "tras SysEx, nuevo estado");

  // ---- parámetros
  Ajustes a; a.deFabrica();
  CHECK(a.entero(P_TEMP) == 0 && a.entero(P_TIMBRE) == ganglio::CAMPANA, "fábrica");
  a.mover(P_TEMP, -1); CHECK(a.entero(P_TEMP) == 7, "la lista da la vuelta");
  for (int k = 0; k < 100; ++k) a.mover(P_UMBRAL, 1);
  CHECK(fabsf(a.v[P_UMBRAL] - 0.9f) < 1e-5f, "tope %f", a.v[P_UMBRAL]);
  a.mover(P_METAB, 1, 5); CHECK(fabsf(a.v[P_METAB] - 1.25f) < 1e-5f, "paso x5");
  CHECK(fabsf(ccAValor(P_UMBRAL, 127) - 0.9f) < 1e-5f && fabsf(ccAValor(P_UMBRAL, 0) - 0.5f) < 1e-5f, "CC a rango");
  a.v[P_LUZ] = 99; a.sanear(); CHECK(a.v[P_LUZ] == DEFS[P_LUZ].def, "sanear");
  // grupos completos y textos sin desbordar
  int total = 0; Param lista[N_PARAMS];
  for (int g = 0; g < N_GRUPOS; ++g) total += paramsDe((Grupo)g, lista);
  CHECK(total == N_PARAMS, "grupos");
  a.deFabrica();
  for (int p = 0; p < N_PARAMS; ++p) for (int d = -1; d <= 40; ++d) {
    char val[40], desc[64]; textoValor(a, (Param)p, val, sizeof val, desc, sizeof desc);
    a.mover((Param)p, 1);
  }
  // el núcleo recibe los valores
  ganglio::Nucleo nu; a.deFabrica(); a.v[P_TONICA] = 12; aplicar(a, nu);
  CHECK(fabsf(nu.tonicaHz - 110.f) < 0.01f && nu.canta && nu.timbre == ganglio::CAMPANA, "aplicar");

  // ---- tildes
  char c; Diacritico d; const char* t = "É";
  t = siguienteLetra(t, c, d); CHECK(c == 'E' && d == D_AGUDO && *t == 0, "É");
  t = siguienteLetra("ñ", c, d); CHECK(c == 'n' && d == D_TILDE, "ñ");

  printf(fallas ? "\n%d FALLAS\n" : "cardputer: todo bien\n", fallas);
  return fallas ? 1 : 0;
}
