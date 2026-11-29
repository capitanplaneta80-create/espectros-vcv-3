// Midi.hpp — ESPECTROS para Cardputer · MIDI y nombres, compartido por todos los instrumentos
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Sin dependencias de plataforma: se prueba en el computador (test/cardputer_test.cpp).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace comun {

// ============================================================================ alturas
// de Hz a nota MIDI más cercana + desvío en cents (para el pitch bend)
static inline void hzAMidi(float hz, int& nota, float& cents) {
  const float m = 69.f + 12.f * log2f(hz / 440.f);
  nota = (int)floorf(m + 0.5f);
  nota = nota < 0 ? 0 : (nota > 127 ? 127 : nota);
  cents = (m - nota) * 100.f;
}

static const char* const NOTA[12] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
// "La1 +14c" (Do central = Do3, como MIDI 60 en la convención latina)
static inline void nombreAltura(float hz, char* s, int tam) {
  int nota; float cents; hzAMidi(hz, nota, cents);
  const int c = (int)floorf(cents + 0.5f);
  if (c == 0) snprintf(s, tam, "%s%d", NOTA[nota % 12], nota / 12 - 2);
  else snprintf(s, tam, "%s%d %+dc", NOTA[nota % 12], nota / 12 - 2, c);
}

// ============================================================================ salida
// La salida se escribe en un búfer de bytes que el adaptador manda al UART de una sola vez.
struct Bytes {
  uint8_t b[256]; int n = 0;   // preparar 8 canales ocupa 184
  void p(uint8_t x) { if (n < (int)sizeof b) b[n++] = x; }
  void p3(uint8_t a, uint8_t c, uint8_t d) { p(a); p(c); p(d); }
  void limpiar() { n = 0; }
};

// el k-ésimo canal (0–15) desde la base (1–16), saltando el 10 (percusión en General MIDI)
static inline int canalSinPercusion(int base1, int k) {
  int c = base1 - 1, j = -1;
  for (int paso = 0; paso < 16; ++paso, c = (c + 1) & 15) {
    if (c == 9) continue;
    if (++j == k) return c;
  }
  return base1 - 1;
}

// el valor de 14 bits del pitch bend para un desvío en cents con un rango de ±r semitonos
static inline int valorBend(float cents, int rango) {
  const float x = cents / (100.f * (float)rango);
  int v = (int)floorf(8192.f + x * 8192.f + 0.5f);
  return v < 0 ? 0 : (v > 16383 ? 16383 : v);
}

// RPN 0 (rango de pitch bend), programa y bend al centro en un canal
static inline void prepararCanal(Bytes& o, uint8_t c, int rango, int programa) {
  o.p3(0xB0 | c, 101, 0); o.p3(0xB0 | c, 100, 0); o.p3(0xB0 | c, 6, (uint8_t)rango); o.p3(0xB0 | c, 38, 0);
  o.p3(0xB0 | c, 101, 127); o.p3(0xB0 | c, 100, 127);
  o.p(0xC0 | c); o.p((uint8_t)(programa & 127));
  o.p3(0xE0 | c, 0x00, 0x40);
}

enum SalidaMidi : uint8_t { MS_NO = 0, MS_UNICO, MS_OCHO, MS_SEMI, N_MS };
static const char* const NOMBRE_MS[N_MS] = {"APAGADA", "UN CANAL", "8 CANALES", "SEMITONOS"};

// ============================================================================ entrada
// lectura con running status; ignora SysEx y el tiempo real salvo el reloj
struct Mensaje { uint8_t tipo, canal, d1, d2; };   // tipo = nibble alto (0x80, 0x90, 0xB0, 0xC0, 0xE0) o 0xF8
class LectorMidi {
 public:
  bool byte(uint8_t b, Mensaje& m) {
    if (b >= 0xF8) { if (b == 0xF8) { m.tipo = 0xF8; m.canal = 0; m.d1 = m.d2 = 0; return true; } return false; }
    if (b >= 0xF0) { estado_ = 0; sysex_ = (b == 0xF0); return false; }
    if (b & 0x80) { estado_ = b; n_ = 0; sysex_ = false; return false; }
    if (sysex_ || !estado_) return false;
    d_[n_++] = b;
    const uint8_t t = estado_ & 0xF0;
    const int necesita = (t == 0xC0 || t == 0xD0) ? 1 : 2;
    if (n_ < necesita) return false;
    n_ = 0;
    m.tipo = t; m.canal = estado_ & 15; m.d1 = d_[0]; m.d2 = necesita == 2 ? d_[1] : 0;
    if (t == 0x90 && m.d2 == 0) m.tipo = 0x80;   // Note On con velocidad 0 = Note Off
    return true;
  }
 private:
  uint8_t estado_ = 0, d_[2] = {}; int n_ = 0; bool sysex_ = false;
};

// ============================================================================ nombres compartidos
static const char* const NOMBRE_CTRL[2] = {"ILI9341", "ST7789"};
static const char* const NOMBRE_MHZ[3] = {"20 MHz", "27 MHz", "40 MHz"};
static const uint32_t VALOR_MHZ[3] = {20000000u, 27000000u, 40000000u};
static const char* const NOMBRE_PINES[2] = {"TX G1 · RX G2", "TX G2 · RX G1"};

// Instrumentos General MIDI (los del SAM2695); nombres cortos en español
static const char* const GM[128] = {
  "Piano de cola", "Piano brillante", "Piano eléctrico", "Piano honky-tonk", "Rhodes", "Piano FM", "Clave", "Clavinet",
  "Celesta", "Glockenspiel", "Caja de música", "Vibráfono", "Marimba", "Xilófono", "Campanas tubulares", "Dulcémele",
  "Órgano drawbar", "Órgano percusivo", "Órgano rock", "Órgano de iglesia", "Armonio", "Acordeón", "Armónica", "Bandoneón",
  "Guitarra nylon", "Guitarra acero", "Guitarra jazz", "Guitarra limpia", "Guitarra apagada", "Guitarra saturada",
  "Guitarra distorsión", "Armónicos guitarra", "Bajo acústico", "Bajo dedos", "Bajo púa", "Bajo sin trastes",
  "Bajo slap 1", "Bajo slap 2", "Bajo synth 1", "Bajo synth 2", "Violín", "Viola", "Violonchelo", "Contrabajo",
  "Cuerdas trémolo", "Cuerdas pizzicato", "Arpa", "Timbales", "Cuerdas 1", "Cuerdas 2", "Cuerdas synth 1",
  "Cuerdas synth 2", "Coro aah", "Voz ooh", "Voz synth", "Golpe orquesta", "Trompeta", "Trombón", "Tuba",
  "Trompeta sordina", "Corno francés", "Metales", "Metales synth 1", "Metales synth 2", "Saxo soprano", "Saxo alto",
  "Saxo tenor", "Saxo barítono", "Oboe", "Corno inglés", "Fagot", "Clarinete", "Flautín", "Flauta", "Flauta dulce",
  "Flauta de pan", "Botella soplada", "Shakuhachi", "Silbido", "Ocarina", "Lead cuadrada", "Lead sierra",
  "Lead calíope", "Lead chiff", "Lead charango", "Lead voz", "Lead quintas", "Lead bajo", "Pad new age", "Pad cálido",
  "Pad polysynth", "Pad coro", "Pad arco", "Pad metálico", "Pad halo", "Pad barrido", "FX lluvia", "FX banda sonora",
  "FX cristal", "FX atmósfera", "FX brillo", "FX duendes", "FX ecos", "FX ciencia ficción", "Sitar", "Banjo",
  "Shamisen", "Koto", "Kalimba", "Gaita", "Violín folk", "Shehnai", "Campanita", "Agogó", "Tambor metálico",
  "Caja china", "Taiko", "Tom melódico", "Tambor synth", "Platillo al revés", "Traste de guitarra", "Respiración",
  "Mar", "Pájaro", "Teléfono", "Helicóptero", "Aplausos", "Disparo"};

// ============================================================================ texto con tildes
// Las fuentes de la pantalla son ASCII: cada letra con tilde se dibuja como su letra base más el diacrítico.
enum Diacritico : uint8_t { D_NADA = 0, D_AGUDO, D_TILDE, D_DIERESIS, D_MAS_MENOS = 0x10, D_PUNTO_MEDIO = 0x11 };
static inline const char* siguienteLetra(const char* s, char& base, Diacritico& d) {
  d = D_NADA;
  const uint8_t c = (uint8_t)*s;
  if (c < 0x80) { base = (char)c; return s + 1; }
  uint32_t cp = 0; int n = 0;
  if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 1; }
  else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 2; }
  else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 3; }
  ++s;
  for (int k = 0; k < n && *s; ++k, ++s) cp = (cp << 6) | ((uint8_t)*s & 0x3F);
  switch (cp) {
    case 0xE1: base = 'a'; d = D_AGUDO; break;  case 0xC1: base = 'A'; d = D_AGUDO; break;
    case 0xE9: base = 'e'; d = D_AGUDO; break;  case 0xC9: base = 'E'; d = D_AGUDO; break;
    case 0xED: base = 'i'; d = D_AGUDO; break;  case 0xCD: base = 'I'; d = D_AGUDO; break;
    case 0xF3: base = 'o'; d = D_AGUDO; break;  case 0xD3: base = 'O'; d = D_AGUDO; break;
    case 0xFA: base = 'u'; d = D_AGUDO; break;  case 0xDA: base = 'U'; d = D_AGUDO; break;
    case 0xF1: base = 'n'; d = D_TILDE; break;  case 0xD1: base = 'N'; d = D_TILDE; break;
    case 0xFC: base = 'u'; d = D_DIERESIS; break; case 0xDC: base = 'U'; d = D_DIERESIS; break;
    case 0xB7: base = '.'; d = D_PUNTO_MEDIO; break;
    case 0xB1: base = '~'; d = D_MAS_MENOS; break;
    case 0x2013: case 0x2014: base = '-'; break;
    case 0x2192: base = '>'; break;                      // →
    case 0xB5: base = 'u'; break;                        // µ
    case 0xD7: base = 'x'; break;
    case 0x3B1: base = 'a'; break;                       // α (se escribe a)
    case 0x3B2: base = 'b'; break;
    case 0x3B3: base = 'g'; break;
    case 0x3B4: base = 'd'; break;
    default: base = '?';
  }
  return s;
}

}  // namespace comun
