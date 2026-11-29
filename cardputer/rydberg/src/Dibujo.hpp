// Dibujo.hpp — RYDBERG para Cardputer · las dos pantallas
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
//   TERM512 (320×240, 8 bits con paleta)  espacio de visualización: ÁTOMO, ESPECTRO y CANTO. Cada línea lleva el color
//                                         de su longitud de onda real (Balmer en el visible; Lyman ultravioleta;
//                                         Paschen y siguientes, infrarrojo).
//   pantalla nativa (240×135, 16 bits)    espacio de control: un parámetro a la vez, con letra grande.
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Interfaz.hpp"
#include "Texto.hpp"

namespace rcard {

using namespace comun;
using rydberg::NMAX;
using rydberg::NATOMO;

// ============================================================================ estado que se dibuja
struct FotonVis { int8_t hi, lo; uint8_t atomo; float hz; uint32_t t0; };
static const int N_FOTONES_VIS = 64;

struct Estado {
  const rydberg::Nucleo* n = nullptr;
  const Ajustes* a = nullptr;
  int grupo = 0, sel = 0;
  uint32_t ahora = 0;
  char aviso[48] = {0}; uint32_t avisoHasta = 0;
  uint32_t midiSalT = 0, midiEntT = 0;
  char midiEntTexto[24] = {0};
  FotonVis fotones[N_FOTONES_VIS] = {};
  uint32_t nFotones = 0;
  float cpu = 0.f;
  bool ayuda = false, prueba = false;
  int pinesTX = 1, pinesRX = 2;

