// Dibujo.hpp — MINKOWSKI para Cardputer · las dos pantallas
// Las vistas van sin inline y sin ternarios con constantes float ni conversiones uint32_t→float:
// GCC 8.4 de Xtensa falla con ellos ("insn does not satisfy its constraints").
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
//   TERM512 (320×240, 8 bits con paleta)  CONOS (diagrama de Minkowski en el marco del viajero), ANILLO (el universo
//                                         de 12 segundos-luz) y RELOJES (tiempo de casa y tiempo propio). Azul =
//                                         corrimiento al azul (D > 1, se acerca), rojo = al rojo (D < 1, se aleja),
//                                         ámbar = luz y casa, violeta = tiempo propio y viajero.
//   pantalla nativa (240×135, 16 bits)    control: un parámetro a la vez, con letra grande.
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Interfaz.hpp"
#include "Texto.hpp"

namespace mcard {

using namespace comun;

// ============================================================================ estado que se dibuja
struct NotaVis { float hz, vel, D; int8_t fuente; uint32_t t0; };
static const int N_NOTAS_VIS = 48;

struct Estado {
  const mink::Nucleo* n = nullptr;
  const Ajustes* a = nullptr;
  int grupo = 0, sel = 0;
  uint32_t ahora = 0;
  char aviso[48] = {0}; uint32_t avisoHasta = 0;
  uint32_t midiSalT = 0, midiEntT = 0, casaT = 0, propioT = 0;
  char midiEntTexto[24] = {0};
  NotaVis notas[N_NOTAS_VIS] = {};
  uint32_t nNotas = 0;
  float cpu = 0.f;
  bool ayuda = false, prueba = false, congelado = false;
  int pinesTX = 1, pinesRX = 2;

