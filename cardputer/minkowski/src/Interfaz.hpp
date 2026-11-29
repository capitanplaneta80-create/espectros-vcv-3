// Interfaz.hpp — MINKOWSKI para Cardputer · modelo de parámetros y MIDI de los ticks (sin dependencias de plataforma)
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Se prueba en el computador (test/cardputer_minkowski_test.cpp).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "minkowski/Nucleo.hpp"
#include "Midi.hpp"

namespace mcard {

using namespace comun;
using espectros::AFINACIONES;
using espectros::N_AFINACIONES;

// ============================================================================ parámetros
enum Grupo : uint8_t { G_VIAJE = 0, G_SONIDO, G_MIDI, G_PANTALLA, G_VOL, N_GRUPOS };
static const char* const NOMBRE_GRUPO[N_GRUPOS] = {"VIAJE", "SONIDO", "MIDI", "PANTALLA", "VOL"};

enum Tipo : uint8_t { T_NUM, T_LISTA, T_BOOL, T_ACCION };

enum Param : uint8_t {
  // VIAJE
  P_MODO, P_BETA, P_ARMON, P_INERCIA, P_FUENTES, P_VIAJE, P_TIEMPO,
  // SONIDO
  P_BASE, P_AFIN, P_ATRACCION, P_DECAY, P_DRONES, P_OTRA, P_NIVEL,
  // MIDI
  P_MSAL, P_MCANAL, P_MBEND, P_MINSTR, P_MDUR, P_MRELOJ, P_MENT, P_MPINES, P_MPRUEBA,
  // PANTALLA
  P_VISTA, P_CTRL, P_INV, P_MHZ, P_LUZ, P_PRUEBA,
  // VOL
  P_VOLUMEN, P_PARLANTE,
  N_PARAMS
};

static const char* const NOMBRE_MODO[3] = {"INTERVALOS", "HIPÉRBOLAS", "GEMELOS"};
static const char* const DESC_MODO[3] = {"se oye el Doppler: altura y ritmo", "altura propia; drones según ds²", "la paradoja: casa y viajero"};

// la salida MIDI de MINKOWSKI suma RELOJES: cada reloj del anillo en su propio canal
enum SalidaM : uint8_t { SM_NO = 0, SM_UNICO, SM_OCHO, SM_SEMI, SM_FUENTES, N_SM };
static const char* const NOMBRE_SM[N_SM] = {"APAGADA", "UN CANAL", "8 CANALES", "SEMITONOS", "RELOJES"};
static const char* const DESC_SM[N_SM] = {
  "no envía notas", "bend antes de cada tick", "8 canales rotativos", "sin bend: redondeadas", "cada reloj en su canal"};

enum Vista : uint8_t { V_CONOS = 0, V_ANILLO, V_RELOJES, N_VISTAS };
static const char* const NOMBRE_VISTA[N_VISTAS] = {"CONOS", "ANILLO", "RELOJES"};
static const char* const DESC_VISTA[N_VISTAS] = {"diagrama de Minkowski del viajero", "el universo de 12 segundos-luz", "tiempo de casa y tiempo propio"};

// percusión GM del canal 10 para los relojes CASA y PROPIO
static const uint8_t NOTA_CASA = 42, NOTA_PROPIO = 37;   // charles cerrado · aro

struct Def {
  Grupo grupo; Tipo tipo; const char* nombre; float min, max, paso, def;
  bool reinicia;
};

static const int AFIN_ARMONICA = 33;   // «Serie armónica 8–16»: con las β armónicas, los Doppler caen en la escala

static const Def DEFS[N_PARAMS] = {
  {G_VIAJE, T_LISTA, "MODO", 0, 2, 1, mink::INTERVALOS, false},
  {G_VIAJE, T_NUM, "VELOCIDAD", -0.97f, 0.97f, 0.01f, 0.38f, false},       // β
  {G_VIAJE, T_BOOL, "ARMÓNICAS", 0, 1, 1, 1, false},
  {G_VIAJE, T_NUM, "INERCIA", 0.1f, 10, 0.1f, 1.5f, false},                // s
  {G_VIAJE, T_NUM, "RELOJES", 1, 8, 1, 6, false},
  {G_VIAJE, T_NUM, "VIAJE", 4, 60, 1, 16, false},                          // s de casa
  {G_VIAJE, T_NUM, "TIEMPO", 0, 2, 0.05f, 1, false},

  {G_SONIDO, T_NUM, "BASE", -24, 36, 0.5f, 12, false},                     // semitonos respecto a La 110: 220 Hz
  {G_SONIDO, T_LISTA, "AFINACIÓN", 0, N_AFINACIONES - 1, 1, AFIN_ARMONICA, false},
  {G_SONIDO, T_NUM, "ATRACCIÓN", 0, 1, 0.05f, 0.5f, false},
  {G_SONIDO, T_NUM, "RESONANCIA", 0.05f, 3, 0.05f, 0.45f, false},          // s
  {G_SONIDO, T_NUM, "DRONES", 0, 1, 0.05f, 0.6f, false},
  {G_SONIDO, T_NUM, "EN OTRA PARTE", 0, 1, 0.05f, 0.6f, false},
  {G_SONIDO, T_NUM, "NIVEL", 0, 1.5f, 0.05f, 1, false},

  {G_MIDI, T_LISTA, "SALIDA MIDI", 0, N_SM - 1, 1, SM_FUENTES, false},
  {G_MIDI, T_NUM, "CANAL", 1, 16, 1, 1, false},
  {G_MIDI, T_NUM, "RANGO BEND", 1, 24, 1, 2, false},
  {G_MIDI, T_NUM, "INSTRUMENTO", 0, 127, 1, 11, false},                    // 12 · Vibráfono (GM)
  {G_MIDI, T_NUM, "DURACIÓN", 0.1f, 4, 0.1f, 0.4f, false},
  {G_MIDI, T_BOOL, "RELOJES CANAL 10", 0, 1, 1, 0, false},
  {G_MIDI, T_BOOL, "ENTRADA MIDI", 0, 1, 1, 1, false},
  {G_MIDI, T_LISTA, "PINES GROVE", 0, 1, 1, 0, false},
  {G_MIDI, T_ACCION, "PROBAR MIDI", 0, 0, 0, 0, false},

  {G_PANTALLA, T_LISTA, "VISTA", 0, N_VISTAS - 1, 1, V_CONOS, false},
  {G_PANTALLA, T_LISTA, "CONTROLADOR", 0, 1, 1, 0, true},
  {G_PANTALLA, T_BOOL, "INVERTIR", 0, 1, 1, 0, false},
  {G_PANTALLA, T_LISTA, "VELOCIDAD SPI", 0, 2, 1, 0, true},
  {G_PANTALLA, T_NUM, "LUZ", 1, 10, 1, 7, false},
  {G_PANTALLA, T_ACCION, "PROBAR PANTALLA", 0, 0, 0, 0, false},

  {G_VOL, T_NUM, "VOLUMEN", 0, 2, 0.05f, 1.8f, false},                    // digital, con limitador: no satura (MINKOWSKI es más suave)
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
    if (d.tipo == T_BOOL) x = (float)(dir > 0);
    else if (d.tipo == T_LISTA) {
      const int n = (int)(d.max - d.min) + 1;
      int k = (int)floorf(x - d.min + 0.5f) + dir;
      k = ((k % n) + n) % n; x = d.min + k;
    } else if (p == P_BETA && si(P_ARMON)) {
      x = pasoArmonico(x, dir * multiplicador);
    } else {
      x += dir * d.paso * multiplicador;
      if (x < d.min) x = d.min;
      if (x > d.max) x = d.max;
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
  // con β armónicas, las flechas saltan de razón en razón: −3:1 … −5:4 · 1:1 · 5:4 … 3:1
  static float pasoArmonico(float b, int pasos) {
    static float esc[2 * mink::N_ARMONICAS - 1];
    const int N = 2 * mink::N_ARMONICAS - 1;
    for (int i = 0; i < mink::N_ARMONICAS; ++i) {
      esc[mink::N_ARMONICAS - 1 + i] = mink::BETA_ARMONICA[i];
      esc[mink::N_ARMONICAS - 1 - i] = -mink::BETA_ARMONICA[i];
    }
    int k = 0; float d = 9.f;
    for (int i = 0; i < N; ++i) { const float e = fabsf(esc[i] - b); if (e < d) { d = e; k = i; } }
    k += pasos;
    if (k < 0) k = 0;
    if (k > N - 1) k = N - 1;
    return esc[k];
  }
};

static inline float baseHz(float semitonos) { return 110.f * exp2f(semitonos / 12.f); }
static inline float dopplerDe(float b) { return sqrtf((1.f + b) / (1.f - b)); }

// carga la afinación k en el núcleo (lo hace el hilo de audio: Afin no es atómica)
static inline void cargarAfinacion(mink::Nucleo& n, int k) {
  espectros::Afin& a = n.afin;
  if (k < 0) k = 0;
  if (k >= N_AFINACIONES) k = N_AFINACIONES - 1;
  const espectros::Afinacion& t = AFINACIONES[k];
  a.n = t.n; a.periodo = t.periodo;
  for (int i = 0; i < t.n; ++i) a.cents[i] = t.cents[i];
}

// del ajuste al núcleo (asignaciones simples; el tiempo y la afinación los lleva el adaptador)
static inline void aplicar(const Ajustes& a, mink::Nucleo& n) {
  n.modo = a.entero(P_MODO);
  n.betaObj = a.v[P_BETA];
  n.armonicas = a.si(P_ARMON);
  n.inercia = a.v[P_INERCIA];
  n.fuentes = a.entero(P_FUENTES);
  n.viaje = a.v[P_VIAJE];
  n.baseHz = baseHz(a.v[P_BASE]);
  n.decaimiento = a.v[P_DECAY];
  n.drones = a.v[P_DRONES];
  n.otraParte = a.v[P_OTRA];
  n.nivel = a.v[P_NIVEL];
  n.afin.raizHz = n.baseHz;
  n.afin.atraccion = a.v[P_ATRACCION];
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
    case P_MODO: snprintf(val, tv, "%s", NOMBRE_MODO[a.entero(p)]); snprintf(desc, td, "%s", DESC_MODO[a.entero(p)]); break;
    case P_BETA: {
      int k = 0; float b = x;
      if (a.si(P_ARMON)) b = mink::betaArmonica(x, &k);
      if (a.si(P_ARMON)) snprintf(val, tv, "%s%s", b < 0 ? "-" : (b > 0 ? "+" : ""), mink::RAZON_ARMONICA[k]);
      else snprintf(val, tv, "%+.2f c", b);
      const float g = 1.f / sqrtf(1.f - b * b);
      snprintf(desc, td, "beta %.3f · gamma %.3f · D %.2f", fabsf(b), g, dopplerDe(fabsf(b)));
      break;
    }
    case P_ARMON: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, a.si(p) ? "Doppler racional: 5:4, 3:2, 2:1…" : "velocidad continua"); break;
    case P_INERCIA: snprintf(val, tv, "%.1f s", x); snprintf(desc, td, "cuánto tarda en acelerar"); break;
    case P_FUENTES: snprintf(val, tv, "%d", a.entero(p)); snprintf(desc, td, "relojes en el anillo de 12 ls"); break;
    case P_VIAJE: snprintf(val, tv, "%d s", a.entero(p)); snprintf(desc, td, "ida y vuelta de los gemelos"); break;
    case P_TIEMPO: snprintf(val, tv, "x%.2f", x); snprintf(desc, td, x < 0.01f ? "congelado" : "escala del tiempo físico"); break;
    case P_BASE: { const float hz = baseHz(x); char n[16]; nombreAltura(hz, n, sizeof n); snprintf(val, tv, "%.1f Hz", hz); snprintf(desc, td, "%s · reloj 1 y raíz", n); break; }
    case P_AFIN: { const int k = a.entero(p); snprintf(val, tv, "%s", AFINACIONES[k].nombre); snprintf(desc, td, "%d/%d · %s", k + 1, N_AFINACIONES, AFINACIONES[k].grupo); break; }
    case P_ATRACCION: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x < 0.01f ? "Doppler libre, sin escala" : "cuánto atrae la escala al Doppler"); break;
    case P_DECAY: snprintf(val, tv, "%.2f s", x); snprintf(desc, td, "cuánto resuena cada tick"); break;
    case P_DRONES: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "el tono continuo de cada reloj"); break;
    case P_OTRA: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "ruido: lo ocurrido que aún no llega"); break;
    case P_NIVEL: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "volumen del núcleo"); break;
    case P_VOLUMEN: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x > 1.01f ? "más fuerte: el limitador lo cuida" : "salida del Cardputer, sin saturar"); break;
    case P_PARLANTE: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, a.si(p) ? "suena el Cardputer" : "mudo: solo MIDI"); break;
    case P_MSAL: snprintf(val, tv, "%s", NOMBRE_SM[a.entero(p)]); snprintf(desc, td, "%s", DESC_SM[a.entero(p)]); break;
    case P_MCANAL: {
      const int c = a.entero(p), m = a.entero(P_MSAL);
      snprintf(val, tv, "%d", c);
      if (m == SM_OCHO) snprintf(desc, td, "del %d al %d, sin el 10", c, canalSinPercusion(c, 7) + 1);
      else if (m == SM_FUENTES) snprintf(desc, td, "reloj 1 en el %d, reloj 8 en el %d", c, canalSinPercusion(c, 7) + 1);
      else snprintf(desc, td, "canal de salida");
      break;
    }
    case P_MBEND: snprintf(val, tv, "±%d", a.entero(p)); snprintf(desc, td, "igual en el sintetizador"); break;
    case P_MINSTR: snprintf(val, tv, "%s", GM[a.entero(p) & 127]); snprintf(desc, td, "General MIDI %d", a.entero(p) + 1); break;
    case P_MDUR: snprintf(val, tv, "%.1f s", x); snprintf(desc, td, "cuánto dura cada nota MIDI"); break;
    case P_MRELOJ: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "casa: charles · propio: aro"); break;
    case P_MENT: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "Unit en modo BYPASS"); break;
    case P_MPINES: snprintf(val, tv, "%s", NOMBRE_PINES[a.entero(p)]); snprintf(desc, td, "si no suena, cámbialo"); break;
    case P_MPRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "los relojes por la Unit MIDI"); break;
    case P_VISTA: snprintf(val, tv, "%s", NOMBRE_VISTA[a.entero(p)]); snprintf(desc, td, "%s", DESC_VISTA[a.entero(p)]); break;
    case P_CTRL: snprintf(val, tv, "%s", NOMBRE_CTRL[a.entero(p)]); snprintf(desc, td, "ENTER: aplicar y reiniciar"); break;
    case P_INV: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "colores en negativo?"); break;
    case P_MHZ: snprintf(val, tv, "%s", NOMBRE_MHZ[a.entero(p)]); snprintf(desc, td, "imagen rota: baja · ENTER aplica"); break;
    case P_LUZ: snprintf(val, tv, "%d", a.entero(p)); snprintf(desc, td, "brillo de esta pantalla"); break;
    case P_PRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "barras de color"); break;
    default: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO");
  }
}

