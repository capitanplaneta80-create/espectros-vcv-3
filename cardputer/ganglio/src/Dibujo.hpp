// Dibujo.hpp — GANGLIO para Cardputer · las dos pantallas
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
//   TERM512 (ILI9341, 320×240)   espacio de visualización: RED, EEG, CANTO y HÁBITO. Lienzo de 8 bits con paleta
//                                propia (77 KB): sin PSRAM no cabe uno de 16 bits junto al resto.
//   pantalla nativa (240×135)    espacio de control: un parámetro a la vez, con letra grande. Lienzo de 16 bits.
//
// Solo usa la API de LovyanGFX/M5GFX sobre LGFX_Sprite, así que el mismo código dibuja en el Cardputer y en el
// computador (tools/vista_previa.cpp, para revisar las pantallas sin el aparato).
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Interfaz.hpp"

namespace gcard {

using Lienzo = lgfx::LGFX_Sprite;

// ============================================================================ estado que se dibuja
struct NotaVis { float hz, vel; uint8_t neurona; uint32_t t0, t1; };   // t1 = 0 mientras suena
static const int N_NOTAS_VIS = 48;

struct Estado {
  const ganglio::Nucleo* n = nullptr;
  const Ajustes* a = nullptr;
  int grupo = 0, sel = 0;
  uint32_t ahora = 0;
  char aviso[48] = {0}; uint32_t avisoHasta = 0;
  uint32_t midiSalT = 0, midiEntT = 0, relojT = 0;
  char midiEntTexto[24] = {0};
  NotaVis notas[N_NOTAS_VIS] = {};
  uint32_t nNotas = 0;
  float cpu = 0.f;                 // fracción del tiempo de audio que usa el núcleo
  bool ayuda = false;
  bool prueba = false;             // barras de color en la TERM512
  int pinesTX = 1, pinesRX = 2;