  void avisar(const char* s, uint32_t ms = 1400) { snprintf(aviso, sizeof aviso, "%s", s); avisoHasta = ahora + ms; }
  void nota(int fuente, float hz, float vel, float D, uint32_t t) {
    NotaVis& v = notas[nNotas % N_NOTAS_VIS];
    v.hz = hz; v.vel = vel; v.D = D; v.fuente = (int8_t)fuente; v.t0 = t; ++nNotas;
  }
};

// ============================================================================ color
static const uint32_t C_AZUL = 0x4FA8FF, C_ROJO_D = 0xFF5A3C, C_LUZ = 0xFFB03F, C_VIOLETA = 0xB07CFF;
enum : uint8_t { I_A = 16, I_R = 32, I_H = 48, I_V = 64, I_GRIS_R = 80 };

static inline void prepararPaleta(Lienzo& g) {
  paletaBase(g);
  auto put = [&](int i, uint32_t c) { g.setPaletteColor(i, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c); };
  for (int l = 0; l < 16; ++l) {
    put(I_A + l, mezclar(C_FONDO, C_AZUL, l / 15.f));
    put(I_R + l, mezclar(C_FONDO, C_ROJO_D, l / 15.f));
    put(I_H + l, mezclar(C_FONDO, C_LUZ, l / 15.f));
    put(I_V + l, mezclar(C_FONDO, C_VIOLETA, l / 15.f));
    put(I_GRIS_R + l, mezclar(C_FONDO, C_CREMA, l / 15.f));
  }
}
// color del Doppler: azul si se acerca, rojo si se aleja; más intenso cuanto mayor el corrimiento
static inline uint8_t iDoppler(float D, float brillo) {
  float c = fabsf(log2f(fmaxf(D, 0.01f)));
  if (c > 1.f) c = 1.f;
  float t = brillo * (0.45f + 0.55f * c);
  if (D >= 1.f) return iRampa(I_A, t);
  return iRampa(I_R, t);
}
static inline uint32_t cDoppler(float D) { if (D >= 1.f) return C_AZUL; return C_ROJO_D; }

// ============================================================================ pantalla nativa: control
__attribute__((noinline)) static void dibujarControl(Lienzo& g, const Estado& e) {
  const Ajustes& a = *e.a; const mink::Nucleo& n = *e.n;
  const uint32_t fondo = g.color888(0x0F, 0x0B, 0x0A);
  auto C = [&](uint32_t hex) { return g.color888((hex >> 16) & 255, (hex >> 8) & 255, hex & 255); };
  g.fillScreen(fondo);

  if (e.ayuda) {
    g.setFont(&fonts::FreeSansBold9pt7b); texto(g, "TECLAS", 6, 2, C(C_OCRE));
    g.setFont(&fonts::Font0);
    static const char* const L[] = {
      ";  .  elegir      ,  /  cambiar",
      "TAB grupo   ENTER acción   H ayuda",
      "-  =  más lento / más rápido",
      "0 detenerse   R dar la vuelta",
      "ESPACIO reiniciar   C congelar",
      "1 2 3  modo   A velocidades armónicas",
      "N M relojes   T afinación   V vista",
      "P pánico MIDI   fn: x5 · al revés"};
    for (int i = 0; i < 8; ++i) texto(g, L[i], 6, 26 + i * 13, C(i % 2 ? C_CREMA : 0xD8CBB8));
    return;
  }

  g.setFont(&fonts::Font0);
  int x = 4;
  for (int k = 0; k < N_GRUPOS; ++k) {
    const int w = anchoTexto(g, NOMBRE_GRUPO[k]) + 4;
    if (k == e.grupo) { g.fillRoundRect(x - 1, 2, w, 12, 3, C(C_OCRE)); texto(g, NOMBRE_GRUPO[k], x + 1, 4, fondo); }
    else texto(g, NOMBRE_GRUPO[k], x + 1, 4, C(C_GRIS));
    x += w + 1;
  }
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(222, 8, 3, sal ? C(C_OCRE) : C(C_GRIS_OSC));
  g.fillCircle(233, 8, 3, ent ? C(C_TEAL) : C(C_GRIS_OSC));

  // la velocidad viva: del centro hacia la derecha (+) o la izquierda (−)
  {
    const int bx = 4, bw = 148, cx = bx + bw / 2;
    g.fillRect(bx, 18, bw, 10, C(0x231A16));
    const int w = (int)(fabsf(n.beta) / 0.97f * (bw / 2) + 0.5f);
    if (n.beta >= 0) g.fillRect(cx, 18, w, 10, C(C_AZUL));
    else g.fillRect(cx - w, 18, w, 10, C(C_ROJO_D));
    g.drawFastVLine(cx, 16, 14, C(C_CREMA));
    char s[24]; snprintf(s, sizeof s, "gamma %.3f", n.gamma);
    textoDer(g, s, 236, 19, C(C_CREMA));
  }

  Param lista[N_PARAMS]; const int cuantos = paramsDe((Grupo)e.grupo, lista);
  int sel = e.sel;
  if (sel < 0) sel = 0;
  if (sel >= cuantos) sel = cuantos - 1;
  const Param p = lista[sel];
  const Def& d = DEFS[p];
  char val[48], desc[64]; textoValor(a, p, val, sizeof val, desc, sizeof desc);

  static const lgfx::IFont* const NOMBRES[] = {&fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
  ajustarFuente(g, d.nombre, 196, NOMBRES, 2);
  texto(g, d.nombre, 8, g.fontHeight() > 24 ? 31 : 34, C(C_OCRE));
  char pos[8]; snprintf(pos, sizeof pos, "%d/%d", sel + 1, cuantos);
  g.setFont(&fonts::Font0); textoDer(g, pos, 234, 38, C(C_GRIS));

  static const lgfx::IFont* const GRANDES[] = {&fonts::FreeSansBold24pt7b, &fonts::FreeSansBold18pt7b, &fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
  ajustarFuente(g, val, 208, GRANDES, 4);
  while (anchoTexto(g, val) > 214 && strlen(val) > 4) { const size_t l = strlen(val); val[l - 3] = '.'; val[l - 2] = '.'; val[l - 1] = 0; }
  const Metrica& mv = metrica(g);
  const int yv = 76 - (mv.capTop + mv.capBot) / 2;
  if (d.tipo != T_ACCION) {
    g.fillTriangle(3, 76, 9, 70, 9, 82, C(C_GRIS));
    g.fillTriangle(237, 76, 231, 70, 231, 82, C(C_GRIS));
  }
  uint32_t cv = C_CREMA;
  if (d.tipo == T_ACCION) cv = C_TEAL;
  if (p == P_BETA && fabsf(a.v[p]) > 0.005f) { if (a.v[p] > 0) cv = C_AZUL; else cv = C_ROJO_D; }
  textoCentro(g, val, 120, yv, C(cv));
  if (d.tipo == T_NUM) {
    const float t = (a.v[p] - d.min) / (d.max - d.min);
    g.fillRect(14, 99, 212, 3, C(C_GRIS_OSC));
    g.fillRect(14, 99, (int)(212 * t + 0.5f), 3, C(C_OCRE));
  }

  if (e.ahora < e.avisoHasta && e.aviso[0]) {
    g.fillRoundRect(4, 108, 232, 24, 4, C(C_TEAL));
    static const lgfx::IFont* const AVISO[] = {&fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
    ajustarFuente(g, e.aviso, 222, AVISO, 2);
    textoCentro(g, e.aviso, 120, g.fontHeight() > 24 ? 108 : 111, fondo);
  } else {
    char corta[64]; snprintf(corta, sizeof corta, "%s", desc);
    g.setFont(&fonts::FreeSans9pt7b);
    int yd = 105;
    if (anchoTexto(g, corta) > 232) { g.setFont(&fonts::Font2); yd = 106; }
    while (anchoTexto(g, corta) > 232 && strlen(corta) > 4) { const size_t l = strlen(corta); corta[l - 3] = '.'; corta[l - 2] = '.'; corta[l - 1] = 0; }
    textoCentro(g, corta, 120, yd, C(0xCDBFAE));
    g.setFont(&fonts::Font0);
    if (sel > 0) { g.fillTriangle(6, 128, 10, 123, 14, 128, C(C_GRIS)); texto(g, DEFS[lista[sel - 1]].nombre, 18, 123, C(C_GRIS)); }
    if (sel < cuantos - 1) { g.fillTriangle(226, 123, 230, 128, 234, 123, C(C_GRIS)); textoDer(g, DEFS[lista[sel + 1]].nombre, 222, 123, C(C_GRIS)); }
  }
  if (d.reinicia) { g.setFont(&fonts::Font0); texto(g, "reinicia", 186, 48, C(C_MAGENTA)); }
}

// ============================================================================ TERM512
static const int VX = 320, VY = 240, Y0 = 31, XCOL = 232;

static inline void encabezado(Lienzo& g, const Estado& e, const char* vista) {
  const Ajustes& a = *e.a;
  g.fillRect(0, 0, VX, Y0 - 1, I_PANEL);
  g.setFont(&fonts::FreeSansBold9pt7b);
  int x = texto(g, "MINKOWSKI", 5, 3, I_OCRE) + 9;
  texto(g, NOMBRE_MODO[a.entero(P_MODO)], 5 + x, 3, I_CREMA);
  g.setFont(&fonts::Font0);
  textoDer(g, vista, 315, 7, I_TEAL);
  texto(g, "Ph.D. Mauricio Vásquez Arias · Universidad EAFIT", 5, 20, I_GRIS);
  g.drawFastHLine(0, Y0 - 1, VX, I_OCRE_OSC);
}

static inline void medidor(Lienzo& g, int x, int y, int w, const char* nombre, float v, uint8_t color) {
  g.setFont(&fonts::Font0);
  texto(g, nombre, x, y, I_GRIS);
  g.fillRect(x, y + 9, w, 4, I_GRIS_OSC);
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  g.fillRect(x, y + 9, (int)(w * v + 0.5f), 4, color);
}

static inline int edadMs(const Estado& e, uint32_t t0) { return (int)(int32_t)(e.ahora - t0); }

__attribute__((noinline)) static void columnaDerecha(Lienzo& g, const Estado& e) {
  const mink::Nucleo& n = *e.n; const Ajustes& a = *e.a;
  const int x0 = XCOL;
  g.fillRect(x0, Y0, VX - x0, VY - Y0, I_FONDO);
  g.drawFastVLine(x0, Y0, VY - Y0, I_GRIS_OSC);
  const int x = x0 + 6, w = VX - x - 6;
  g.setFont(&fonts::Font0);
  texto(g, "TICKS", x, Y0 + 5, I_OCRE);
  for (int k = 1; k <= 6 && k <= (int)e.nNotas; ++k) {
    const NotaVis& v = e.notas[(e.nNotas - k) % N_NOTAS_VIS];
    char s[24], nm[16]; nombreAltura(v.hz, nm, sizeof nm);
    if (v.fuente >= 0) snprintf(s, sizeof s, "%d %s", v.fuente + 1, nm);
    else snprintf(s, sizeof s, "* %s", nm);
    const int y = Y0 + 17 + (k - 1) * 11;
    float brillo = 0.55f;
    if (edadMs(e, v.t0) < 1500) brillo = 1.f;
    uint8_t c = iDoppler(v.D, brillo);
    if (v.fuente < 0) c = I_H + 15;
    texto(g, s, x, y, c);
  }
  int y = 120;
  uint8_t cb = I_A + 15;
  if (n.beta < 0) cb = I_R + 15;
  medidor(g, x, y, w, "VELOCIDAD", fabsf(n.beta) / 0.97f, cb); y += 17;
  float otra = n.enOtraParte / 40.f;
  medidor(g, x, y, w, "EN OTRA PARTE", otra, I_MAGENTA); y += 17;
  char s[40];
  snprintf(s, sizeof s, "gamma %.3f", n.gamma); texto(g, s, x, y + 2, I_CREMA); y += 11;
  if (a.entero(P_MODO) == mink::GEMELOS) { snprintf(s, sizeof s, "viaje %.2f c", n.betaViaje); texto(g, s, x, y + 2, I_V + 15); }
  else { const float D = dopplerDe(fabsf(n.beta)); snprintf(s, sizeof s, "D %.2f / %.2f", D, 1.f / D); texto(g, s, x, y + 2, I_GRIS); }
  y += 11;
  {
    char af[16]; snprintf(af, sizeof af, "%s", AFINACIONES[a.entero(P_AFIN)].nombre);
    texto(g, af, x, y + 2, I_GRIS); y += 11;
  }
  snprintf(s, sizeof s, "cpu %d%%", (int)(e.cpu * 100 + 0.5f)); texto(g, s, x, y + 2, e.cpu > 0.8f ? I_ROJO : I_GRIS); y += 14;
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(x + 3, y + 4, 3, sal ? I_OCRE : I_GRIS_OSC); texto(g, "OUT", x + 9, y + 1, I_GRIS);
  g.fillCircle(x + 39, y + 4, 3, ent ? I_TEAL : I_GRIS_OSC); texto(g, "IN", x + 45, y + 1, I_GRIS);
  if (e.midiEntTexto[0] && e.ahora - e.midiEntT < 3000) texto(g, e.midiEntTexto, x, y + 11, I_TEAL);
}

// ---------------------------------------------------------------------------- CONOS
// Diagrama de Minkowski en el marco del viajero: él es el eje vertical y el origen es su aquí-ahora.
// Transformación de Lorentz de cada evento (Δt, Δx) del laboratorio: t' = γ(Δt − βΔx), x' = γ(Δx − βΔt).
static const int CX0 = 4, CX1 = 228, CY0 = Y0 + 4, CY1 = 222;

__attribute__((noinline)) static void conosGemelos(Lienzo& g, const Estado& e) {
  const mink::Nucleo& n = *e.n;
  const float T = n.tViaje, b = n.betaViaje, total = T + mink::Nucleo::REPOSO;
  const float gam = 1.f / sqrtf(1.f - b * b);
  const int xh = CX0 + 36, yb = CY1 - 6, yt = CY0 + 14;
  float s = (float)(yb - yt) / total;
  const float sx = (float)(CX1 - 16 - xh) / (0.5f * b * T);
  if (sx < s) s = sx;
  auto X = [&](float d) { return xh + (int)(d * s); };
  auto Y = [&](float t) { return yb - (int)(t * s); };
  auto dist = [&](float t) { float d = 0; if (t <= 0.5f * T) d = b * t; else if (t <= T) d = b * (T - t); return d; };
  g.setFont(&fonts::Font0);
  // casa y sus ticks
  g.drawFastVLine(xh, Y(total), Y(0) - Y(total), I_H + 12);
  for (int k = 0; k <= (int)(total * mink::Nucleo::FTICK); ++k) { const int y = Y(k / mink::Nucleo::FTICK); g.drawFastHLine(xh - 3, y, 6, I_H + 9); }
  // el viajero y sus ticks de tiempo propio
  g.drawLine(X(0), Y(0), X(0.5f * b * T), Y(0.5f * T), I_V + 13);
  g.drawLine(X(0.5f * b * T), Y(0.5f * T), X(0), Y(T), I_V + 13);
  for (int k = 1; k <= (int)(T / gam * mink::Nucleo::FTICK); ++k) {
    const float t = k / mink::Nucleo::FTICK * gam;
    g.fillCircle(X(dist(t)), Y(t), 2, I_V + 15);
  }
  // el ahora de casa y la luz del viajero que está llegando
  const float tc = (float)n.tc;
  for (int x = xh; x < CX1; x += 3) g.drawPixel(x, Y(tc), I_GRIS_OSC);
  float te = tc;
  if (tc <= 0.5f * T * (1.f + b)) te = tc / (1.f + b);
  else if (tc <= T) te = (tc - b * T) / (1.f - b);
  if (tc < T) {
    g.drawLine(X(dist(te)), Y(te), xh, Y(tc), I_H + 15);
    g.fillCircle(X(dist(tc)), Y(tc), 4, I_V + 15);
  }
  g.fillCircle(xh, Y(tc), 4, I_H + 15);
  char t1[48];
  texto(g, "CASA", xh - 30, Y(0) - 10, I_H + 13);
  texto(g, "VIAJERO", X(0.5f * b * T) + 8, Y(0.5f * T) - 3, I_V + 15);
  snprintf(t1, sizeof t1, "casa %.1f s", tc); texto(g, t1, CX0 + 2, CY0 + 2, I_H + 15);
  snprintf(t1, sizeof t1, "viajero %.1f s", n.tauViajero); texto(g, t1, CX0 + 82, CY0 + 2, I_V + 15);
  if (n.reencuentro) {
    snprintf(t1, sizeof t1, "reencuentro: %.1f / %.1f s = 1/gamma", T / gam, T);
    textoCentro(g, t1, (CX0 + CX1) / 2, CY1 + 4, I_CREMA);
  } else {
    snprintf(t1, sizeof t1, "llega por luz: %.1f s · D %.2f", n.tauRecibido, n.Dgem);
    textoCentro(g, t1, (CX0 + CX1) / 2, CY1 + 4, I_H + 13);
  }
}

__attribute__((noinline)) static void vistaConos(Lienzo& g, const Estado& e) {
  const mink::Nucleo& n = *e.n;
  if (e.a->entero(P_MODO) == mink::GEMELOS) { conosGemelos(g, e); return; }
  const int cx = (CX0 + CX1) / 2, cy = CY0 + 50;
  const float esc = 13.f;
  const float b = n.beta, gm = n.gamma;
  auto PX = [&](float xp) { return cx + (int)lroundf(xp * esc); };
  auto PY = [&](float tp) { return cy - (int)lroundf(tp * esc); };
  g.setClipRect(CX0, CY0, CX1 - CX0, CY1 - CY0);
  // hipérbolas invariantes t'² − x'² = k²: el mismo intervalo para cualquier observador
  const bool hip = e.a->entero(P_MODO) == mink::HIPERBOLAS;
  uint8_t ch = I_GRIS_OSC;
  if (hip) ch = I_V + 7;
  for (int k = 2; k <= 10; k += 2) {
    for (int px = CX0; px < CX1; px += 2) {
      const float xp = (px - cx) / esc, tp = sqrtf((float)(k * k) + xp * xp);
      g.drawPixel(px, PY(-tp), ch);
      if (k <= 4) g.drawPixel(px, PY(tp), ch);
    }
  }
  // ejes del viajero: su línea de universo (vertical) y su «ahora» (horizontal)
  for (int y = CY0; y < CY1; y += 3) g.drawPixel(cx, y, I_GRIS_R + 9);
  g.drawFastHLine(CX0, cy, CX1 - CX0, I_GRIS_OSC);
  // el «ahora» del anillo (Δt = 0) se inclina: t' = −β x'. La simultaneidad es relativa
  for (int px = CX0; px < CX1; px += 4) { const float xp = (px - cx) / esc; g.drawPixel(px, PY(-b * xp), I_TEAL); }
  // el cono de luz: lo que puedo oír ya llegó por él
  for (int d = 0; d < 180; ++d) {
    g.drawPixel(cx - d, cy + d, I_H + 12); g.drawPixel(cx + d, cy + d, I_H + 12);
    if ((d & 3) == 0) { g.drawPixel(cx - d, cy - d, I_H + 7); g.drawPixel(cx + d, cy - d, I_H + 7); }
  }
  // líneas de universo de los relojes y sus ticks
  const int nf = n.fuentes;
  for (int k = 0; k < nf; ++k) {
    const mink::Fuente& s = n.f[k];
    const float r = s.r;
    const float ta = -16.f, tb = 6.f;
    g.drawLine(PX(gm * (r - b * ta)), PY(gm * (ta - b * r)), PX(gm * (r - b * tb)), PY(gm * (tb - b * r)), iDoppler(s.D, 0.35f));
    const double n0 = floor((n.tObs + ta) / s.periodo + s.fase0), n1 = floor((n.tObs + tb) / s.periodo + s.fase0) + 1;
    for (double m = n0; m <= n1; m += 1.0) {
      const float dt = (float)(s.instanteTick(m) - n.tObs);
      const int x = PX(gm * (r - b * dt)), y = PY(gm * (dt - b * r));
      const float ar = fabsf(r);
      if (dt <= -ar) {                       // ya me llegó
        const float edad = -dt - ar;
        float br = 1.f - edad / 6.f;
        if (br < 0.25f) br = 0.25f;
        g.fillCircle(x, y, 2, iDoppler(s.D, br));
      } else if (dt < ar) {                  // en otra parte: ocurrió en mi presente o no, depende del marco
        g.fillRect(x - 1, y - 1, 3, 3, I_MAGENTA);
      } else {
        g.drawPixel(x, y, I_GRIS);           // futuro
      }
    }
    char num[4]; snprintf(num, sizeof num, "%d", k + 1);
    int lx = PX(gm * (r - b * (-9.5f)));
    texto(g, num, lx + 3, CY1 - 12, iDoppler(s.D, 0.9f));
  }
  g.fillCircle(cx, cy, 3, I_CREMA);
  g.clearClipRect();
  g.setFont(&fonts::Font0);
  texto(g, "futuro", cx + 4, CY0 + 2, I_GRIS);
  texto(g, "pasado", cx + 4, CY1 - 22, I_GRIS);
  texto(g, "otra parte", CX0 + 2, cy - 10, I_MAGENTA);
  textoDer(g, "ahora del anillo", CX1 - 2, PY(-b * (CX1 - 2 - cx) / esc) - 10, I_TEAL);
  char s[56];
  snprintf(s, sizeof s, "beta %+.3f · gamma %.3f", b, gm);
  textoCentro(g, s, (CX0 + CX1) / 2, CY1 + 4, I_CREMA);
  if (e.congelado) textoCentro(g, "CONGELADO", cx, cy - 22, I_TEAL);
}

// ---------------------------------------------------------------------------- ANILLO
__attribute__((noinline)) static void vistaAnillo(Lienzo& g, const Estado& e) {
  const mink::Nucleo& n = *e.n;
  const int cx = 116, cy = 132, R = 74;
  const bool gem = e.a->entero(P_MODO) == mink::GEMELOS;
  auto ang = [&](float x) { return mink::TWO_PI_F * x / mink::ANILLO - 1.5707963f; };
  for (int i = 0; i < 360; i += 2) { const float t = i * 0.0174533f; g.drawPixel(cx + (int)(R * cosf(t)), cy + (int)(R * sinf(t)), I_GRIS); }
  for (int i = 0; i < 12; ++i) { const float t = ang((float)i); g.drawLine(cx + (int)((R - 3) * cosf(t)), cy + (int)((R - 3) * sinf(t)), cx + (int)((R + 3) * cosf(t)), cy + (int)((R + 3) * sinf(t)), I_GRIS); }
  g.setFont(&fonts::Font0);
  float xo = n.xObs;
  if (gem) {   // el viajero sale de casa (reloj 1) y vuelve
    const float T = n.tViaje, t = (float)n.tc, b = n.betaViaje;
    float d = 0; if (t <= 0.5f * T) d = b * t; else if (t <= T) d = b * (T - t);
    xo = d;
  }
  const float ao = ang(xo);
  const int ox = cx + (int)(R * cosf(ao)), oy = cy + (int)(R * sinf(ao));
  const int nf = gem ? 1 : n.fuentes;
  for (int k = 0; k < nf; ++k) {
    const mink::Fuente& s = n.f[k];
    float xs = s.x; if (gem) xs = 0.f;
    const float a = ang(xs);
    const int sx = cx + (int)(R * cosf(a)), sy = cy + (int)(R * sinf(a));
    if (!gem) g.drawLine(ox, oy, sx, sy, iDoppler(s.D, 0.3f));
    if (s.flash > 0.05f) g.drawCircle(sx, sy, 6 + (int)(14 * (1.f - s.flash)), iDoppler(s.D, s.flash));
    uint8_t c = iDoppler(s.D, 1.f);
    if (gem) c = I_H + 15;
    g.fillCircle(sx, sy, 5, c);
    char num[4]; snprintf(num, sizeof num, "%d", k + 1);
    textoCentro(g, num, cx + (int)((R + 14) * cosf(a)), cy + (int)((R + 14) * sinf(a)) - 3, c);
  }
  // el observador: triángulo en la dirección de su marcha
  {
    float dir = 1.f; if (n.beta < 0) dir = -1.f;
    const float tg = ao + dir * 1.5707963f;
    const int px = ox + (int)(9 * cosf(tg)), py = oy + (int)(9 * sinf(tg));
    const int lx = ox + (int)(5 * cosf(ao)), ly = oy + (int)(5 * sinf(ao));
    const int rx = ox - (int)(5 * cosf(ao)), ry = oy - (int)(5 * sinf(ao));
    uint8_t c = I_BLANCO; if (gem) c = I_V + 15;
    g.fillTriangle(px, py, lx, ly, rx, ry, c);
  }
  char s[40];
  g.setFont(&fonts::FreeSansBold9pt7b);
  if (gem) {
    snprintf(s, sizeof s, "%.2f c", n.betaViaje); textoCentro(g, s, cx, cy - 22, I_V + 15);
    g.setFont(&fonts::Font0);
    snprintf(s, sizeof s, "casa %.1f s", n.tc); textoCentro(g, s, cx, cy + 2, I_H + 15);
    snprintf(s, sizeof s, "viajero %.1f s", n.tauViajero); textoCentro(g, s, cx, cy + 14, I_V + 15);
  } else {
    snprintf(s, sizeof s, "%+.2f c", n.beta);
    uint8_t c = I_A + 15; if (n.beta < 0) c = I_R + 15;
    textoCentro(g, s, cx, cy - 22, c);
    g.setFont(&fonts::Font0);
    const float D = dopplerDe(fabsf(n.beta));
    snprintf(s, sizeof s, "adelante x%.2f", D); textoCentro(g, s, cx, cy + 2, I_A + 15);
    snprintf(s, sizeof s, "atrás x%.2f", 1.f / D); textoCentro(g, s, cx, cy + 14, I_R + 15);
  }
  texto(g, "12 segundos-luz", CX0 + 2, CY0 + 2, I_GRIS);
  if (e.congelado) textoCentro(g, "CONGELADO", cx, cy - 40, I_TEAL);
}

// ---------------------------------------------------------------------------- RELOJES
static inline void esfera(Lienzo& g, int cx, int cy, int R, float t, uint8_t c, bool destello, const char* nombre, const char* valor) {
  g.drawCircle(cx, cy, R, c);
  if (destello) { g.drawCircle(cx, cy, R + 1, c); g.drawCircle(cx, cy, R + 2, c); }
  for (int i = 0; i < 16; ++i) {
    const float a = i * 0.3926991f;
    int l = 3; if ((i & 3) == 0) l = 6;
    g.drawLine(cx + (int)((R - l) * sinf(a)), cy - (int)((R - l) * cosf(a)), cx + (int)(R * sinf(a)), cy - (int)(R * cosf(a)), c);
  }
  const float a = mink::TWO_PI_F * t / 8.f;   // una vuelta cada 8 s: 16 ticks de medio segundo
  g.drawLine(cx, cy, cx + (int)((R - 8) * sinf(a)), cy - (int)((R - 8) * cosf(a)), I_CREMA);
  g.drawLine(cx + 1, cy, cx + 1 + (int)((R - 8) * sinf(a)), cy - (int)((R - 8) * cosf(a)), I_CREMA);
  g.fillCircle(cx, cy, 3, c);
  g.setFont(&fonts::FreeSansBold9pt7b); textoCentro(g, nombre, cx, cy - R - 22, c);
  g.setFont(&fonts::Font0); textoCentro(g, valor, cx, cy + R + 6, I_CREMA);
}

__attribute__((noinline)) static void vistaRelojes(Lienzo& g, const Estado& e) {
  const mink::Nucleo& n = *e.n;
  const bool gem = e.a->entero(P_MODO) == mink::GEMELOS;
  const int R = 44, y = 112;
  char v1[32], v2[32], s[56];
  float tCasa = (float)n.tObs, tPropio = (float)n.tauObs;
  if (gem) { tCasa = (float)n.tc; tPropio = n.tauRecibido; }
  snprintf(v1, sizeof v1, "t = %.1f s · %u", tCasa, n.ticksCasa);
  snprintf(v2, sizeof v2, "tau = %.1f s · %u", tPropio, n.ticksPropio);
  esfera(g, 62, y, R, tCasa, I_H + 15, edadMs(e, e.casaT) < 150, "CASA", v1);
  esfera(g, 170, y, R, tPropio, I_V + 15, edadMs(e, e.propioT) < 150, gem ? "VIAJERO" : "PROPIO", v2);
  g.setFont(&fonts::Font0);
  if (gem) {
    snprintf(s, sizeof s, "el viajero, recibido por luz · D %.2f", n.Dgem); textoCentro(g, s, 116, 186, I_V + 13);
    snprintf(s, sizeof s, "su tiempo real: %.1f s", n.tauViajero); textoCentro(g, s, 116, 198, I_GRIS);
  } else {
    snprintf(s, sizeof s, "t - tau = %.1f s", (float)(n.tObs - n.tauObs)); textoCentro(g, s, 116, 186, I_CREMA);
    float razon = 1.f; if (n.tauObs > 0.5) razon = (float)(n.tObs / n.tauObs);
    snprintf(s, sizeof s, "t / tau = %.3f   (gamma %.3f)", razon, n.gamma); textoCentro(g, s, 116, 198, I_GRIS);
  }
  textoCentro(g, "un tick = medio segundo propio", 116, 214, I_GRIS);
}

static inline void barrasDePrueba(Lienzo& g) {
  static const uint8_t B[8] = {I_BLANCO, I_OCRE, I_TEAL, I_VERDE, I_MAGENTA, I_ROJO, I_A + 15, I_FONDO};
  for (int i = 0; i < 8; ++i) g.fillRect(i * 40, 0, 40, 180, B[i]);
  for (int i = 0; i < 16; ++i) g.fillRect(i * 20, 180, 20, 30, I_GRIS_R + i);
  g.fillRect(0, 210, VX, 30, I_PANEL);
  g.drawRect(0, 0, VX, VY, I_BLANCO);
  g.setFont(&fonts::FreeSansBold9pt7b);
  texto(g, "TERM512 · prueba de pantalla", 8, 214, I_CREMA);
}

static inline void dibujarVisual(Lienzo& g, const Estado& e) {
  g.fillScreen(I_FONDO);
  if (e.prueba) { barrasDePrueba(g); return; }
  const int v = e.a->entero(P_VISTA);
  encabezado(g, e, NOMBRE_VISTA[v]);
  switch (v) {
    case V_ANILLO: vistaAnillo(g, e); break;
    case V_RELOJES: vistaRelojes(g, e); break;
    default: vistaConos(g, e);
  }
  columnaDerecha(g, e);
}

}  // namespace mcard
