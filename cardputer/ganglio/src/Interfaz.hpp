// Interfaz.hpp — GANGLIO para Cardputer · modelo de parámetros y MIDI (sin dependencias de plataforma)
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Todo lo que aquí vive se prueba en el computador (test/cardputer_test.cpp): la tabla de parámetros, cómo cada
// valor se vuelve un parámetro del núcleo, y el MIDI (codificar el canto con pitch bend microtonal y leer lo que
// entra). El adaptador de main.cpp solo conecta esto con el teclado, las pantallas y el UART.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ganglio/Nucleo.hpp"

namespace gcard {

using ganglio::N;

// ============================================================================ parámetros
enum Grupo : uint8_t { G_RED = 0, G_SONIDO, G_CAPAS, G_MIDI, G_PANTALLA, N_GRUPOS };
static const char* const NOMBRE_GRUPO[N_GRUPOS] = {"RED", "SONIDO", "CAPAS", "MIDI", "PANTALLA"};

enum Tipo : uint8_t { T_NUM, T_LISTA, T_BOOL, T_ACCION };

enum Param : uint8_t {
  // RED
  P_TEMP, P_METAB, P_INTENS, P_RUIDO, P_CONGELAR,
  // SONIDO
  P_TONICA, P_ACORDE, P_FILTRO, P_TIMBRE, P_BORDON, P_CANTA, P_NIVEL, P_PARLANTE,
  // CAPAS
  P_UMBRAL, P_MEZCLA, P_SENSIB, P_ESCUCHA, P_PLAST,
  // MIDI
  P_MSAL, P_MCANAL, P_MBEND, P_MINSTR, P_MENT, P_MPINES, P_MPRUEBA,
  // PANTALLA
  P_VISTA, P_CTRL, P_INV, P_MHZ, P_LUZ, P_PRUEBA,
  N_PARAMS
};

enum SalidaMidi : uint8_t { MS_NO = 0, MS_UNICO, MS_OCHO, MS_SEMI, N_MS };
static const char* const NOMBRE_MS[N_MS] = {"APAGADA", "UN CANAL", "8 CANALES", "SEMITONOS"};
static const char* const DESC_MS[N_MS] = {
  "no envía notas", "bend antes de cada nota", "un canal por neurona", "sin bend: redondeadas"};

enum Vista : uint8_t { V_RED = 0, V_EEG, V_CANTO, V_HABITO, N_VISTAS };
static const char* const NOMBRE_VISTA[N_VISTAS] = {"RED", "EEG", "CANTO", "HÁBITO"};
static const char* const DESC_VISTA[N_VISTAS] = {
  "las 8 neuronas y sus sinapsis", "ocho trazas, ~9 s de historia", "partitura microtonal del canto",
  "lo aprendido: W + D y la lectura"};

static const char* const NOMBRE_RUIDO[4] = {"NADA", "POCO", "MEDIO", "MUCHO"};
static const float VALOR_RUIDO[4] = {0.f, 0.5f, 1.5f, 3.f};
static const char* const NOMBRE_CTRL[2] = {"ILI9341", "ST7789"};
static const char* const NOMBRE_MHZ[3] = {"20 MHz", "27 MHz", "40 MHz"};
static const uint32_t VALOR_MHZ[3] = {20000000u, 27000000u, 40000000u};
static const char* const NOMBRE_PINES[2] = {"TX G1 · RX G2", "TX G2 · RX G1"};

struct Def {
  Grupo grupo; Tipo tipo; const char* nombre; float min, max, paso, def;
  bool reinicia;   // el cambio se aplica al reiniciar (controlador de la pantalla)
};

static const Def DEFS[N_PARAMS] = {
  {G_RED, T_LISTA, "TEMPERAMENTO", 0, 7, 1, 0, false},
  {G_RED, T_NUM, "METABOLISMO", -3, 3, 0.25f, 0, false},
  {G_RED, T_NUM, "INTENSIDAD", 0.25f, 1.5f, 0.05f, 1, false},
  {G_RED, T_LISTA, "RUIDO", 0, 3, 1, 1, false},
  {G_RED, T_BOOL, "CONGELAR", 0, 1, 1, 0, false},

  {G_SONIDO, T_NUM, "TÓNICA", -24, 24, 0.5f, 0, false},          // semitonos respecto a La 55 Hz, en cuartos de tono
  {G_SONIDO, T_LISTA, "ACORDE", 0, ganglio::N_ACORDES - 1, 1, 0, false},
  {G_SONIDO, T_LISTA, "FILTRO", 0, ganglio::N_FILTROS - 1, 1, 0, false},
  {G_SONIDO, T_LISTA, "TIMBRE", 0, ganglio::N_TIMBRES - 1, 1, ganglio::CAMPANA, false},
  {G_SONIDO, T_BOOL, "BORDÓN", 0, 1, 1, 1, false},
  {G_SONIDO, T_BOOL, "CANTA", 0, 1, 1, 1, false},
  {G_SONIDO, T_NUM, "NIVEL", 0, 1.5f, 0.05f, 1, false},
  {G_SONIDO, T_NUM, "PARLANTE", 0, 10, 1, 6, false},

  {G_CAPAS, T_NUM, "UMBRAL", 0.5f, 0.9f, 0.02f, 0.6f, false},
  {G_CAPAS, T_NUM, "LECTURA", 0, 1, 0.05f, 0, false},
  {G_CAPAS, T_NUM, "SENTIDOS", 0, 2, 0.1f, 1, false},
  {G_CAPAS, T_BOOL, "ESCUCHA", 0, 1, 1, 1, false},
  {G_CAPAS, T_NUM, "PLASTICIDAD", 0, 1, 0.05f, 0, false},

  {G_MIDI, T_LISTA, "SALIDA MIDI", 0, N_MS - 1, 1, MS_OCHO, false},
  {G_MIDI, T_NUM, "CANAL", 1, 16, 1, 1, false},
  {G_MIDI, T_NUM, "RANGO BEND", 1, 24, 1, 2, false},
  {G_MIDI, T_NUM, "INSTRUMENTO", 0, 127, 1, 11, false},          // 12 · Vibráfono (GM)
  {G_MIDI, T_BOOL, "ENTRADA MIDI", 0, 1, 1, 1, false},
  {G_MIDI, T_LISTA, "PINES GROVE", 0, 1, 1, 0, false},
  {G_MIDI, T_ACCION, "PROBAR MIDI", 0, 0, 0, 0, false},

  {G_PANTALLA, T_LISTA, "VISTA", 0, N_VISTAS - 1, 1, V_RED, false},
  {G_PANTALLA, T_LISTA, "CONTROLADOR", 0, 1, 1, 0, true},
  {G_PANTALLA, T_BOOL, "INVERTIR", 0, 1, 1, 0, false},
  {G_PANTALLA, T_LISTA, "VELOCIDAD SPI", 0, 2, 1, 0, true},
  {G_PANTALLA, T_NUM, "LUZ", 1, 10, 1, 7, false},
  {G_PANTALLA, T_ACCION, "PROBAR PANTALLA", 0, 0, 0, 0, false},
};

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

// canales de la salida de 8 canales: desde la base, saltando el 10 (percusión en General MIDI)
static inline int canalDeNeurona(int base1, int neurona) {
  int c = base1 - 1, k = -1;                   // c en 0–15
  for (int paso = 0; paso < 16; ++paso, c = (c + 1) & 15) {
    if (c == 9) continue;
    if (++k == neurona) return c;
  }
  return base1 - 1;
}

// ---------------------------------------------------------------------------- estado de la interfaz
struct Ajustes {
  float v[N_PARAMS];
  void deFabrica() { for (int i = 0; i < N_PARAMS; ++i) v[i] = DEFS[i].def; }
  int entero(Param p) const { return (int)floorf(v[p] + 0.5f); }
  bool si(Param p) const { return v[p] > 0.5f; }
  // un paso en una dirección; devuelve si cambió
  bool mover(Param p, int dir, int multiplicador = 1) {
    const Def& d = DEFS[p];
    if (d.tipo == T_ACCION) return false;
    float x = v[p];
    if (d.tipo == T_BOOL) x = dir > 0 ? 1.f : 0.f;
    else if (d.tipo == T_LISTA) {                                        // las listas dan la vuelta
      const int n = (int)(d.max - d.min) + 1;
      int k = (int)floorf(x - d.min + 0.5f) + dir;
      k = ((k % n) + n) % n; x = d.min + k;
    } else {
      x += dir * d.paso * multiplicador;
      x = x < d.min ? d.min : (x > d.max ? d.max : x);
      x = roundf(x / d.paso) * d.paso;                                  // sin deriva de coma flotante
    }
    const bool cambio = fabsf(x - v[p]) > 1e-6f;
    v[p] = x; return cambio;
  }
  void sanear() {
    for (int i = 0; i < N_PARAMS; ++i) {
      const Def& d = DEFS[i];
      if (!(v[i] == v[i]) || v[i] < d.min || v[i] > d.max) v[i] = d.def;
    }
  }
};

static inline float tonicaHz(float semitonos) { return 55.f * exp2f(semitonos / 12.f); }
static inline float metabolismo(float log2x) { return exp2f(log2x); }

// del ajuste a los parámetros del núcleo (asignaciones simples: seguras desde el hilo de la interfaz)
static inline void aplicar(const Ajustes& a, ganglio::Nucleo& n) {
  n.temperamento = a.entero(P_TEMP);
  n.metabolismo = metabolismo(a.v[P_METAB]);
  n.intensidad = a.v[P_INTENS];
  n.ruido = VALOR_RUIDO[a.entero(P_RUIDO) & 3];
  n.congelado = a.si(P_CONGELAR);
  n.tonicaHz = tonicaHz(a.v[P_TONICA]);
  n.acorde = a.entero(P_ACORDE);
  n.filtro = a.entero(P_FILTRO);
  n.timbre = a.entero(P_TIMBRE);
  n.bordon = a.si(P_BORDON);
  n.canta = a.si(P_CANTA);
  n.nivel = a.v[P_NIVEL];
  n.umbral = a.v[P_UMBRAL];
  n.mezcla = a.v[P_MEZCLA];
  n.sensibilidad = a.v[P_SENSIB];
  n.escucha = a.si(P_ESCUCHA);
  n.plasticidad = a.v[P_PLAST];
}

// ---------------------------------------------------------------------------- nombres de altura
static const char* const NOTA[12] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
// "La1 +14c" a partir de Hz (octava a la francesa/latina: Do central = Do3 como en MIDI 60 = Do3)
static inline void nombreAltura(float hz, char* s, int tam) {
  int nota; float cents; ganglio::hzAMidi(hz, nota, cents);
  const int c = (int)floorf(cents + 0.5f);
  if (c == 0) snprintf(s, tam, "%s%d", NOTA[nota % 12], nota / 12 - 2);
  else snprintf(s, tam, "%s%d %+dc", NOTA[nota % 12], nota / 12 - 2, c);
}

// texto del valor de un parámetro (UTF-8; quien dibuja resuelve las tildes) y una línea de descripción
static inline void textoValor(const Ajustes& a, Param p, char* val, int tv, char* desc, int td) {
  const float x = a.v[p];
  desc[0] = 0;
  switch (p) {
    case P_TEMP: {
      const int k = a.entero(P_TEMP);
      snprintf(val, tv, "%s", ganglio::TEMPERAMENTOS[k].nombre);
      snprintf(desc, td, "%d · %s", k + 1, ganglio::TEMPERAMENTOS[k].caracter);
      break;
    }
    case P_METAB: snprintf(val, tv, "x%.2f", metabolismo(x)); snprintf(desc, td, "escala el tiempo de la red"); break;
    case P_INTENS: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "cuánto mueve al sonido"); break;
    case P_RUIDO: snprintf(val, tv, "%s", NOMBRE_RUIDO[a.entero(P_RUIDO) & 3]); snprintf(desc, td, "ruido sináptico"); break;
    case P_TONICA: {
      const float hz = tonicaHz(x);
      char n[16]; nombreAltura(hz, n, sizeof n);
      snprintf(val, tv, "%.1f Hz", hz); snprintf(desc, td, "%s · cuartos de tono", n);
      break;
    }
    case P_ACORDE: snprintf(val, tv, "%s", ganglio::NOMBRE_ACORDE[a.entero(P_ACORDE)]); snprintf(desc, td, "razones del bordón"); break;
    case P_FILTRO: {
      static const char* const d[3] = {"paso bajo", "paso banda", "bajo + banda"};
      snprintf(val, tv, "%s", ganglio::NOMBRE_FILTRO[a.entero(P_FILTRO)]); snprintf(desc, td, "%s", d[a.entero(P_FILTRO)]);
      break;
    }
    case P_TIMBRE: snprintf(val, tv, "%s", ganglio::NOMBRE_TIMBRE[a.entero(P_TIMBRE)]); snprintf(desc, td, "voz del canto y del MIDI"); break;
    case P_BORDON: snprintf(val, tv, "%s", a.si(p) ? "SUENA" : "CALLADO"); break;
    case P_CANTA: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "la voz interna lo toca"); break;
    case P_NIVEL: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "volumen del núcleo"); break;
    case P_PARLANTE: snprintf(val, tv, "%d", a.entero(p)); snprintf(desc, td, a.entero(p) == 0 ? "mudo: solo MIDI" : "volumen del Cardputer"); break;
    case P_UMBRAL: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "aquí empieza a cantar"); break;
    case P_MEZCLA: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x < 0.01f ? "una neurona, un parámetro" : "combinaciones de las 8"); break;
    case P_SENSIB: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "nivel, brillo y ataques"); break;
    case P_ESCUCHA: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "el sonido vuelve al cerebro"); break;
    case P_PLAST: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x < 0.01f ? "conserva el hábito" : "aprende (regla de Hebb)"); break;
    case P_MSAL: snprintf(val, tv, "%s", NOMBRE_MS[a.entero(p)]); snprintf(desc, td, "%s", DESC_MS[a.entero(p)]); break;
    case P_MCANAL: {
      const int c = a.entero(p);
      snprintf(val, tv, "%d", c);
      if (a.entero(P_MSAL) == MS_OCHO) snprintf(desc, td, "del %d al %d, sin el 10", c, canalDeNeurona(c, 7) + 1);
      else snprintf(desc, td, "canal de salida");
      break;
    }
    case P_MBEND: snprintf(val, tv, "±%d", a.entero(p)); snprintf(desc, td, "igual en el sintetizador"); break;
    case P_MINSTR: snprintf(val, tv, "%s", GM[a.entero(p) & 127]); snprintf(desc, td, "General MIDI %d", a.entero(p) + 1); break;
    case P_MENT: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "Unit en modo BYPASS"); break;
    case P_MPINES: snprintf(val, tv, "%s", NOMBRE_PINES[a.entero(p)]); snprintf(desc, td, "si no suena, cámbialo"); break;
    case P_MPRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "acorde por la Unit MIDI"); break;
    case P_VISTA: snprintf(val, tv, "%s", NOMBRE_VISTA[a.entero(p)]); snprintf(desc, td, "%s", DESC_VISTA[a.entero(p)]); break;
    case P_CTRL: snprintf(val, tv, "%s", NOMBRE_CTRL[a.entero(p)]); snprintf(desc, td, "chip de la TERM512"); break;
    case P_INV: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "colores en negativo?"); break;
    case P_MHZ: snprintf(val, tv, "%s", NOMBRE_MHZ[a.entero(p)]); snprintf(desc, td, "baja si la imagen sale rota"); break;
    case P_LUZ: snprintf(val, tv, "%d", a.entero(p)); snprintf(desc, td, "brillo de esta pantalla"); break;
    case P_PRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "barras de color"); break;
    default: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO");
  }
}

