// Texto.hpp — ESPECTROS para Cardputer · colores, paleta base y texto con tildes sobre LovyanGFX/M5GFX
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Solo usa la API de LGFX_Sprite: dibuja igual en el Cardputer y en el computador (vista previa).
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Midi.hpp"

namespace comun {

using Lienzo = lgfx::LGFX_Sprite;

// ============================================================================ color
static inline uint32_t rgb(uint32_t hex) { return hex; }
static const uint32_t C_FONDO = 0x0F0B0A, C_PANEL = 0x1D1613, C_CREMA = 0xF2E6D3, C_OCRE = 0xD9A441,
                      C_OCRE_OSC = 0x6E5220, C_TEAL = 0x3FB8AF, C_MAGENTA = 0xC2477A, C_GRIS = 0x7A6D63,
                      C_GRIS_OSC = 0x3A302B, C_BLANCO = 0xFFFFFF, C_ROJO = 0xE5484D, C_VERDE = 0x7CC46B;

static inline uint32_t mezclar(uint32_t a, uint32_t b, float t) {
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  const int ra = (a >> 16) & 255, ga = (a >> 8) & 255, ba = a & 255, rb = (b >> 16) & 255, gb = (b >> 8) & 255, bb = b & 255;
  return ((uint32_t)(ra + (rb - ra) * t) << 16) | ((uint32_t)(ga + (gb - ga) * t) << 8) | (uint32_t)(ba + (bb - ba) * t);
}

// índices fijos de la paleta de 8 bits (TERM512); cada instrumento usa del 16 en adelante
enum : uint8_t { I_FONDO = 0, I_PANEL, I_CREMA, I_OCRE, I_OCRE_OSC, I_TEAL, I_MAGENTA, I_GRIS, I_GRIS_OSC, I_BLANCO, I_ROJO, I_VERDE };
static inline uint8_t iRampa(uint8_t base, float t) { int l = (int)(t * 15.f + 0.5f); l = l < 0 ? 0 : (l > 15 ? 15 : l); return (uint8_t)(base + l); }
static inline void paletaBase(Lienzo& g) {
  auto put = [&](int i, uint32_t c) { g.setPaletteColor(i, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c); };
  for (int i = 0; i < 256; ++i) put(i, C_FONDO);
  put(I_PANEL, C_PANEL); put(I_CREMA, C_CREMA); put(I_OCRE, C_OCRE); put(I_OCRE_OSC, C_OCRE_OSC);
  put(I_TEAL, C_TEAL); put(I_MAGENTA, C_MAGENTA); put(I_GRIS, C_GRIS); put(I_GRIS_OSC, C_GRIS_OSC); put(I_BLANCO, C_BLANCO);
  put(I_ROJO, C_ROJO); put(I_VERDE, C_VERDE);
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
    if (d == D_PUNTO_MEDIO) {          // punto medio
      const int cy = y + (m.xTop + m.capBot) / 2;
      if (fh > 18) g.fillCircle(cx + w / 2, cy, 2, color); else g.fillRect(cx + w / 2 - 1, cy - 1, 2, 2, color);
    } else if (d == D_GRADO) {        // °: un círculo pequeño arriba
      const int r = fh > 30 ? 4 : (fh > 18 ? 3 : 1);
      g.drawCircle(cx + w / 2, y + m.capTop + r, r, color);
      if (fh > 30) g.drawCircle(cx + w / 2, y + m.capTop + r, r - 1, color);
    } else if (d == D_MAS_MENOS) {   // ±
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

}  // namespace comun