  void avisar(const char* s, uint32_t ms = 1400) { snprintf(aviso, sizeof aviso, "%s", s); avisoHasta = ahora + ms; }
  // el hilo de audio registra el canto aquí
  void notaOn(int neurona, float hz, float vel, uint32_t t) {
    NotaVis& v = notas[nNotas % N_NOTAS_VIS];
    v.hz = hz; v.vel = vel; v.neurona = (uint8_t)neurona; v.t0 = t; v.t1 = 0; ++nNotas;
  }
  void notaOff(int neurona, uint32_t t) {
    for (int k = 1; k <= N_NOTAS_VIS && k <= (int)nNotas; ++k) {
      NotaVis& v = notas[(nNotas - k) % N_NOTAS_VIS];
      if (v.neurona == neurona && v.t1 == 0) { v.t1 = t; return; }
    }
  }
};

// ============================================================================ color
static inline uint32_t rgb(uint32_t hex) { return hex; }
static const uint32_t C_FONDO = 0x0F0B0A, C_PANEL = 0x1D1613, C_CREMA = 0xF2E6D3, C_OCRE = 0xD9A441,
                      C_OCRE_OSC = 0x6E5220, C_TEAL = 0x3FB8AF, C_MAGENTA = 0xC2477A, C_GRIS = 0x7A6D63,
                      C_GRIS_OSC = 0x3A302B, C_BLANCO = 0xFFFFFF, C_ROJO = 0xE5484D, C_VERDE = 0x7CC46B;
static const uint32_t C_NEURONA[8] = {0xE8B04A, 0xF07F4F, 0xE5566E, 0xC64FA8, 0x8E6BE0, 0x4E8FE0, 0x3FB8AF, 0x7CC46B};

static inline uint32_t mezclar(uint32_t a, uint32_t b, float t) {
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  const int ra = (a >> 16) & 255, ga = (a >> 8) & 255, ba = a & 255, rb = (b >> 16) & 255, gb = (b >> 8) & 255, bb = b & 255;
  return ((uint32_t)(ra + (rb - ra) * t) << 16) | ((uint32_t)(ga + (gb - ga) * t) << 8) | (uint32_t)(ba + (bb - ba) * t);
}

// paleta del lienzo de 8 bits (TERM512): índices fijos
enum : uint8_t {
  I_FONDO = 0, I_PANEL, I_CREMA, I_OCRE, I_OCRE_OSC, I_TEAL, I_MAGENTA, I_GRIS, I_GRIS_OSC, I_BLANCO, I_ROJO, I_VERDE,
  I_NEUR = 16,      // 16 + 16·k + nivel (0–15): neurona k, del fondo a su color
  I_EXC = 144,      // 16 niveles: sinapsis excitadora (ocre)
  I_INH = 160,      // 16 niveles: sinapsis inhibidora (teal)
  I_GRIS_R = 176,   // 16 grises cálidos
};
static inline uint8_t iNeur(int k, float t) { int l = (int)(t * 15.f + 0.5f); l = l < 0 ? 0 : (l > 15 ? 15 : l); return (uint8_t)(I_NEUR + 16 * (k & 7) + l); }
static inline uint8_t iRampa(uint8_t base, float t) { int l = (int)(t * 15.f + 0.5f); l = l < 0 ? 0 : (l > 15 ? 15 : l); return (uint8_t)(base + l); }

static inline void prepararPaleta(Lienzo& g) {
  auto put = [&](int i, uint32_t c) { g.setPaletteColor(i, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c); };
  for (int i = 0; i < 256; ++i) put(i, C_FONDO);
  put(I_FONDO, C_FONDO); put(I_PANEL, C_PANEL); put(I_CREMA, C_CREMA); put(I_OCRE, C_OCRE); put(I_OCRE_OSC, C_OCRE_OSC);
  put(I_TEAL, C_TEAL); put(I_MAGENTA, C_MAGENTA); put(I_GRIS, C_GRIS); put(I_GRIS_OSC, C_GRIS_OSC); put(I_BLANCO, C_BLANCO);
  put(I_ROJO, C_ROJO); put(I_VERDE, C_VERDE);
  for (int k = 0; k < 8; ++k) for (int l = 0; l < 16; ++l) put(I_NEUR + 16 * k + l, mezclar(C_FONDO, C_NEURONA[k], l / 15.f));
  for (int l = 0; l < 16; ++l) {
    put(I_EXC + l, mezclar(C_FONDO, C_OCRE, l / 15.f));
    put(I_INH + l, mezclar(C_FONDO, C_TEAL, l / 15.f));
    put(I_GRIS_R + l, mezclar(C_FONDO, C_CREMA, l / 15.f));
  }
}

// ============================================================================ texto con tildes
// Las fuentes GFX son ASCII: las tildes se dibujan encima. Las alturas de mayúsculas y minúsculas de cada fuente
// se miden una vez, dibujando «H» y «x» en un lienzo de 1 bit.
struct Metrica { const lgfx::IFont* f; float tam; int8_t capTop, xTop, capBot; };
static Metrica g_metricas[16]; static int g_nMetricas = 0;

static inline int primeraFila(const lgfx::IFont* f, float tam, const char* s, bool ultima = false) {
  Lienzo t; t.setColorDepth(1);
  if (!t.createSprite(64, 80)) return 0;
  t.fillScreen(0); t.setFont(f); t.setTextSize(tam); t.setTextDatum(lgfx::textdatum_t::top_left); t.setTextColor(1);
  t.drawString(s, 0, 0);
  int fila = 0; bool ok = false;
  for (int k = 0; k < 80 && !ok; ++k) { const int y = ultima ? 79 - k : k; for (int x = 0; x < 64; ++x) if (t.readPixel(x, y)) { fila = y; ok = true; break; } }
  t.deleteSprite();
  return fila;
}
static inline const Metrica& metrica(Lienzo& g) {
  const lgfx::IFont* f = g.getFont(); const float tam = g.getTextSizeX();
  for (int i = 0; i < g_nMetricas; ++i) if (g_metricas[i].f == f && g_metricas[i].tam == tam) return g_metricas[i];
  Metrica m; m.f = f; m.tam = tam; m.capTop = (int8_t)primeraFila(f, tam, "H"); m.xTop = (int8_t)primeraFila(f, tam, "x"); m.capBot = (int8_t)primeraFila(f, tam, "H", true);
  if (g_nMetricas < 16) { g_metricas[g_nMetricas++] = m; return g_metricas[g_nMetricas - 1]; }
  g_metricas[15] = m; return g_metricas[15];
}

// un tramo: o bien una racha de ASCII simple, o bien una sola letra especial
static inline const char* tramo(const char* s, char* buf, int tam, Diacritico& d) {
  int n = 0; d = D_NADA;
  if ((uint8_t)*s >= 0x80) { char c; s = siguienteLetra(s, c, d); buf[0] = c; buf[1] = 0; return s; }
  while (*s && (uint8_t)*s < 0x80 && n < tam - 1) buf[n++] = *s++;
  buf[n] = 0; return s;
}

static inline int anchoTexto(Lienzo& g, const char* s) {
  int w = 0; char b[64]; Diacritico d;
  while (*s) { s = tramo(s, b, sizeof b, d); w += g.textWidth(b); }
  return w;
}

// línea gruesa sin transparencia (drawWideLine mezcla con alfa y no sirve en un lienzo con paleta)
static inline void linea(Lienzo& g, int x0, int y0, int x1, int y1, float grosor, uint32_t c) {
  g.drawLine(x0, y0, x1, y1, c);
  if (grosor >= 1.f) g.drawLine(x0 + 1, y0, x1 + 1, y1, c);
  if (grosor >= 1.5f) g.drawLine(x0, y0 + 1, x1, y1 + 1, c);
}

// dibuja con el dato arriba a la izquierda; devuelve el ancho
static inline int texto(Lienzo& g, const char* s, int x, int y, uint32_t color) {
  g.setTextDatum(lgfx::textdatum_t::top_left); g.setTextColor(color);
  const Metrica& m = metrica(g);
  const int fh = g.fontHeight();
  const float grosor = fh > 30 ? 1.6f : (fh > 18 ? 1.1f : 0.5f);
  int cx = x; char b[64]; Diacritico d;
  while (*s) {
    s = tramo(s, b, sizeof b, d);
    const int w = g.textWidth(b);
    if (d == (Diacritico)0x11) {          // punto medio
      const int cy = y + (m.xTop + m.capBot) / 2;
      if (fh > 18) g.fillCircle(cx + w / 2, cy, 2, color); else g.fillRect(cx + w / 2 - 1, cy - 1, 2, 2, color);
    } else if (d == (Diacritico)0x10) {   // ±
      const int cy = y + m.capTop + (int)((fh - m.capTop) * 0.25f), h = (int)((fh - m.capTop) * 0.28f) + 1;
      g.drawFastHLine(cx + 1, cy, w - 2, color); g.drawFastVLine(cx + w / 2, cy - h, 2 * h + 1, color);
      g.drawFastHLine(cx + 1, cy + h + 2, w - 2, color);
      if (fh > 18) { g.drawFastHLine(cx + 1, cy + 1, w - 2, color); g.drawFastHLine(cx + 1, cy + h + 3, w - 2, color); }
    } else {
      g.drawString(b, cx, y);
    }
    if (d >= D_AGUDO && d <= D_DIERESIS) {
      const bool mayus = b[0] >= 'A' && b[0] <= 'Z';
      const int top = y + (mayus ? m.capTop : m.xTop);
      const int alto = fh > 30 ? 5 : (fh > 18 ? 4 : 2);
      const int base = top - 2;
      const int mx = cx + w / 2;
      if (d == D_AGUDO) linea(g, mx - alto / 2, base, mx + alto / 2 + 1, base - alto, grosor, color);
      else if (d == D_DIERESIS) { g.fillRect(mx - alto / 2 - 2, base - 2, 2, 2, color); g.fillRect(mx + alto / 2, base - 2, 2, 2, color); }
      else {   // virgulilla
        const int a = alto;
        linea(g, mx - a, base, mx - a / 2, base - a / 2, grosor, color);
        linea(g, mx - a / 2, base - a / 2, mx + a / 2, base, grosor, color);
        linea(g, mx + a / 2, base, mx + a, base - a / 2, grosor, color);
      }
    }
    cx += w;
  }
  return cx - x;
}
static inline int textoCentro(Lienzo& g, const char* s, int cx, int y, uint32_t c) { return texto(g, s, cx - anchoTexto(g, s) / 2, y, c); }
static inline int textoDer(Lienzo& g, const char* s, int xd, int y, uint32_t c) { return texto(g, s, xd - anchoTexto(g, s), y, c); }

// la fuente más grande de la lista que deja caber el texto en `ancho`
static inline void ajustarFuente(Lienzo& g, const char* s, int ancho, const lgfx::IFont* const* fuentes, int n) {
  for (int i = 0; i < n; ++i) { g.setFont(fuentes[i]); g.setTextSize(1); if (anchoTexto(g, s) <= ancho) return; }
}

// ============================================================================ pantalla nativa: control
// 240×135, 16 bits. Arriba: grupos y las 8 neuronas. Centro: el parámetro elegido, grande. Abajo: vecinos o aviso.
static inline void dibujarControl(Lienzo& g, const Estado& e) {
  const Ajustes& a = *e.a; const ganglio::Nucleo& n = *e.n;
  const uint32_t fondo = g.color888(0x0F, 0x0B, 0x0A);
  auto C = [&](uint32_t hex) { return g.color888((hex >> 16) & 255, (hex >> 8) & 255, hex & 255); };
  g.fillScreen(fondo);

  if (e.ayuda) {
    g.setFont(&fonts::FreeSansBold9pt7b); texto(g, "TECLAS", 6, 2, C(C_OCRE));
    g.setFont(&fonts::Font0);
    static const char* const L[] = {
      ";  .  elegir      ,  /  cambiar",
      "TAB grupo   ENTER acción   H ayuda",
      "1-8 estimular (sostener)",
      "ESPACIO congelar   T temperamento",
      "S sacudir  M mutar  N red nueva",
      "F fábrica  L lectura  O olvidar",
      "C canta  B bordón  E escucha  V vista",
      "G guardar  K cargar  P pánico MIDI",
      "fn: pasos x5 · grupo anterior"};
    for (int i = 0; i < 9; ++i) texto(g, L[i], 6, 24 + i * 12, C(i % 2 ? C_CREMA : 0xD8CBB8));
    return;
  }

  // fila de grupos
  g.setFont(&fonts::Font0);
  int x = 4;
  for (int k = 0; k < N_GRUPOS; ++k) {
    const int w = anchoTexto(g, NOMBRE_GRUPO[k]) + 8;
    if (k == e.grupo) { g.fillRoundRect(x - 1, 2, w, 12, 3, C(C_OCRE)); texto(g, NOMBRE_GRUPO[k], x + 3, 4, fondo); }
    else texto(g, NOMBRE_GRUPO[k], x + 3, 4, C(C_GRIS));
    x += w + 1;
  }
  // actividad MIDI: salida y entrada
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(222, 8, 3, sal ? C(C_OCRE) : C(C_GRIS_OSC));
  g.fillCircle(233, 8, 3, ent ? C(C_TEAL) : C(C_GRIS_OSC));

  // las 8 neuronas: barra de actividad; borde blanco si están cantando
  for (int i = 0; i < 8; ++i) {
    const int bx = 4 + i * 29, by = 18, bw = 26, bh = 9;
    g.fillRect(bx, by, bw, bh, C(mezclar(0x0F0B0A, C_NEURONA[i], 0.18f)));
    g.fillRect(bx, by, (int)(bw * n.o[i] + 0.5f), bh, C(C_NEURONA[i]));
    if (n.activas & (1 << i)) g.drawRect(bx - 1, by - 1, bw + 2, bh + 2, C(C_CREMA));
  }

  // parámetro elegido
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
  const int yv = 76 - (mv.capTop + mv.capBot) / 2;   // las mayúsculas, centradas entre el nombre y la barra
  // flechas a los lados (cambiar)
  if (d.tipo != T_ACCION) {
    g.fillTriangle(3, 76, 9, 70, 9, 82, C(C_GRIS));
    g.fillTriangle(237, 76, 231, 70, 231, 82, C(C_GRIS));
  }
  textoCentro(g, val, 120, yv, d.tipo == T_ACCION ? C(C_TEAL) : C(C_CREMA));

  // barra para los numéricos
  if (d.tipo == T_NUM) {
    const float t = (a.v[p] - d.min) / (d.max - d.min);
    g.fillRect(14, 99, 212, 3, C(C_GRIS_OSC));
    g.fillRect(14, 99, (int)(212 * t + 0.5f), 3, C(C_OCRE));
  }

  // abajo: aviso, o la descripción y los vecinos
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

// ============================================================================ TERM512: visualización
static const int VX = 320, VY = 240;

static const int Y0 = 31;   // donde empieza el contenido, bajo el encabezado

static inline void encabezado(Lienzo& g, const Estado& e, const char* vista) {
  const ganglio::Nucleo& n = *e.n;
  g.fillRect(0, 0, VX, Y0 - 1, I_PANEL);
  g.setFont(&fonts::FreeSansBold9pt7b);
  int x = texto(g, "GANGLIO", 5, 3, I_OCRE) + 9;
  x += texto(g, n.nombreTemperamento(), 5 + x, 3, I_CREMA);
  if (n.mutado) texto(g, "*", 7 + x, 3, I_MAGENTA);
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

static inline void columnaDerecha(Lienzo& g, const Estado& e, int x0) {
  const ganglio::Nucleo& n = *e.n;
  g.fillRect(x0, Y0, VX - x0, VY - Y0, I_FONDO);
  g.drawFastVLine(x0, Y0, VY - Y0, I_GRIS_OSC);
  const int x = x0 + 6, w = VX - x - 6;
  g.setFont(&fonts::Font0);
  texto(g, "CANTO", x, Y0 + 5, I_OCRE);
  // últimas notas
  int fila = 0;
  for (int k = 1; k <= 6 && k <= (int)e.nNotas; ++k) {
    const NotaVis& v = e.notas[(e.nNotas - k) % N_NOTAS_VIS];
    char s[24]; nombreAltura(v.hz, s, sizeof s);
    const int y = Y0 + 17 + fila * 11;
    g.fillRect(x, y + 1, 5, 6, iNeur(v.neurona, v.t1 ? 0.45f : 1.f));
    texto(g, s, x + 8, y, v.t1 ? I_GRIS : I_CREMA);
    ++fila;
  }
  int y = 120;
  float hab = n.habito() / 3.f;
  medidor(g, x, y, w, "OÍDO", n.nivelBordon * 1.6f, I_TEAL); y += 17;
  medidor(g, x, y, w, "BRILLO", n.brillo * 2.f, I_OCRE); y += 17;
  medidor(g, x, y, w, "HÁBITO", hab, I_MAGENTA); y += 17;
  char s[32];
  snprintf(s, sizeof s, "umbral %d%%", (int)(n.umbral * 100 + 0.5f)); texto(g, s, x, y + 2, I_GRIS); y += 11;
  snprintf(s, sizeof s, "lectura %d%%", (int)(n.mezcla * 100 + 0.5f)); texto(g, s, x, y + 2, I_GRIS); y += 11;
  snprintf(s, sizeof s, "%lu notas", (unsigned long)n.nNotas); texto(g, s, x, y + 2, I_GRIS); y += 11;
  snprintf(s, sizeof s, "cpu %d%%", (int)(e.cpu * 100 + 0.5f)); texto(g, s, x, y + 2, e.cpu > 0.8f ? I_ROJO : I_GRIS); y += 14;
  // MIDI
  const bool sal = e.ahora - e.midiSalT < 120, ent = e.ahora - e.midiEntT < 120;
  g.fillCircle(x + 3, y + 4, 3, sal ? I_OCRE : I_GRIS_OSC); texto(g, "OUT", x + 9, y + 1, I_GRIS);
  g.fillCircle(x + 39, y + 4, 3, ent ? I_TEAL : I_GRIS_OSC); texto(g, "IN", x + 45, y + 1, I_GRIS);
  if (e.midiEntTexto[0] && e.ahora - e.midiEntT < 3000) texto(g, e.midiEntTexto, x, y + 11, I_TEAL);
}

// posiciones de las 8 neuronas en el anillo
static inline void posNeurona(int i, int cx, int cy, int r, int& x, int& y) {
  const float ang = -1.5707963f + i * (6.2831853f / 8.f);
  x = cx + (int)(r * cosf(ang)); y = cy + (int)(r * sinf(ang));
}

static inline void vistaRed(Lienzo& g, const Estado& e) {
  const ganglio::Nucleo& n = *e.n;
  const int cx = 112, cy = 132, r = 84;
  // sinapsis: W + hábito. Excitadoras en ocre, inhibidoras en teal; el brillo es la fuerza por la actividad que llega
  for (int i = 0; i < 8; ++i) for (int j = 0; j < 8; ++j) {
    if (i == j) continue;
    const float w = n.W[i][j] + n.D[i][j];
    const float f = fabsf(w);
    if (f < 0.8f) continue;
    const float t = fminf(1.f, f / 7.f) * (0.35f + 0.65f * n.o[j]);
    int x0, y0, x1, y1; posNeurona(j, cx, cy, r, x0, y0); posNeurona(i, cx, cy, r, x1, y1);
    // curva leve para distinguir i→j de j→i
    const int mx = (x0 + x1) / 2 + (y1 - y0) / 8, my = (y0 + y1) / 2 - (x1 - x0) / 8;
    const uint8_t c = iRampa(w > 0 ? I_EXC : I_INH, t);
    g.drawLine(x0, y0, mx, my, c); g.drawLine(mx, my, x1, y1, c);
  }
  // autoexcitación como un anillo exterior
  for (int i = 0; i < 8; ++i) {
    int x, y; posNeurona(i, cx, cy, r, x, y);
    const float o = n.o[i];
    const int rad = 7 + (int)(9 * o);
    g.drawCircle(x, y, rad + 4, iNeur(i, 0.25f + 0.25f * fminf(1.f, fabsf(n.W[i][i]) / 7.f)));
    g.fillCircle(x, y, rad, iNeur(i, 0.25f + 0.75f * o));
    if (n.activas & (1 << i)) g.drawCircle(x, y, rad + 1, I_CREMA);
    if (n.cruces & (1 << i)) g.fillCircle(x, y, rad + 3, I_BLANCO);
    char s[2] = {(char)('1' + i), 0};
    g.setFont(&fonts::Font0); g.setTextDatum(lgfx::textdatum_t::middle_center); g.setTextColor(o > 0.55f ? I_FONDO : I_CREMA);
    g.drawString(s, x, y);
  }
  // centro: el carácter del temperamento y el estado
  g.setFont(&fonts::Font0);
  texto(g, n.caracterTemperamento(), 5, 228, I_GRIS);
  char s[32]; snprintf(s, sizeof s, "x%.2f", n.metabolismo); texto(g, s, 5, Y0 + 4, I_GRIS);
  const char* estadoRed = nullptr; uint8_t ce = I_GRIS;
  if (n.congelado) { estadoRed = "CONGELADO"; ce = I_TEAL; }
  else if (n.despierta > 0.f) { estadoRed = "DESPIERTA"; ce = I_MAGENTA; }
  else if (n.transicion < 1.f) { snprintf(s, sizeof s, "transición %d%%", (int)(n.transicion * 100)); estadoRed = s; ce = I_OCRE; }
  if (estadoRed) { const int w = anchoTexto(g, estadoRed); g.fillRect(cx - w / 2 - 3, cy - 6, w + 6, 13, I_FONDO); textoCentro(g, estadoRed, cx, cy - 4, ce); }
}

static inline void vistaEEG(Lienzo& g, const Estado& e) {
  const ganglio::Nucleo& n = *e.n;
  static const char* const ROL[8] = {"A1", "A2", "A3", "A4", "FM", "PLEG", "FILTRO", "Q"};
  const int x0 = 34, x1 = 224, y0 = Y0 + 3, alto = 24;
  const int puntos = n.eegCuenta;
  for (int i = 0; i < 8; ++i) {
    const int top = y0 + i * alto, bot = top + alto - 4;
    g.setFont(&fonts::Font0);
    texto(g, ROL[i], 3, top + 8, iNeur(i, 0.8f));
    g.drawFastHLine(x0, bot, x1 - x0, I_GRIS_OSC);
    // umbral del canto
    const int yu = bot - (int)((bot - top) * n.umbral);
    for (int x = x0; x < x1; x += 4) g.drawPixel(x, yu, I_GRIS_OSC);
    int px = -1, py = 0;
    for (int k = 0; k < puntos; ++k) {
      const int idx = (n.eegCabeza - puntos + k + ganglio::EEG) % ganglio::EEG;
      const float v = n.eeg[idx][i];
      const int x = x0 + (int)((x1 - x0) * (float)(k + ganglio::EEG - puntos) / (ganglio::EEG - 1));
      const int y = bot - (int)((bot - top) * v);
      if (px >= 0) g.drawLine(px, py, x, y, iNeur(i, v > n.umbral ? 1.f : 0.6f));
      px = x; py = y;
    }
    g.fillCircle(x1 + 2, bot - (int)((bot - top) * n.o[i]), 2, iNeur(i, 1.f));
  }
  g.setFont(&fonts::Font0);
  texto(g, "-9 s", x0, 230, I_GRIS);
  textoDer(g, "ahora", x1, 230, I_GRIS);
}

static inline void vistaCanto(Lienzo& g, const Estado& e) {
  const ganglio::Nucleo& n = *e.n;
  const int x0 = 34, x1 = 226, y0 = Y0 + 6, y1 = 224;
  const uint32_t ventana = 12000;     // 12 s
  // rango: dos octavas que contienen lo que canta la red (de la tónica ×2 a la tónica ×16·razón)
  const float lo = 12.f * log2f(n.tonicaHz * 1.8f / 440.f) + 69.f;
  const float hi = lo + 12.f * 3.4f;
  auto yDe = [&](float hz) { const float m = 12.f * log2f(hz / 440.f) + 69.f; return y1 - (int)((y1 - y0) * (m - lo) / (hi - lo)); };
  // rejilla: semitonos tenues, Do más marcado
  g.setFont(&fonts::Font0);
  for (int m = (int)ceilf(lo); m <= (int)hi; ++m) {
    const int y = y1 - (int)((y1 - y0) * (m - lo) / (hi - lo));
    const bool doo = (m % 12) == 0;
    for (int x = x0; x < x1; x += doo ? 2 : 6) g.drawPixel(x, y, doo ? I_GRIS : I_GRIS_OSC);
    if (doo) { char s[8]; snprintf(s, sizeof s, "Do%d", m / 12 - 2); texto(g, s, 4, y - 3, I_GRIS); }
  }
  // las alturas posibles: el acorde vivo del bordón ×2 y ×4 (no temperadas)
  for (int i = 0; i < 8; ++i) {
    const float hz = n.cantoHz[i];
    if (hz <= 0.f) continue;
    const int y = yDe(hz);
    if (y < y0 || y > y1) continue;
    g.drawFastHLine(x1 - 6, y, 10, iNeur(i, 0.7f));
  }
  // notas
  for (int k = 1; k <= N_NOTAS_VIS && k <= (int)e.nNotas; ++k) {
    const NotaVis& v = e.notas[(e.nNotas - k) % N_NOTAS_VIS];
    const uint32_t fin = v.t1 ? v.t1 : e.ahora;
    if (e.ahora - fin > ventana) continue;
    const int xa = x1 - (int)((x1 - x0) * (float)(e.ahora - v.t0) / ventana);
    const int xb = x1 - (int)((x1 - x0) * (float)(e.ahora - fin) / ventana);
    const int y = yDe(v.hz);
    if (y < y0 - 2 || y > y1 + 2) continue;
    const int grosor = 2 + (int)(4 * v.vel);
    g.fillRect(xa < x0 ? x0 : xa, y - grosor / 2, (xb - (xa < x0 ? x0 : xa)) + 1, grosor, iNeur(v.neurona, v.t1 ? 0.65f : 1.f));
    if (xa >= x0) g.fillRect(xa, y - grosor / 2 - 1, 2, grosor + 2, I_CREMA);
  }
  g.drawFastVLine(x1, y0, y1 - y0, I_GRIS_OSC);
  texto(g, "-12 s", x0, 230, I_GRIS); textoDer(g, "ahora", x1, 230, I_GRIS);
}

static inline void matriz(Lienzo& g, int x0, int y0, int celda, const float (*M)[8], float escala, const char* titulo, const char* sub) {
  g.setFont(&fonts::Font0);
  texto(g, titulo, x0, y0 - 20, I_OCRE);
  texto(g, sub, x0, y0 - 10, I_GRIS);
  for (int i = 0; i < 8; ++i) for (int j = 0; j < 8; ++j) {
    const float v = M[i][j] / escala;
    const uint8_t c = v >= 0 ? iRampa(I_EXC, fminf(1.f, v)) : iRampa(I_INH, fminf(1.f, -v));
    g.fillRect(x0 + j * celda, y0 + i * celda, celda - 1, celda - 1, c);
  }
  for (int i = 0; i < 8; ++i) {
    g.fillRect(x0 - 5, y0 + i * celda + celda / 2 - 1, 3, 3, iNeur(i, 1.f));
    g.fillRect(x0 + i * celda + celda / 2 - 1, y0 + 8 * celda + 1, 3, 3, iNeur(i, 1.f));
  }
}

static inline void vistaHabito(Lienzo& g, const Estado& e) {
  const ganglio::Nucleo& n = *e.n;
  static float WD[8][8];
  float maxD = 0.3f;
  for (int i = 0; i < 8; ++i) for (int j = 0; j < 8; ++j) { WD[i][j] = n.W[i][j] + n.D[i][j]; maxD = fmaxf(maxD, fabsf(n.D[i][j])); }
  matriz(g, 12, Y0 + 26, 11, WD, 7.f, "RED  W + D", "col. a fila");
  char s[40]; snprintf(s, sizeof s, "escala ±%.1f", maxD);
  matriz(g, 120, Y0 + 26, 11, n.D, maxD, "HÁBITO  D", s);
  matriz(g, 12, 176, 7, n.L, 0.8f, "LECTURA  L", "");
  g.setFont(&fonts::Font0);
  snprintf(s, sizeof s, "plasticidad %d%%", (int)(n.plasticidad * 100 + 0.5f)); texto(g, s, 80, 172, I_GRIS);
  snprintf(s, sizeof s, "hábito %.2f", n.habito()); texto(g, s, 80, 186, I_CREMA);
  texto(g, n.plasticidad > 0.f ? "aprendiendo" : "conserva", 80, 200, n.plasticidad > 0.f ? I_MAGENTA : I_GRIS);
  texto(g, "O olvida · G guarda", 80, 216, I_GRIS);
}

static inline void barrasDePrueba(Lienzo& g) {
  static const uint8_t B[8] = {I_BLANCO, I_OCRE, I_TEAL, I_VERDE, I_MAGENTA, I_ROJO, I_NEUR + 16 * 5 + 15, I_FONDO};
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
    case V_EEG: vistaEEG(g, e); break;
    case V_CANTO: vistaCanto(g, e); break;
    case V_HABITO: vistaHabito(g, e); break;
    default: vistaRed(g, e);
  }
  columnaDerecha(g, e, 232);
}

}  // namespace gcard