// lista de parámetros de un grupo
static inline int paramsDe(Grupo g, Param* lista) {
  int n = 0;
  for (int i = 0; i < N_PARAMS; ++i) if (DEFS[i].grupo == g) lista[n++] = (Param)i;
  return n;
}

// ============================================================================ MIDI
// La salida se escribe en un búfer de bytes que el adaptador manda al UART de una sola vez.
struct Bytes {
  uint8_t b[256]; int n = 0;   // preparar 8 canales ocupa 184
  void p(uint8_t x) { if (n < (int)sizeof b) b[n++] = x; }
  void p3(uint8_t a, uint8_t c, uint8_t d) { p(a); p(c); p(d); }
  void limpiar() { n = 0; }
};

// el valor de 14 bits del pitch bend para un desvío en cents con un rango de ±r semitonos
static inline int valorBend(float cents, int rango) {
  const float x = cents / (100.f * (float)rango);
  int v = (int)floorf(8192.f + x * 8192.f + 0.5f);
  return v < 0 ? 0 : (v > 16383 ? 16383 : v);
}

class SalidaCanto {
 public:
  int modo = MS_OCHO, base = 1, rango = 2, programa = 11;

  // RPN 0 (rango de pitch bend), programa y bend al centro en los canales que se usan
  void preparar(Bytes& o) const {
    int ch[N]; const int n = canales(ch);
    for (int k = 0; k < n; ++k) {
      const uint8_t c = (uint8_t)ch[k];
      o.p3(0xB0 | c, 101, 0); o.p3(0xB0 | c, 100, 0); o.p3(0xB0 | c, 6, (uint8_t)rango); o.p3(0xB0 | c, 38, 0);
      o.p3(0xB0 | c, 101, 127); o.p3(0xB0 | c, 100, 127);
      o.p(0xC0 | c); o.p((uint8_t)(programa & 127));
      o.p3(0xE0 | c, 0x00, 0x40);
    }
  }
  // apagar todo lo que esté sonando (y All Notes Off por si acaso)
  void panico(Bytes& o) {
    for (int i = 0; i < N; ++i) if (sonando_[i] >= 0) { o.p3(0x80 | canal_[i], (uint8_t)sonando_[i], 0); sonando_[i] = -1; }
    int ch[N]; const int n = canales(ch);
    for (int k = 0; k < n; ++k) o.p3(0xB0 | ch[k], 123, 0);
  }
  // un evento del canto → bytes
  void evento(const ganglio::Evento& e, Bytes& o) {
    if (modo == MS_NO) return;
    const int i = e.neurona & 7;
    if (!e.on) {
      if (sonando_[i] >= 0) { o.p3(0x80 | canal_[i], (uint8_t)sonando_[i], 0); sonando_[i] = -1; }
      return;
    }
    int nota; float cents; ganglio::hzAMidi(e.hz, nota, cents);
    const uint8_t c = (uint8_t)(modo == MS_OCHO ? canalDeNeurona(base, i) : ((base - 1) & 15));
    if (sonando_[i] >= 0) o.p3(0x80 | canal_[i], (uint8_t)sonando_[i], 0);   // la misma neurona no se superpone
    if (modo != MS_SEMI) { const int v = valorBend(cents, rango); o.p3(0xE0 | c, (uint8_t)(v & 127), (uint8_t)(v >> 7)); }
    int vel = (int)floorf(e.vel * 127.f + 0.5f); vel = vel < 1 ? 1 : (vel > 127 ? 127 : vel);
    o.p3(0x90 | c, (uint8_t)nota, (uint8_t)vel);
    sonando_[i] = nota; canal_[i] = c; ultimaNota = nota; ultimosCents = cents;
  }
  int sonando(int i) const { return sonando_[i]; }
  int ultimaNota = -1; float ultimosCents = 0.f;

