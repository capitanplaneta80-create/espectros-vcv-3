// Interfaz.hpp — RYDBERG para Cardputer · modelo de parámetros y MIDI de fotones (sin dependencias de plataforma)
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Se prueba en el computador (test/cardputer_rydberg_test.cpp). El adaptador de main.cpp solo conecta esto con el
// teclado, las pantallas y el UART.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "rydberg/Nucleo.hpp"
#include "Midi.hpp"

namespace rcard {

using namespace comun;

// ============================================================================ física para mostrar
// serie espectral según el nivel de llegada
static const char* const SERIE[8] = {"", "Lyman", "Balmer", "Paschen", "Brackett", "Pfund", "Humphreys", "n=7+"};
static inline const char* nombreSerie(int lo) { return SERIE[lo < 1 ? 1 : (lo > 7 ? 7 : lo)]; }
// letra griega de la línea dentro de su serie (α = hi − lo = 1), escrita con letras latinas
static const char* const GRIEGA[6] = {"", "alfa", "beta", "gamma", "delta", "epsilon"};

// ============================================================================ parámetros
enum Grupo : uint8_t { G_ATOMO = 0, G_SONIDO, G_MIDI, G_PANTALLA, G_VOL, N_GRUPOS };
static const char* const NOMBRE_GRUPO[N_GRUPOS] = {"ÁTOMO", "SONIDO", "MIDI", "PANTALLA", "VOL"};

enum Tipo : uint8_t { T_NUM, T_LISTA, T_BOOL, T_ACCION };

enum Param : uint8_t {
  // ÁTOMO
  P_MODO, P_NMAX, P_TEMP, P_ATOMOS, P_CAMPO, P_FINA,
  // SONIDO
  P_HALFA, P_ESPACIO, P_NIVEL,
  // MIDI
  P_MSAL, P_MCANAL, P_MBEND, P_MINSTR, P_MDUR, P_MENT, P_MPINES, P_MPRUEBA,
  // PANTALLA
  P_VISTA, P_CTRL, P_INV, P_MHZ, P_LUZ, P_PRUEBA,
  // VOL
  P_VOLUMEN, P_PARLANTE,
  N_PARAMS
};

enum Vista : uint8_t { V_ATOMO = 0, V_ESPECTRO, V_CANTO, N_VISTAS };
static const char* const NOMBRE_VISTA[N_VISTAS] = {"ÁTOMO", "ESPECTRO", "CANTO"};
static const char* const DESC_VISTA[N_VISTAS] = {
  "niveles de energía y los saltos", "las líneas y su color real", "partitura de los fotones"};
static const char* const DESC_MS[N_MS] = {
  "no envía notas", "bend antes de cada fotón", "8 canales rotativos", "sin bend: redondeadas"};
static const char* const DESC_MODO[rydberg::N_MODOS] = {
  "cada fotón suena", "las líneas quedan como bordones", "el campo abre cada línea en tres"};

struct Def {
  Grupo grupo; Tipo tipo; const char* nombre; float min, max, paso, def;
  bool reinicia;
};

static const float LOG2_T_MIN = -3.25f, LOG2_T_MAX = 3.5f;   // temperatura: 0,1 a 11,3 excitaciones por segundo

static const Def DEFS[N_PARAMS] = {
  {G_ATOMO, T_LISTA, "MODO", 0, rydberg::N_MODOS - 1, 1, rydberg::CASCADA, false},
  {G_ATOMO, T_NUM, "NIVEL MÁXIMO", 2, 12, 1, 6, false},
  {G_ATOMO, T_NUM, "TEMPERATURA", LOG2_T_MIN, LOG2_T_MAX, 0.25f, 0.25f, false},   // log2 de excitaciones/s
  {G_ATOMO, T_NUM, "ÁTOMOS", 1, 4, 1, 2, false},
  {G_ATOMO, T_NUM, "CAMPO B", 0, 1, 0.05f, 0.3f, false},
  {G_ATOMO, T_BOOL, "ESTRUCTURA FINA", 0, 1, 1, 1, false},

  {G_SONIDO, T_NUM, "H-ALFA", -36, 24, 0.5f, 0, false},           // semitonos respecto a La 440, en cuartos de tono
  {G_SONIDO, T_NUM, "ESPACIO", 0, 1, 0.05f, 0.3f, false},
  {G_SONIDO, T_NUM, "NIVEL", 0, 1.5f, 0.05f, 1, false},

  {G_MIDI, T_LISTA, "SALIDA MIDI", 0, N_MS - 1, 1, MS_OCHO, false},
  {G_MIDI, T_NUM, "CANAL", 1, 16, 1, 1, false},
  {G_MIDI, T_NUM, "RANGO BEND", 1, 24, 1, 2, false},
  {G_MIDI, T_NUM, "INSTRUMENTO", 0, 127, 1, 8, false},             // 9 · Celesta (GM)
  {G_MIDI, T_NUM, "DURACIÓN", 0.1f, 4, 0.1f, 0.8f, false},          // segundos que dura cada nota
  {G_MIDI, T_BOOL, "ENTRADA MIDI", 0, 1, 1, 1, false},
  {G_MIDI, T_LISTA, "PINES GROVE", 0, 1, 1, 0, false},
  {G_MIDI, T_ACCION, "PROBAR MIDI", 0, 0, 0, 0, false},

  {G_PANTALLA, T_LISTA, "VISTA", 0, N_VISTAS - 1, 1, V_ATOMO, false},
  {G_PANTALLA, T_LISTA, "CONTROLADOR", 0, 1, 1, 0, true},
  {G_PANTALLA, T_BOOL, "INVERTIR", 0, 1, 1, 0, false},
  {G_PANTALLA, T_LISTA, "VELOCIDAD SPI", 0, 2, 1, 0, true},
  {G_PANTALLA, T_NUM, "LUZ", 1, 10, 1, 7, false},
  {G_PANTALLA, T_ACCION, "PROBAR PANTALLA", 0, 0, 0, 0, false},

  {G_VOL, T_NUM, "VOLUMEN", 0, 2, 0.05f, 1.2f, false},                    // digital, con limitador: no satura
  {G_VOL, T_BOOL, "PARLANTE", 0, 1, 1, 1, false},
};

struct Ajustes {
  float v[N_PARAMS];
  void deFabrica() { for (int i = 0; i < N_PARAMS; ++i) v[i] = DEFS[i].def; }
  int entero(Param p) const { return (int)floorf(v[p] + 0.5f); }
  bool si(Param p) const { return v[p] > 0.5f; }
  bool mover(Param p, int dir, int multiplicador = 1) {
    const Def& d = DEFS[p];
    if (d.tipo == T_ACCION) return false;
    float x = v[p];
    if (d.tipo == T_BOOL) x = dir > 0 ? 1.f : 0.f;
    else if (d.tipo == T_LISTA) {
      const int n = (int)(d.max - d.min) + 1;
      int k = (int)floorf(x - d.min + 0.5f) + dir;
      k = ((k % n) + n) % n; x = d.min + k;
    } else {
      x += dir * d.paso * multiplicador;
      x = x < d.min ? d.min : (x > d.max ? d.max : x);
      x = roundf(x / d.paso) * d.paso;
    }
    const bool cambio = fabsf(x - v[p]) > 1e-6f;
    v[p] = x; return cambio;
  }
  void sanear() {
    for (int i = 0; i < N_PARAMS; ++i) {
      const Def& d = DEFS[i];
      if (!(v[i] == v[i]) || v[i] < d.min - 1e-4f || v[i] > d.max + 1e-4f) v[i] = d.def;
    }
  }
};

static inline float halfaHz(float semitonos) { return 440.f * exp2f(semitonos / 12.f); }
static inline float temperatura(float log2t) { return exp2f(log2t); }

static inline void aplicar(const Ajustes& a, rydberg::Nucleo& n) {
  n.modo = a.entero(P_MODO);
  n.nmax = a.entero(P_NMAX);
  n.temperatura = temperatura(a.v[P_TEMP]);
  n.atomos = a.entero(P_ATOMOS);
  n.campo = a.v[P_CAMPO];
  n.fina = a.si(P_FINA);
  n.refHz = halfaHz(a.v[P_HALFA]);
  n.espacio = a.v[P_ESPACIO];
  n.nivel = a.v[P_NIVEL];
}

static inline int paramsDe(Grupo g, Param* lista) {
  int n = 0;
  for (int i = 0; i < N_PARAMS; ++i) if (DEFS[i].grupo == g) lista[n++] = (Param)i;
  return n;
}

static inline void textoValor(const Ajustes& a, Param p, char* val, int tv, char* desc, int td) {
  const float x = a.v[p];
  desc[0] = 0;
  switch (p) {
    case P_MODO: snprintf(val, tv, "%s", rydberg::NOMBRE_MODO[a.entero(p)]); snprintf(desc, td, "%s", DESC_MODO[a.entero(p)]); break;
    case P_NMAX: snprintf(val, tv, "n = %d", a.entero(p)); snprintf(desc, td, "hasta dónde suben los electrones"); break;
    case P_TEMP: snprintf(val, tv, "%.2f /s", temperatura(x)); snprintf(desc, td, "excitaciones por segundo"); break;
    case P_ATOMOS: snprintf(val, tv, "%d", a.entero(p)); snprintf(desc, td, "átomos que cantan a la vez"); break;
    case P_CAMPO: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, a.entero(P_MODO) == rydberg::ZEEMAN ? "separación de los tripletes" : "se oye en el modo ZEEMAN"); break;
    case P_FINA: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "cada línea es un doblete"); break;
    case P_HALFA: {
      const float hz = halfaHz(x); char n[16]; nombreAltura(hz, n, sizeof n);
      snprintf(val, tv, "%.1f Hz", hz); snprintf(desc, td, "%s · el resto es proporcional", n);
      break;
    }
    case P_ESPACIO: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "reverberación"); break;
    case P_NIVEL: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "volumen del núcleo"); break;
    case P_VOLUMEN: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x > 1.01f ? "más fuerte: el limitador lo cuida" : "salida del Cardputer, sin saturar"); break;
    case P_PARLANTE: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, a.si(p) ? "suena el Cardputer" : "mudo: solo MIDI"); break;
    case P_MSAL: snprintf(val, tv, "%s", NOMBRE_MS[a.entero(p)]); snprintf(desc, td, "%s", DESC_MS[a.entero(p)]); break;
    case P_MCANAL: {
      const int c = a.entero(p);
      snprintf(val, tv, "%d", c);
      if (a.entero(P_MSAL) == MS_OCHO) snprintf(desc, td, "del %d al %d, sin el 10", c, canalSinPercusion(c, 7) + 1);
      else snprintf(desc, td, "canal de salida");
      break;
    }
    case P_MBEND: snprintf(val, tv, "±%d", a.entero(p)); snprintf(desc, td, "igual en el sintetizador"); break;
    case P_MINSTR: snprintf(val, tv, "%s", GM[a.entero(p) & 127]); snprintf(desc, td, "General MIDI %d", a.entero(p) + 1); break;
    case P_MDUR: snprintf(val, tv, "%.1f s", x); snprintf(desc, td, "cuánto dura cada nota MIDI"); break;
    case P_MENT: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "Unit en modo BYPASS"); break;
    case P_MPINES: snprintf(val, tv, "%s", NOMBRE_PINES[a.entero(p)]); snprintf(desc, td, "si no suena, cámbialo"); break;
    case P_MPRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "Balmer por la Unit MIDI"); break;
    case P_VISTA: snprintf(val, tv, "%s", NOMBRE_VISTA[a.entero(p)]); snprintf(desc, td, "%s", DESC_VISTA[a.entero(p)]); break;
    case P_CTRL: snprintf(val, tv, "%s", NOMBRE_CTRL[a.entero(p)]); snprintf(desc, td, "ENTER: aplicar y reiniciar"); break;
    case P_INV: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "colores en negativo?"); break;
    case P_MHZ: snprintf(val, tv, "%s", NOMBRE_MHZ[a.entero(p)]); snprintf(desc, td, "imagen rota: baja · ENTER aplica"); break;
    case P_LUZ: snprintf(val, tv, "%d", a.entero(p)); snprintf(desc, td, "brillo de esta pantalla"); break;
    case P_PRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "barras de color"); break;
    default: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO");
  }
}