  void avisar(const char* s, uint32_t ms = 1400) { snprintf(aviso, sizeof aviso, "%s", s); avisoHasta = ahora + ms; }
  void foton(int hi, int lo, int atomo, float hz, uint32_t t) {
    FotonVis& f = fotones[nFotones % N_FOTONES_VIS];
    f.hi = (int8_t)hi; f.lo = (int8_t)lo; f.atomo = (uint8_t)atomo; f.hz = hz; f.t0 = t; ++nFotones;
  }
};

// ============================================================================ color
static const uint32_t C_ATOMO[NATOMO] = {0xF2E6D3, 0xD9A441, 0x3FB8AF, 0xC2477A};
// diez bandas de longitud de onda: ultravioleta, el visible en seis, infrarrojo cercano y lejano
static const int N_BANDAS = 10;
static const uint32_t C_BANDA[N_BANDAS] = {0x8F7BD8, 0x8A3FFF, 0x3F5BFF, 0x2FB4FF, 0x3FE06A, 0xC8E83F, 0xFFB03F, 0xFF3F3F, 0xB02A3A, 0x6E2A3A};
static const char* const NOMBRE_BANDA[N_BANDAS] = {"UV", "violeta", "azul", "cian", "verde", "amarillo", "naranja", "rojo", "IR", "IR lejano"};
static inline int banda(float nm) {
  if (nm < 380.f) return 0;
  if (nm < 420.f) return 1;
  if (nm < 450.f) return 2;
  if (nm < 495.f) return 3;
  if (nm < 530.f) return 4;
  if (nm < 580.f) return 5;
  if (nm < 620.f) return 6;
  if (nm < 750.f) return 7;
  if (nm < 1500.f) return 8;
  return 9;
}

// paleta del lienzo de 8 bits: 0–11 base (Texto.hpp), 16–79 átomos, 80–239 bandas (16 niveles cada una)
enum : uint8_t { I_ATOMO = 16, I_BANDA = 80 };
static inline uint8_t iAtomo(int a, float t) { int l = (int)(t * 15.f + 0.5f); l = l < 0 ? 0 : (l > 15 ? 15 : l); return (uint8_t)(I_ATOMO + 16 * (a & 3) + l); }
static inline uint8_t iBanda(int b, float t) { int l = (int)(t * 15.f + 0.5f); l = l < 0 ? 0 : (l > 15 ? 15 : l); return (uint8_t)(I_BANDA + 16 * b + l); }
static inline uint8_t iLinea(int hi, int lo, float t) { return iBanda(banda(rydberg::lambdaNm(hi, lo)), t); }

static inline void prepararPaleta(Lienzo& g) {
  paletaBase(g);
  auto put = [&](int i, uint32_t c) { g.setPaletteColor(i, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c); };
  for (int a = 0; a < NATOMO; ++a) for (int l = 0; l < 16; ++l) put(I_ATOMO + 16 * a + l, mezclar(C_FONDO, C_ATOMO[a], l / 15.f));
  for (int b = 0; b < N_BANDAS; ++b) for (int l = 0; l < 16; ++l) put(I_BANDA + 16 * b + l, mezclar(C_FONDO, C_BANDA[b], l / 15.f));
}

// "3→2 La4 +5c"
static inline void nombreFoton(int hi, int lo, float hz, char* s, int tam) {
  char n[16]; nombreAltura(hz, n, sizeof n);
  snprintf(s, tam, "%d→%d %s", hi, lo, n);
}

// ============================================================================ pantalla nativa: control
static inline void dibujarControl(Lienzo& g, const Estado& e) {
  const Ajustes& a = *e.a; const rydberg::Nucleo& n = *e.n;
  const uint32_t fondo = g.color888(0x0F, 0x0B, 0x0A);
  auto C = [&](uint32_t hex) { return g.color888((hex >> 16) & 255, (hex >> 8) & 255, hex & 255); };
  g.fillScreen(fondo);

  if (e.ayuda) {
    g.setFont(&fonts::FreeSansBold9pt7b); texto(g, "TECLAS", 6, 2, C(C_OCRE));
    g.setFont(&fonts::Font0);
    static const char* const L[] = {
      ";  .  elegir      ,  /  cambiar",
      "TAB grupo   ENTER acción   H ayuda",
      "ESPACIO excitar los átomos",
      "1 2 3  modo: cascada, espectro, Zeeman",
      "O olvidar el espectro   F fina",
      "+ -  más o menos átomos",
      "V vista   P pánico MIDI",
      "fn: pasos x5 · grupo anterior"};
    for (int i = 0; i < 8; ++i) texto(g, L[i], 6, 26 + i * 13, C(i % 2 ? C_CREMA : 0xD8CBB8));
    return;
  }

  // grupos
  g.setFont(&fonts::Font0);
  int x = 4;
  for (int k = 0; k < N_GRUPOS; ++k) {
    const int w = anchoTexto(g, NOMBRE_GRUPO[k]) + 8;
    if (k == e.grupo) { g.fillRoundRect(x - 1, 2, w, 12, 3, C(C_OCRE)); texto(g, NOMBRE_GRUPO[k], x + 3, 4, fondo); }
    else texto(g, NOMBRE_GRUPO[k], x + 3, 4, C(C_GRIS));
    x += w + 2;
  }
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(222, 8, 3, sal ? C(C_OCRE) : C(C_GRIS_OSC));
  g.fillCircle(233, 8, 3, ent ? C(C_TEAL) : C(C_GRIS_OSC));

  // los 4 átomos: barra hasta su energía y su nivel n
  for (int i = 0; i < NATOMO; ++i) {
    const int bx = 4 + i * 58, by = 18, bw = 55, bh = 10;
    const bool activo = i < n.atomos;
    g.fillRect(bx, by, bw, bh, C(mezclar(0x0F0B0A, C_ATOMO[i], activo ? 0.18f : 0.06f)));
    if (activo) {
      const float en = rydberg::energia(n.atomo[i].n);
      g.fillRect(bx, by, (int)(bw * en + 0.5f), bh, C(C_ATOMO[i]));
      char s[8]; snprintf(s, sizeof s, "n=%d", n.atomo[i].n);
      g.setFont(&fonts::Font0); textoDer(g, s, bx + bw - 2, by + 1, en > 0.75f ? fondo : C(C_CREMA));
    }
  }

  Param lista[N_PARAMS]; const int cuantos = paramsDe((Grupo)e.grupo, lista);
  const int sel = e.sel < 0 ? 0 : (e.sel >= cuantos ? cuantos - 1 : e.sel);
  const Param p = lista[sel];
  const Def& d = DEFS[p];
  char val[40], desc[64]; textoValor(a, p, val, sizeof val, desc, sizeof desc);

  static const lgfx::IFont* const NOMBRES[] = {&fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
  ajustarFuente(g, d.nombre, 196, NOMBRES, 2);
  texto(g, d.nombre, 8, g.fontHeight() > 24 ? 31 : 34, C(C_OCRE));
  char pos[8]; snprintf(pos, sizeof pos, "%d/%d", sel + 1, cuantos);
  g.setFont(&fonts::Font0); textoDer(g, pos, 234, 38, C(C_GRIS));

  static const lgfx::IFont* const GRANDES[] = {&fonts::FreeSansBold24pt7b, &fonts::FreeSansBold18pt7b, &fonts::FreeSansBold12pt7b, &fonts::FreeSansBold9pt7b};
  ajustarFuente(g, val, 208, GRANDES, 4);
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
  const rydberg::Nucleo& n = *e.n;
  g.fillRect(0, 0, VX, Y0 - 1, I_PANEL);
  g.setFont(&fonts::FreeSansBold9pt7b);
  int x = texto(g, "RYDBERG", 5, 3, I_OCRE) + 9;
  texto(g, rydberg::NOMBRE_MODO[n.modo], 5 + x, 3, I_CREMA);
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

static inline void columnaDerecha(Lienzo& g, const Estado& e) {
  const rydberg::Nucleo& n = *e.n;
  const int x0 = XCOL;
  g.fillRect(x0, Y0, VX - x0, VY - Y0, I_FONDO);
  g.drawFastVLine(x0, Y0, VY - Y0, I_GRIS_OSC);
  const int x = x0 + 6, w = VX - x - 6;
  g.setFont(&fonts::Font0);
  texto(g, "FOTONES", x, Y0 + 5, I_OCRE);
  for (int k = 1; k <= 6 && k <= (int)e.nFotones; ++k) {
    const FotonVis& f = e.fotones[(e.nFotones - k) % N_FOTONES_VIS];
    char s[24]; nombreFoton(f.hi, f.lo, f.hz, s, sizeof s);
    const int y = Y0 + 17 + (k - 1) * 11;
    const float edad = (e.ahora - f.t0) / 1000.f;
    g.fillRect(x, y + 1, 5, 6, iLinea(f.hi, f.lo, edad < 2.f ? 1.f : 0.55f));
    texto(g, s, x + 8, y, edad < 2.f ? I_CREMA : I_GRIS);
  }
  int y = 120;
  medidor(g, x, y, w, "CONTINUO", n.continuo * 10.f, I_MAGENTA); y += 17;
  medidor(g, x, y, w, "CAMPO B", n.campo, I_TEAL); y += 17;
  medidor(g, x, y, w, "ESPACIO", n.espacio, I_OCRE); y += 17;
  char s[32];
  snprintf(s, sizeof s, "H-alfa %.0f Hz", n.refHz); texto(g, s, x, y + 2, I_GRIS); y += 11;
  snprintf(s, sizeof s, "%d átomos n%d", n.atomos, n.nmax); texto(g, s, x, y + 2, I_GRIS); y += 11;
  snprintf(s, sizeof s, "%lu fotones", (unsigned long)n.emitidos); texto(g, s, x, y + 2, I_GRIS); y += 11;
  snprintf(s, sizeof s, "cpu %d%%", (int)(e.cpu * 100 + 0.5f)); texto(g, s, x, y + 2, e.cpu > 0.8f ? I_ROJO : I_GRIS); y += 14;
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(x + 3, y + 4, 3, sal ? I_OCRE : I_GRIS_OSC); texto(g, "OUT", x + 9, y + 1, I_GRIS);
  g.fillCircle(x + 39, y + 4, 3, ent ? I_TEAL : I_GRIS_OSC); texto(g, "IN", x + 45, y + 1, I_GRIS);
  if (e.midiEntTexto[0] && e.ahora - e.midiEntT < 3000) texto(g, e.midiEntTexto, x, y + 11, I_TEAL);
}

// ---------------------------------------------------------------------------- ÁTOMO: niveles y saltos
// eje vertical = energía real E = 1 − 1/n² (los niveles altos se apiñan bajo la ionización); una columna por serie
static inline void vistaAtomo(Lienzo& g, const Estado& e) {
  const rydberg::Nucleo& n = *e.n;
  const int yBase = 210, yTop = Y0 + 16, xIzq = 30, xDer = 222;
  auto yDe = [&](int nivel) { return yBase - (int)((yBase - yTop) * rydberg::energia(nivel)); };
  const int nm = n.nmax < 2 ? 2 : (n.nmax > NMAX ? NMAX : n.nmax);
  // ionización
  for (int x = xIzq; x < xDer; x += 4) g.drawPixel(x, yTop, I_GRIS);
  g.setFont(&fonts::Font0);
  texto(g, "ionización", xDer - 60, yTop - 10, I_GRIS);
  // niveles
  int yEtiqueta = 1000;
  for (int k = 1; k <= nm; ++k) {
    const int y = yDe(k);
    g.drawFastHLine(xIzq, y, xDer - xIzq, k == 1 ? I_GRIS : I_GRIS_OSC);
    if (yEtiqueta - y >= 9) { char s[6]; snprintf(s, sizeof s, "%d", k); textoDer(g, s, xIzq - 6, y - 3, I_GRIS); yEtiqueta = y; }
  }
  texto(g, "n", 4, yTop - 10, I_GRIS);
  // columnas por serie (llegada 1–5)
  const int nCol = 5, ancho = (xDer - xIzq - 10) / nCol;
  for (int c = 0; c < nCol; ++c) {
    const int cx = xIzq + 6 + c * ancho;
    texto(g, nombreSerie(c + 1), cx, yBase + 6 + (c % 2) * 10, iBanda(banda(rydberg::lambdaNm(c + 2, c + 1)), 0.9f));
  }
  // fotones recientes: flecha de hi a lo, del color de su longitud de onda, se apaga en 2 s
  for (int k = 1; k <= N_FOTONES_VIS && k <= (int)e.nFotones; ++k) {
    const FotonVis& f = e.fotones[(e.nFotones - k) % N_FOTONES_VIS];
    const float edad = (e.ahora - f.t0) / 1000.f;
    if (edad > 2.5f || f.hi > nm || f.lo < 1) continue;
    const int c = (f.lo > nCol ? nCol : f.lo) - 1;
    const int x = xIzq + 10 + c * ancho + ((f.hi - f.lo - 1) * 4) % (ancho - 12);
    const int y1 = yDe(f.hi), y2 = yDe(f.lo);
    const float t = 1.f - edad / 2.5f;
    const uint8_t col = iLinea(f.hi, f.lo, 0.25f + 0.75f * t);
    g.drawFastVLine(x, y1, y2 - y1, col);
    if (t > 0.6f) g.drawFastVLine(x + 1, y1, y2 - y1, col);
    g.fillTriangle(x - 3, y2 - 6, x + 4, y2 - 6, x, y2, col);
  }
  // átomos: un punto en su nivel, a la derecha
  for (int a = 0; a < n.atomos && a < NATOMO; ++a) {
    const int nv = n.atomo[a].n > nm ? nm : n.atomo[a].n;
    const int y = yDe(nv);
    g.fillCircle(xDer - 4 - a * 9, y, 3, iAtomo(a, 1.f));
  }
  // continuo de dos fotones: centelleo entre n=2 y n=1 a la izquierda
  if (n.continuo > 0.002f) {
    const int y1 = yDe(2), y2 = yDe(1);
    const int puntos = (int)(n.continuo * 400.f);
    uint32_t s = e.ahora * 2654435761u;
    for (int i = 0; i < puntos && i < 60; ++i) {
      s ^= s << 13; s ^= s >> 17; s ^= s << 5;
      g.drawPixel(xIzq + 2 + (s % 6), y1 + (int)((s >> 8) % (uint32_t)(y2 - y1)), I_MAGENTA);
    }
  }
}

// ---------------------------------------------------------------------------- ESPECTRO: las líneas
// eje horizontal = log de la longitud de onda (90 nm – 13 µm); la altura es cuánto se ha emitido cada línea
static inline void vistaEspectro(Lienzo& g, const Estado& e) {
  const rydberg::Nucleo& n = *e.n;
  const int x0 = 8, x1 = 224, yBase = 196, yTop = Y0 + 40;
  const float lmin = logf(88.f), lmax = logf(13000.f);
  auto xDe = [&](float nm) { return x0 + (int)((x1 - x0) * (logf(nm) - lmin) / (lmax - lmin)); };
  // franja del visible con su arco iris
  const int xv0 = xDe(380.f), xv1 = xDe(750.f);
  for (int x = xv0; x < xv1; ++x) {
    const float nm = expf(lmin + (lmax - lmin) * (float)(x - x0) / (x1 - x0));
    g.drawFastVLine(x, yBase + 3, 6, iBanda(banda(nm), 0.8f));
  }
  g.drawFastHLine(x0, yBase, x1 - x0, I_GRIS);
  g.setFont(&fonts::Font0);
  static const float MARCAS[] = {100.f, 300.f, 1000.f, 3000.f, 10000.f};
  static const char* const ROT[] = {"100", "300 nm", "1 µm", "3 µm", "10 µm"};
  for (int i = 0; i < 5; ++i) { const int x = xDe(MARCAS[i]); g.drawFastVLine(x, yBase, 3, I_GRIS); textoCentro(g, ROT[i], x, yBase + 13, I_GRIS); }
  // escala: la línea más emitida llena el alto
  float maxI = 0.5f;
  for (int h = 2; h <= NMAX; ++h) for (int l = 1; l < h; ++l) if (n.intensidad[h][l] > maxI) maxI = n.intensidad[h][l];
  const int nm = n.nmax < 2 ? 2 : (n.nmax > NMAX ? NMAX : n.nmax);
  for (int h = 2; h <= NMAX; ++h) for (int l = 1; l < h; ++l) {
    const float lam = rydberg::lambdaNm(h, l);
    const int x = xDe(lam);
    const float v = n.intensidad[h][l] / maxI;
    const bool posible = h <= nm;
    if (v < 0.01f) { if (posible) g.drawFastVLine(x, yBase - 3, 3, iLinea(h, l, 0.3f)); continue; }
    const int alto = 6 + (int)((yBase - yTop - 6) * sqrtf(v));
    g.drawFastVLine(x, yBase - alto, alto, iLinea(h, l, 0.35f + 0.65f * v));
    // Zeeman: el triplete se abre con el campo
    if (n.modo == rydberg::ZEEMAN && n.campo > 0.02f) {
      const int dz = 1 + (int)(n.campo * 4.f);
      g.drawFastVLine(x - dz, yBase - alto * 2 / 3, alto * 2 / 3, iLinea(h, l, 0.3f + 0.5f * v));
      g.drawFastVLine(x + dz, yBase - alto * 2 / 3, alto * 2 / 3, iLinea(h, l, 0.3f + 0.5f * v));
    }
    if (v > 0.6f) g.fillRect(x - 1, yBase - alto - 2, 3, 2, I_CREMA);
  }
  // nombres de las series sobre su región
  for (int l = 1; l <= 5; ++l) {
    const float a = rydberg::lambdaNm(l + 1, l), b = 91.1267f * l * l;   // de la línea alfa al límite de la serie
    const int xa = xDe(b), xb = xDe(a);
    const int yf = Y0 + 4 + ((l - 1) % 3) * 11;
    g.drawFastHLine(xa, yf + 9, xb - xa, iLinea(l + 1, l, 0.5f));
    int xt = (xa + xb) / 2;
    const int w = anchoTexto(g, nombreSerie(l));
    if (xt + w / 2 > x1) xt = x1 - w / 2;
    textoCentro(g, nombreSerie(l), xt, yf, iLinea(l + 1, l, 0.9f));
  }
  char s[40]; snprintf(s, sizeof s, "H-alfa 656 nm suena a %.0f Hz", n.refHz);
  texto(g, s, x0, 228, I_GRIS);
}

// ---------------------------------------------------------------------------- CANTO: partitura de los fotones
static inline void vistaCanto(Lienzo& g, const Estado& e) {
  const rydberg::Nucleo& n = *e.n;
  const int x0 = 34, x1 = 226, y0 = Y0 + 6, y1 = 224;
  const uint32_t ventana = 12000;
  const int nm = n.nmax < 2 ? 2 : (n.nmax > NMAX ? NMAX : n.nmax);
  // rango: de la línea más grave posible (nm → nm−1) al límite de Lyman
  float fmin = n.lineaHz(nm, nm - 1), fmax = n.refHz / rydberg::NU_HALFA;
  if (fmin < 20.f) fmin = 20.f;
  const float lo = 12.f * log2f(fmin / 440.f) + 69.f - 1.f, hi = 12.f * log2f(fmax / 440.f) + 69.f + 1.f;
  auto yDe = [&](float hz) { const float m = 12.f * log2f(hz / 440.f) + 69.f; return y1 - (int)((y1 - y0) * (m - lo) / (hi - lo)); };
  g.setFont(&fonts::Font0);
  for (int m = (int)ceilf(lo); m <= (int)hi; ++m) {
    if (m % 12) continue;
    const int y = y1 - (int)((y1 - y0) * (m - lo) / (hi - lo));
    for (int x = x0; x < x1; x += 2) g.drawPixel(x, y, I_GRIS_OSC);
    char s[8]; snprintf(s, sizeof s, "Do%d", m / 12 - 2); texto(g, s, 4, y - 3, I_GRIS);
  }
  // el pentagrama del hidrógeno: todas las líneas posibles, tenues, del color de su serie
  for (int h = 2; h <= nm; ++h) for (int l = 1; l < h; ++l) {
    const int y = yDe(n.lineaHz(h, l));
    if (y < y0 || y > y1) continue;
    for (int x = x0; x < x1; x += 6) g.drawPixel(x, y, iLinea(h, l, 0.3f));
    g.drawFastHLine(x1 - 4, y, 8, iLinea(h, l, 0.7f));
  }
  // fotones: un golpe con su estela, que se apaga
  for (int k = 1; k <= N_FOTONES_VIS && k <= (int)e.nFotones; ++k) {
    const FotonVis& f = e.fotones[(e.nFotones - k) % N_FOTONES_VIS];
    if (e.ahora - f.t0 > ventana) continue;
    const int x = x1 - (int)((x1 - x0) * (float)(e.ahora - f.t0) / ventana);
    const int y = yDe(f.hz);
    if (y < y0 - 2 || y > y1 + 2) continue;
    const int largo = 6 + 10 / (1 + f.hi - f.lo);
    g.drawFastHLine(x, y, largo, iLinea(f.hi, f.lo, 0.5f));
    g.fillRect(x - 1, y - 2, 3, 5, iLinea(f.hi, f.lo, 1.f));
  }
  g.drawFastVLine(x1, y0, y1 - y0, I_GRIS_OSC);
  texto(g, "-12 s", x0, 230, I_GRIS); textoDer(g, "ahora", x1, 230, I_GRIS);
}

static inline void barrasDePrueba(Lienzo& g) {
  static const uint8_t B[8] = {I_BLANCO, I_OCRE, I_TEAL, I_VERDE, I_MAGENTA, I_ROJO, I_BANDA + 16 * 2 + 15, I_FONDO};
  for (int i = 0; i < 8; ++i) g.fillRect(i * 40, 0, 40, 180, B[i]);
  for (int i = 0; i < 10; ++i) g.fillRect(i * 32, 180, 32, 30, iBanda(i, 1.f));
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
    case V_ESPECTRO: vistaEspectro(g, e); break;
    case V_CANTO: vistaCanto(g, e); break;
    default: vistaAtomo(g, e);
  }
  columnaDerecha(g, e);
}

}  // namespace rcard