// ============================================================================ MIDI
// la salida elegida, llevada a la SalidaNotas común
static inline void configurar(SalidaNotas& s, const Ajustes& a) {
  const int m = a.entero(P_MSAL);
  s.modo = m == SM_FUENTES ? MS_UNICO : m;
  s.porGrupo = m == SM_FUENTES;
  s.grupos = mink::MAXF;
  s.base = a.entero(P_MCANAL);
  s.rango = a.entero(P_MBEND);
  s.programa = a.entero(P_MINSTR);
  s.duracion = a.v[P_MDUR];
}

struct MapaCC { uint8_t cc; Param p; };
static const MapaCC MAPA_CC[] = {
  {1, P_BETA}, {7, P_NIVEL}, {71, P_DECAY}, {74, P_DRONES}, {75, P_ATRACCION}, {76, P_TIEMPO}, {77, P_OTRA},
};
static const int N_MAPA_CC = sizeof(MAPA_CC) / sizeof(MAPA_CC[0]);
static inline float ccAValor(Param p, uint8_t v) {
  const Def& d = DEFS[p];
  float x = d.min + (d.max - d.min) * (v / 127.f);
  if (d.paso > 0) x = roundf(x / d.paso) * d.paso;
  if (x < d.min) x = d.min;
  if (x > d.max) x = d.max;
  return x;
}
// la rueda de pitch bend es la velocidad: centro = reposo, extremos = ±0,97 c
static inline float bendABeta(int valor14) {
  float b = (valor14 - 8192) / 8192.f * 0.97f;
  if (b > 0.97f) b = 0.97f;
  if (b < -0.97f) b = -0.97f;
  return roundf(b * 100.f) / 100.f;
}
// el Doppler con que llegó una nota (para su color): en GEMELOS, el del viajero recibido
static inline float dopplerDeNota(const mink::Nucleo& n, int fuente) {
  if (fuente < 0) return 1.f;
  if (n.modo == mink::GEMELOS) { if (fuente == 1) return n.Dgem; return 1.f; }
  return n.f[fuente].D;
}
// una nota que entra pasa a ser la BASE (en semitonos respecto a La 110, dentro del rango)
static inline float notaABase(int nota) {
  float s = (float)(nota - 45);
  while (s > DEFS[P_BASE].max) s -= 12.f;
  while (s < DEFS[P_BASE].min) s += 12.f;
  return s;
}

}  // namespace mcard