// ============================================================================ MIDI: cada fotón es una nota
// Los fotones son golpes que se apagan solos: cada nota dura DURACIÓN y luego se apaga. Con 8 CANALES las voces
// rotan entre canales, así cada nota lleva su propio pitch bend y suenan varias a la vez con su afinación exacta.
class SalidaFotones {
 public:
  int modo = MS_OCHO, base = 1, rango = 2, programa = 8;
  float duracion = 0.8f;
  static const int VOCES = 8;

  void preparar(Bytes& o) const {
    const int n = canales();
    for (int k = 0; k < n; ++k) prepararCanal(o, canal(k), rango, programa);
  }
  void panico(Bytes& o) {
    for (int k = 0; k < VOCES; ++k) if (nota_[k] >= 0) { o.p3(0x80 | canal_[k], (uint8_t)nota_[k], 0); nota_[k] = -1; }
    const int n = canales();
    for (int k = 0; k < n; ++k) o.p3(0xB0 | canal(k), 123, 0);
  }
  // un fotón de la transición hi → lo, de frecuencia hz, en el instante t (segundos)
  void foton(int hi, int lo, float hz, float t, Bytes& o) {
    if (modo == MS_NO) return;
    int nota; float cents; hzAMidi(hz, nota, cents);
    const int k = modo == MS_OCHO ? (sig_++ % VOCES) : 0;
    const uint8_t c = canal(k);
    if (nota_[k] >= 0) o.p3(0x80 | canal_[k], (uint8_t)nota_[k], 0);
    if (modo != MS_SEMI) { const int v = valorBend(cents, rango); o.p3(0xE0 | c, (uint8_t)(v & 127), (uint8_t)(v >> 7)); }
    // las líneas de pocos niveles de salto suenan más fuerte, como en el núcleo
    int vel = (int)(60.f + 60.f / (1.f + 0.3f * (float)(hi - lo)) + 0.5f);
    vel = vel > 127 ? 127 : vel;
    o.p3(0x90 | c, (uint8_t)nota, (uint8_t)vel);
    nota_[k] = nota; canal_[k] = c; fin_[k] = t + duracion;
    ultimaNota = nota; ultimosCents = cents;
  }
  // apaga las notas que ya cumplieron su duración
  void tick(float t, Bytes& o) {
    for (int k = 0; k < VOCES; ++k)
      if (nota_[k] >= 0 && t >= fin_[k]) { o.p3(0x80 | canal_[k], (uint8_t)nota_[k], 0); nota_[k] = -1; }
  }
  int sonando() const { int s = 0; for (int k = 0; k < VOCES; ++k) s += nota_[k] >= 0; return s; }
  int ultimaNota = -1; float ultimosCents = 0.f;

