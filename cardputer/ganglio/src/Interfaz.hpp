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
#include "Midi.hpp"

namespace gcard {

using namespace comun;
using ganglio::N;

// ============================================================================ parámetros
enum Grupo : uint8_t { G_RED = 0, G_SONIDO, G_CAPAS, G_MIDI, G_PANTALLA, G_VOL, N_GRUPOS };
static const char* const NOMBRE_GRUPO[N_GRUPOS] = {"RED", "SONIDO", "CAPAS", "MIDI", "PANTALLA", "VOL"};

enum Tipo : uint8_t { T_NUM, T_LISTA, T_BOOL, T_ACCION };

enum Param : uint8_t {
  // RED
  P_TEMP, P_METAB, P_INTENS, P_RUIDO, P_CONGELAR,
  // SONIDO
  P_TONICA, P_ACORDE, P_FILTRO, P_TIMBRE, P_BORDON, P_CANTA, P_NIVEL,
  // CAPAS
  P_UMBRAL, P_MEZCLA, P_SENSIB, P_ESCUCHA, P_PLAST,
  // MIDI
  P_MSAL, P_MCANAL, P_MBEND, P_MINSTR, P_MENT, P_MPINES, P_MPRUEBA,
  // PANTALLA
  P_VISTA, P_CTRL, P_INV, P_MHZ, P_LUZ, P_PRUEBA,
  // VOL
  P_VOLUMEN, P_PARLANTE,
  N_PARAMS
};

static const char* const DESC_MS[N_MS] = {
  "no envía notas", "bend antes de cada nota", "un canal por neurona", "sin bend: redondeadas"};

enum Vista : uint8_t { V_RED = 0, V_EEG, V_CANTO, V_HABITO, N_VISTAS };
static const char* const NOMBRE_VISTA[N_VISTAS] = {"RED", "EEG", "CANTO", "HÁBITO"};
static const char* const DESC_VISTA[N_VISTAS] = {
  "las 8 neuronas y sus sinapsis", "ocho trazas, ~9 s de historia", "partitura microtonal del canto",
  "lo aprendido: W + D y la lectura"};

static const char* const NOMBRE_RUIDO[4] = {"NADA", "POCO", "MEDIO", "MUCHO"};
static const float VALOR_RUIDO[4] = {0.f, 0.5f, 1.5f, 3.f};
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

  {G_VOL, T_NUM, "VOLUMEN", 0, 2, 0.05f, 1, false},                       // digital, con limitador: no satura
  {G_VOL, T_BOOL, "PARLANTE", 0, 1, 1, 1, false},
};

// canales de la salida de 8 canales: uno por neurona, desde la base, saltando el 10
static inline int canalDeNeurona(int base1, int neurona) { return canalSinPercusion(base1, neurona); }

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
    case P_VOLUMEN: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x > 1.01f ? "más fuerte: el limitador lo cuida" : "salida del Cardputer, sin saturar"); break;
    case P_PARLANTE: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, a.si(p) ? "suena el Cardputer" : "mudo: solo MIDI"); break;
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
    case P_CTRL: snprintf(val, tv, "%s", NOMBRE_CTRL[a.entero(p)]); snprintf(desc, td, "ENTER: aplicar y reiniciar"); break;
    case P_INV: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "colores en negativo?"); break;
    case P_MHZ: snprintf(val, tv, "%s", NOMBRE_MHZ[a.entero(p)]); snprintf(desc, td, "imagen rota: baja · ENTER aplica"); break;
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
class SalidaCanto {
 public:
  int modo = MS_OCHO, base = 1, rango = 2, programa = 11;

  // RPN 0 (rango de pitch bend), programa y bend al centro en los canales que se usan
  void preparar(Bytes& o) const {
    int ch[N]; const int n = canales(ch);
    for (int k = 0; k < n; ++k) prepararCanal(o, (uint8_t)ch[k], rango, programa);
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
    int nota; float cents; hzAMidi(e.hz, nota, cents);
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

}  // namespace gcard
