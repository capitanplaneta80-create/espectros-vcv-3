// Dibujo.hpp — LYAPUNOV para Cardputer · las dos pantallas
// Las vistas van sin inline: GCC 8.4 de Xtensa falla ("insn does not satisfy its constraints") al juntarlas en una sola función.
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
//   TERM512 (320×240, 8 bits con paleta)  PÉNDULOS (los gemelos y sus estelas), DIVERGENCIA (log δ en el tiempo: su
//                                         pendiente es λ) y CANTO (los vuelcos en la afinación). Cian = gemelo A,
//                                         magenta = gemelo B, ámbar = horizonte de predictibilidad.
//   pantalla nativa (240×135, 16 bits)    control: un parámetro a la vez, con letra grande.
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Interfaz.hpp"
#include "Texto.hpp"

namespace lcard {

using namespace comun;

// ============================================================================ estado que se dibuja
struct NotaVis { float hz, vel; uint8_t gemelo; uint32_t t0; };
static const int N_NOTAS_VIS = 48;

struct Estado {
  const lyap::Nucleo* n = nullptr;
  const Ajustes* a = nullptr;
  int grupo = 0, sel = 0;
  uint32_t ahora = 0;
  char aviso[48] = {0}; uint32_t avisoHasta = 0;
  uint32_t midiSalT = 0, midiEntT = 0, horizonteT = 0;
  char midiEntTexto[24] = {0};
  NotaVis notas[N_NOTAS_VIS] = {};
  uint32_t nNotas = 0, vuelcos = 0;
  float cpu = 0.f;
  int voces = 8;
  uint32_t cortes = 0;   // veces que el búfer del parlante se vació
  bool ayuda = false, prueba = false, congelado = false;
  int pinesTX = 1, pinesRX = 2;