 private:
  int nota_[VOCES] = {-1, -1, -1, -1, -1, -1, -1, -1};
  uint8_t canal_[VOCES] = {};
  float fin_[VOCES] = {};
  uint32_t sig_ = 0;
  int canales() const { return modo == MS_OCHO ? VOCES : 1; }
  uint8_t canal(int k) const { return (uint8_t)(modo == MS_OCHO ? canalSinPercusion(base, k) : ((base - 1) & 15)); }
};

// qué hace cada CC que entra
struct MapaCC { uint8_t cc; Param p; };
static const MapaCC MAPA_CC[] = {
  {1, P_TEMP}, {7, P_NIVEL}, {71, P_NMAX}, {74, P_CAMPO}, {75, P_ESPACIO}, {76, P_ATOMOS},
};
static const int N_MAPA_CC = sizeof(MAPA_CC) / sizeof(MAPA_CC[0]);
static inline float ccAValor(Param p, uint8_t v) {
  const Def& d = DEFS[p];
  float x = d.min + (d.max - d.min) * (v / 127.f);
  if (d.paso > 0) x = roundf(x / d.paso) * d.paso;
  return x < d.min ? d.min : (x > d.max ? d.max : x);
}
// una nota que entra: H-alfa pasa a esa altura (en semitonos respecto a La 440, dentro del rango)
static inline float notaAHalfa(int nota) {
  float s = (float)(nota - 69);
  while (s > DEFS[P_HALFA].max) s -= 12.f;
  while (s < DEFS[P_HALFA].min) s += 12.f;
  return s;
}

}  // namespace rcard