 private:
  int sonando_[N] = {-1, -1, -1, -1, -1, -1, -1, -1};
  uint8_t canal_[N] = {};
  int canales(int* ch) const {
    if (modo == MS_OCHO) { for (int i = 0; i < N; ++i) ch[i] = canalDeNeurona(base, i); return N; }
    ch[0] = (base - 1) & 15; return 1;
  }
};

// lectura de MIDI con running status; ignora SysEx y mensajes de tiempo real salvo el reloj
struct Mensaje { uint8_t tipo, canal, d1, d2; };   // tipo = nibble alto (0x80, 0x90, 0xB0, 0xC0, 0xE0) o 0xF8
class LectorMidi {
 public:
  // devuelve true si completó un mensaje
  bool byte(uint8_t b, Mensaje& m) {
    if (b >= 0xF8) { if (b == 0xF8) { m.tipo = 0xF8; m.canal = 0; m.d1 = m.d2 = 0; return true; } return false; }
    if (b >= 0xF0) { estado_ = 0; sysex_ = (b == 0xF0); return false; }   // sistema común: cancela running status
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

// qué hace cada CC que entra (un mapa fijo, impreso en la guía)
struct MapaCC { uint8_t cc; Param p; };
static const MapaCC MAPA_CC[] = {
  {1, P_METAB}, {7, P_NIVEL}, {71, P_UMBRAL}, {74, P_MEZCLA}, {75, P_PLAST}, {76, P_SENSIB}, {77, P_INTENS}, {78, P_TONICA},
};
static const int N_MAPA_CC = sizeof(MAPA_CC) / sizeof(MAPA_CC[0]);
// lleva un CC 0–127 al rango del parámetro, cuantizado a su paso
static inline float ccAValor(Param p, uint8_t v) {
  const Def& d = DEFS[p];
  float x = d.min + (d.max - d.min) * (v / 127.f);
  if (d.paso > 0) x = roundf(x / d.paso) * d.paso;
  return x < d.min ? d.min : (x > d.max ? d.max : x);
}

// ============================================================================ texto con tildes
// Las fuentes de la pantalla son ASCII. Cada letra con tilde se dibuja como su letra base más el diacrítico.
enum Diacritico : uint8_t { D_NADA = 0, D_AGUDO, D_TILDE, D_DIERESIS };
// lee un código de un UTF-8; devuelve la letra ASCII a dibujar y su diacrítico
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
    case 0xB7: base = '.'; break;                      // punto medio
    case 0xB1: base = '~'; break;                      // ± se dibuja aparte
    case 0x2013: case 0x2014: base = '-'; break;
    case 0xD7: base = 'x'; break;
    default: base = '?';
  }
  if (cp == 0xB1) d = (Diacritico)0x10;              // marca: dibujar ±
  if (cp == 0xB7) d = (Diacritico)0x11;              // marca: punto medio
  return s;
}

}  // namespace gcard