  void avisar(const char* s, uint32_t ms = 1400) { snprintf(aviso, sizeof aviso, "%s", s); avisoHasta = ahora + ms; }
  void nota(int gemelo, float hz, float vel, uint32_t t) {
    NotaVis& v = notas[nNotas % N_NOTAS_VIS];
    v.hz = hz; v.vel = vel; v.gemelo = (uint8_t)gemelo; v.t0 = t; ++nNotas; ++vuelcos;
  }
};

// ============================================================================ color
static const uint32_t C_A = 0x3FD0E0, C_B = 0xE0479E, C_H = 0xFFB03F;
enum : uint8_t { I_A = 16, I_B = 32, I_H = 48, I_GRIS_R = 64 };
static inline uint8_t iGemelo(int g, float t) { return iRampa(g ? I_B : I_A, t); }

static inline void prepararPaleta(Lienzo& g) {
  paletaBase(g);
  auto put = [&](int i, uint32_t c) { g.setPaletteColor(i, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c); };
  for (int l = 0; l < 16; ++l) {
    put(I_A + l, mezclar(C_FONDO, C_A, l / 15.f));
    put(I_B + l, mezclar(C_FONDO, C_B, l / 15.f));
    put(I_H + l, mezclar(C_FONDO, C_H, l / 15.f));
    put(I_GRIS_R + l, mezclar(C_FONDO, C_CREMA, l / 15.f));
  }
}

static inline bool separados(const lyap::Nucleo& n) { return n.tauSplit > 0.f; }

// ============================================================================ pantalla nativa: control
__attribute__((noinline)) static void dibujarControl(Lienzo& g, const Estado& e) {
  const Ajustes& a = *e.a; const lyap::Nucleo& n = *e.n;
  const uint32_t fondo = g.color888(0x0F, 0x0B, 0x0A);
  auto C = [&](uint32_t hex) { return g.color888((hex >> 16) & 255, (hex >> 8) & 255, hex & 255); };
  g.fillScreen(fondo);

  if (e.ayuda) {
    g.setFont(&fonts::FreeSansBold9pt7b); texto(g, "TECLAS", 6, 2, C(C_OCRE));
    g.setFont(&fonts::Font0);
    static const char* const L[] = {
      ";  .  elegir      ,  /  cambiar",
      "TAB grupo   ENTER acción   H ayuda",
      "ESPACIO soltar los dos péndulos",
      "B perturbar a B   Y sincronizar",
      "G golpe   C congelar el tiempo",
      "1 2 3  régimen   A audificación / FM",
      "T afinación  V vista  [ ] sonoridad",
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

  // la separación de los gemelos: log δ de 10⁻⁶ a 3; ámbar tras el horizonte
  {
    const float t = (log10f(n.delta + 1e-7f) + 6.f) / 6.5f;
    const bool sep = separados(n);
    g.fillRect(4, 18, 148, 10, C(mezclar(0x0F0B0A, sep ? C_H : C_A, 0.18f)));
    g.fillRect(4, 18, (int)(148 * (t < 0 ? 0 : (t > 1 ? 1 : t)) + 0.5f), 10, C(sep ? C_H : C_A));
    char s[24]; snprintf(s, sizeof s, "lambda %.2f", sep ? n.lambda : n.lambdaVivo);
    textoDer(g, s, 236, 19, C(sep ? C_H : C_CREMA));
  }

  Param lista[N_PARAMS]; const int cuantos = paramsDe((Grupo)e.grupo, lista);
  const int sel = e.sel < 0 ? 0 : (e.sel >= cuantos ? cuantos - 1 : e.sel);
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
  textoCentro(g, val, 120, yv, d.tipo == T_ACCION ? C(C_TEAL) : C(C_CREMA));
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
  int x = texto(g, "LYAPUNOV", 5, 3, I_OCRE) + 9;
  texto(g, NOMBRE_REGIMEN[a.entero(P_REGIMEN)], 5 + x, 3, I_CREMA);
  g.setFont(&fonts::Font0);
  textoDer(g, vista, 315, 7, I_TEAL);
  texto(g, "Ph.D. Mauricio Vásquez Arias · Universidad EAFIT", 5, 20, I_GRIS);
  g.drawFastHLine(0, Y0 - 1, VX, I_OCRE_OSC);
}

static inline void medidor(Lienzo& g, int x, int y, int w, const char* nombre, float v, uint8_t color) {
  g.setFont(&fonts::Font0);
  texto(g, nombre, x, y, I_GRIS);
  g.fillRect(x, y + 9, w, 4, I_GRIS_OSC);
  v = v < 0 ? 0 : (v > 1 ? 1 : v);
  g.fillRect(x, y + 9, (int)(w * v + 0.5f), 4, color);
}

__attribute__((noinline)) static void columnaDerecha(Lienzo& g, const Estado& e) {
  const lyap::Nucleo& n = *e.n; const Ajustes& a = *e.a;
  const int x0 = XCOL;
  g.fillRect(x0, Y0, VX - x0, VY - Y0, I_FONDO);
  g.drawFastVLine(x0, Y0, VY - Y0, I_GRIS_OSC);
  const int x = x0 + 6, w = VX - x - 6;
  g.setFont(&fonts::Font0);
  texto(g, "VUELCOS", x, Y0 + 5, I_OCRE);
  for (int k = 1; k <= 6 && k <= (int)e.nNotas; ++k) {
    const NotaVis& v = e.notas[(e.nNotas - k) % N_NOTAS_VIS];
    char s[24], nm[16]; nombreAltura(v.hz, nm, sizeof nm);
    snprintf(s, sizeof s, "%c %s", v.gemelo ? 'B' : 'A', nm);
    const int y = Y0 + 17 + (k - 1) * 11;
    const bool reciente = e.ahora - v.t0 < 1500;
    texto(g, s, x, y, reciente ? iGemelo(v.gemelo, 1.f) : iGemelo(v.gemelo, 0.5f));
  }
  int y = 120;
  const bool sep = separados(n);
  medidor(g, x, y, w, "SEPARACIÓN", (log10f(n.delta + 1e-7f) + 6.f) / 6.5f, sep ? I_H + 15 : I_A + 15); y += 17;
  medidor(g, x, y, w, "ENERGÍA", (n.energiaG + 3.f) / 7.5f, I_OCRE); y += 17;
  char s[40];
  snprintf(s, sizeof s, "lambda %.3f", sep ? n.lambda : n.lambdaVivo); texto(g, s, x, y + 2, sep ? I_H + 15 : I_CREMA); y += 11;
  { char so[20]; snprintf(so, sizeof so, "%s", NOMBRE_SONORIDAD[a.entero(P_SONOR)]); texto(g, so, x, y + 2, I_TEAL); y += 11; }
  if (sep) { snprintf(s, sizeof s, "horiz. %.0f", n.tauSplit); texto(g, s, x, y + 2, I_H + 12); }
  else texto(g, "predecible", x, y + 2, I_GRIS);
  y += 11;
  {
    char af[16]; snprintf(af, sizeof af, "%s", AFINACIONES[a.entero(P_AFIN)].nombre);
    texto(g, af, x, y + 2, I_GRIS); y += 11;
  }
  if (e.cortes) snprintf(s, sizeof s, "cpu %d%% · %d v · %u!", (int)(e.cpu * 100 + 0.5f), e.voces, (unsigned)e.cortes);
  else snprintf(s, sizeof s, "cpu %d%% · %d v", (int)(e.cpu * 100 + 0.5f), e.voces);
  texto(g, s, x, y + 2, (e.cpu > 0.8f || e.cortes) ? I_ROJO : I_GRIS); y += 14;
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(x + 3, y + 4, 3, sal ? I_OCRE : I_GRIS_OSC); texto(g, "OUT", x + 9, y + 1, I_GRIS);
  g.fillCircle(x + 39, y + 4, 3, ent ? I_TEAL : I_GRIS_OSC); texto(g, "IN", x + 45, y + 1, I_GRIS);
  if (e.midiEntTexto[0] && e.ahora - e.midiEntT < 3000) texto(g, e.midiEntTexto, x, y + 11, I_TEAL);
}

// ---------------------------------------------------------------------------- PÉNDULOS
__attribute__((noinline)) static void vistaPendulos(Lienzo& g, const Estado& e) {
  const lyap::Nucleo& n = *e.n;
  const int cx = 116, cy = 136, L = 47;
  // estelas: la segunda masa de cada gemelo, la más vieja más tenue
  const int cuenta = n.trazaCount;
  for (int k = 0; k < cuenta; ++k) {
    const int idx = (n.trazaHead - cuenta + k + lyap::Nucleo::TRAZA) % lyap::Nucleo::TRAZA;
    const lyap::PuntoTraza& p = n.traza[idx];
    const float t = 0.15f + 0.85f * (float)k / cuenta;
    g.drawPixel(cx + (int)(L * p.xA), cy + (int)(L * p.yA), iGemelo(0, t));
    g.drawPixel(cx + (int)(L * p.xB), cy + (int)(L * p.yB), p.split ? iRampa(I_H, t) : iGemelo(1, t));
  }
  // los brazos y las masas: B primero, A encima
  for (int gm = 1; gm >= 0; --gm) {
    const lyap::Estado& s = gm ? n.B : n.A;
    const int x1 = cx + (int)(L * sinf(s.t1)), y1 = cy + (int)(L * cosf(s.t1));
    const int x2 = x1 + (int)(L * sinf(s.t2)), y2 = y1 + (int)(L * cosf(s.t2));
    const uint8_t c = iGemelo(gm, 1.f);
    g.drawLine(cx, cy, x1, y1, c); g.drawLine(cx + 1, cy, x1 + 1, y1, c);
    g.drawLine(x1, y1, x2, y2, c); g.drawLine(x1 + 1, y1, x2 + 1, y2, c);
    g.fillCircle(x1, y1, 4, c);
    g.fillCircle(x2, y2, 5, c);
  }
  g.fillCircle(cx, cy, 3, I_CREMA);
  g.setFont(&fonts::Font0);
  texto(g, "A", 6, Y0 + 6, I_A + 15); texto(g, "B", 18, Y0 + 6, I_B + 15);
  if (separados(n)) {
    const bool destello = e.ahora - e.horizonteT < 1200;
    textoCentro(g, "HORIZONTE", cx, VY - 14, destello ? I_H + 15 : I_H + 9);
  } else {
    char s[32]; snprintf(s, sizeof s, "delta %.1e", n.delta);
    textoCentro(g, s, cx, VY - 14, I_GRIS);
  }
  if (e.congelado) textoCentro(g, "CONGELADO", cx, Y0 + 6, I_TEAL);
}

// ---------------------------------------------------------------------------- DIVERGENCIA
// log δ desde que se soltó: la recta inicial tiene pendiente λ; el horizonte es cuando δ pasa de 0,5
__attribute__((noinline)) static void vistaDivergencia(Lienzo& g, const Estado& e) {
  const lyap::Nucleo& n = *e.n;
  const int x0 = 34, x1 = 222, y0 = Y0 + 14, y1 = 206;
  const float lo = -6.f, hi = 0.8f;
  auto yDe = [&](float ld) { return y1 - (int)((y1 - y0) * (ld - lo) / (hi - lo)); };
  g.setFont(&fonts::Font0);
  for (int k = -6; k <= 0; ++k) {
    const int y = yDe((float)k);
    for (int x = x0; x < x1; x += 4) g.drawPixel(x, y, I_GRIS_OSC);
    char s[8]; snprintf(s, sizeof s, "1e%d", k); textoDer(g, s, x0 - 4, y - 3, I_GRIS);
  }
  const int yh = yDe(log10f(0.5f));
  for (int x = x0; x < x1; x += 2) g.drawPixel(x, yh, I_H + 10);
  textoDer(g, "horizonte: delta 0,5", x1 - 2, yh + 4, I_H + 12);
  g.drawFastHLine(x0, y1, x1 - x0, I_GRIS);
  g.drawFastVLine(x0, y0, y1 - y0, I_GRIS);
  const int nh = n.histCount;
  if (nh > 1) {
    int px = -1, py = 0;
    for (int i = 0; i < nh; ++i) {
      const int x = x0 + (int)((x1 - x0) * (float)i / (lyap::Nucleo::HIST - 1));
      const int y = yDe(n.hist[i].logd);
      const uint8_t c = n.hist[i].split ? I_H + 15 : I_A + 15;
      if (px >= 0) { g.drawLine(px, py, x, y, c); g.drawLine(px, py + 1, x, y + 1, c); }
      px = x; py = y;
    }
    // la recta de λ desde δ0
    const float lam = separados(n) ? n.lambda : n.lambdaVivo;
    if (lam > 0.001f) {
      const float ld0 = n.hist[0].logd, pend = lam * n.histPaso / 2.302585f;   // por punto, en log10
      const int xEnd = x0 + (int)((x1 - x0) * fminf(1.f, (hi - ld0) / pend / (lyap::Nucleo::HIST - 1)));
      for (int x = x0; x < xEnd; x += 3) {
        const float i = (float)(x - x0) / (x1 - x0) * (lyap::Nucleo::HIST - 1);
        g.drawPixel(x, yDe(ld0 + pend * i), I_CREMA);
      }
    }
  }
  char s[48];
  snprintf(s, sizeof s, "lambda = %.3f por radián", separados(n) ? n.lambda : n.lambdaVivo);
  texto(g, s, x0, 214, separados(n) ? I_H + 15 : I_CREMA);
  snprintf(s, sizeof s, "tau 0 a %.0f · log delta", (double)n.tau);
  texto(g, s, x0, 226, I_GRIS);
}

// ---------------------------------------------------------------------------- CANTO
__attribute__((noinline)) static void vistaCanto(Lienzo& g, const Estado& e) {
  const lyap::Nucleo& n = *e.n;
  const int x0 = 34, x1 = 226, y0 = Y0 + 6, y1 = 224;
  const int ventana = 12000; const float ventanaF = 12000.f;
  const float fmin = n.baseHz * 0.5f, fmax = n.baseHz * 8.f;
  const float lo = 12.f * log2f(fmin / 440.f) + 69.f, hi = 12.f * log2f(fmax / 440.f) + 69.f;
  auto yDe = [&](float hz) { const float m = 12.f * log2f(hz / 440.f) + 69.f; return y1 - (int)((y1 - y0) * (m - lo) / (hi - lo)); };
  g.setFont(&fonts::Font0);
  // la afinación: sus grados en todo el rango (la raíz de cada periodo, más marcada)
  const espectros::Afin& af = n.afin;
  if (af.n > 0 && af.periodo > 1.f) {
    for (int k = -2; k <= 6; ++k) for (int i = -1; i < af.n; ++i) {
      float c = k * af.periodo;
      if (i >= 0) c += af.cents[i];
      const float hz = af.raizHz * exp2f(c / 1200.f);
      if (hz < fmin || hz > fmax) continue;
      const int y = yDe(hz);
      for (int x = x0; x < x1; x += (i < 0 ? 2 : 5)) g.drawPixel(x, y, i < 0 ? I_GRIS : I_GRIS_OSC);
    }
  }
  for (int oct = 0; oct < 5; ++oct) {
    const float hz = fmin * exp2f((float)oct);
    char s[16]; nombreAltura(hz, s, sizeof s);
    texto(g, s, 2, yDe(hz) - 3, I_GRIS);
  }
  const float dur = e.a->v[P_MDUR];
  for (int k = 1; k <= N_NOTAS_VIS && k <= (int)e.nNotas; ++k) {
    const NotaVis& v = e.notas[(e.nNotas - k) % N_NOTAS_VIS];
    const int edad = (int)(int32_t)(e.ahora - v.t0);
    if (edad < 0 || edad > ventana) continue;
    const int xa = x1 - (int)((x1 - x0) * (float)edad / ventanaF);
    const int largo = (int)((x1 - x0) * dur * 1000.f / ventanaF);
    const int y = yDe(v.hz);
    if (y < y0 - 2 || y > y1 + 2) continue;
    const int grosor = 2 + (int)(3 * v.vel);
    const int xb = xa + largo > x1 ? x1 : xa + largo;
    g.fillRect(xa < x0 ? x0 : xa, y - grosor / 2, xb - (xa < x0 ? x0 : xa) + 1, grosor, iGemelo(v.gemelo, 0.55f));
    if (xa >= x0) g.fillRect(xa, y - grosor / 2 - 1, 2, grosor + 2, iGemelo(v.gemelo, 1.f));
  }
  g.drawFastVLine(x1, y0, y1 - y0, I_GRIS_OSC);
  texto(g, "-12 s", x0, 230, I_GRIS); textoDer(g, "ahora", x1, 230, I_GRIS);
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
    case V_DIVERGENCIA: vistaDivergencia(g, e); break;
    case V_CANTO: vistaCanto(g, e); break;
    default: vistaPendulos(g, e);
  }
  columnaDerecha(g, e);
}

}  // namespace lcard
