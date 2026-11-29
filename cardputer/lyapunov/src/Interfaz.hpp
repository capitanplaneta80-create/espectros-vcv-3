// Interfaz.hpp — LYAPUNOV para Cardputer · modelo de parámetros y MIDI de los vuelcos (sin dependencias de plataforma)
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Se prueba en el computador (test/cardputer_lyapunov_test.cpp).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lyapunov/Nucleo.hpp"
#include "Midi.hpp"
#include "comun/Sonoridades.hpp"

namespace lcard {

using namespace comun;
using espectros::AFINACIONES;
using espectros::N_AFINACIONES;

// ============================================================================ parámetros
enum Grupo : uint8_t { G_PENDULO = 0, G_SONIDO, G_MIDI, G_PANTALLA, G_VOL, N_GRUPOS };
static const char* const NOMBRE_GRUPO[N_GRUPOS] = {"PÉNDULO", "SONIDO", "MIDI", "PANTALLA", "VOL"};

enum Tipo : uint8_t { T_NUM, T_LISTA, T_BOOL, T_ACCION };

enum Param : uint8_t {
  // PÉNDULO
  P_REGIMEN, P_F0A, P_F0F, P_ENERGIA, P_IMPULSO, P_D0, P_TIEMPO, P_AUTO,
  // SONIDO
  P_SONIDO, P_SONOR, P_FISICA, P_ATAQUE, P_CAIDA, P_MASA, P_ALTURA, P_BASE, P_AFIN, P_ATRACCION, P_MEZCLA, P_NIVEL,
  // MIDI
  P_MSAL, P_MCANAL, P_MBEND, P_MINSTR, P_MDUR, P_MENT, P_MPINES, P_MPRUEBA,
  // PANTALLA
  P_VISTA, P_CTRL, P_INV, P_MHZ, P_LUZ, P_PRUEBA,
  // VOL
  P_VOLUMEN, P_PARLANTE,
  N_PARAMS
};

static const char* const NOMBRE_REGIMEN[3] = {"PEQUEÑOS", "GRANDES", "DIVERGENCIA"};
static const char* const DESC_REGIMEN[3] = {"modos normales: sin caos", "oscilaciones grandes: caos", "se suelta de nuevo tras el horizonte"};
static const char* const NOMBRE_SONIDO[2] = {"AUDIFICACIÓN", "FM"};
static const char* const DESC_SONIDO[2] = {"la masa es la forma de onda", "los ángulos tocan la afinación"};
using espectros::N_SONORIDADES;
using espectros::NOMBRE_SONORIDAD;
using espectros::FAMILIA_SONORIDAD;
static const int SONORIDAD_FABRICA = 9;   // cuerda pulsada

// la salida MIDI de LYAPUNOV suma GEMELOS: A y B, cada uno en su canal
enum SalidaL : uint8_t { SL_NO = 0, SL_UNICO, SL_OCHO, SL_SEMI, SL_GEMELOS, N_SL };
static const char* const NOMBRE_SL[N_SL] = {"APAGADA", "UN CANAL", "8 CANALES", "SEMITONOS", "GEMELOS"};
static const char* const DESC_SL[N_SL] = {
  "no envía notas", "bend antes de cada vuelco", "8 canales rotativos", "sin bend: redondeadas", "A y B, cada uno en su canal"};

enum Vista : uint8_t { V_PENDULOS = 0, V_DIVERGENCIA, V_CANTO, N_VISTAS };
static const char* const NOMBRE_VISTA[N_VISTAS] = {"PÉNDULOS", "DIVERGENCIA", "CANTO"};
static const char* const DESC_VISTA[N_VISTAS] = {"los gemelos y sus estelas", "log δ en el tiempo: la pendiente es λ", "los vuelcos en la afinación"};

struct Def {
  Grupo grupo; Tipo tipo; const char* nombre; float min, max, paso, def;
  bool reinicia;
};

static const Def DEFS[N_PARAMS] = {
  {G_PENDULO, T_LISTA, "RÉGIMEN", 0, 2, 1, lyap::GRANDES, false},
  {G_PENDULO, T_NUM, "f0 AUDIO", 1, 7.75f, 1.f / 12.f, 59.f / 12.f, false},       // log2 Hz: 2–215 Hz, en semitonos (30 Hz)
  {G_PENDULO, T_NUM, "f0 FM", -4.25f, 2.75f, 1.f / 12.f, -1.5f, false},            // log2 Hz: 0,05–6,7 Hz (0,35 Hz: el gesto lento)
  {G_PENDULO, T_NUM, "ENERGÍA", 0, 1, 0.05f, 0.5f, false},
  {G_PENDULO, T_NUM, "IMPULSO", -1, 1, 0.05f, 0, false},
  {G_PENDULO, T_NUM, "SEPARACIÓN", -5, 1, 0.25f, -1, false},                       // log10 de grados
  {G_PENDULO, T_NUM, "TIEMPO", 0, 2, 0.05f, 1, false},
  {G_PENDULO, T_BOOL, "AUTO-SOLTAR", 0, 1, 1, 1, false},

  {G_SONIDO, T_LISTA, "SONIDO", 0, 1, 1, lyap::FM, false},
  {G_SONIDO, T_LISTA, "SONORIDAD", 0, N_SONORIDADES - 1, 1, SONORIDAD_FABRICA, false},
  {G_SONIDO, T_NUM, "FÍSICA", 0, 1, 0.05f, 0.35f, false},
  {G_SONIDO, T_NUM, "ATAQUE", 0, 1, 0.05f, 0.5f, false},
  {G_SONIDO, T_NUM, "CAÍDA", 0, 1, 0.05f, 0.5f, false},
  {G_SONIDO, T_NUM, "MASA", 0, 1, 0.05f, 0.5f, false},
  {G_SONIDO, T_NUM, "ALTURA", -24, 24, 1, 0, false},
  {G_SONIDO, T_NUM, "BASE", -24, 36, 0.5f, 12, false},                     // semitonos respecto a La 110, en cuartos de tono (220 Hz: el parlante no da graves)
  {G_SONIDO, T_LISTA, "AFINACIÓN", 0, N_AFINACIONES - 1, 1, 1, false},
  {G_SONIDO, T_NUM, "ATRACCIÓN", 0, 1, 0.05f, 1, false},
  {G_SONIDO, T_NUM, "MEZCLA A·B", 0, 2, 0.1f, 1, false},
  {G_SONIDO, T_NUM, "NIVEL", 0, 1.5f, 0.05f, 1, false},

  {G_MIDI, T_LISTA, "SALIDA MIDI", 0, N_SL - 1, 1, SL_GEMELOS, false},
  {G_MIDI, T_NUM, "CANAL", 1, 16, 1, 1, false},
  {G_MIDI, T_NUM, "RANGO BEND", 1, 24, 1, 2, false},
  {G_MIDI, T_NUM, "INSTRUMENTO", 0, 127, 1, 12, false},                     // 13 · Marimba (GM)
  {G_MIDI, T_NUM, "DURACIÓN", 0.1f, 4, 0.1f, 0.6f, false},
  {G_MIDI, T_BOOL, "ENTRADA MIDI", 0, 1, 1, 1, false},
  {G_MIDI, T_LISTA, "PINES GROVE", 0, 1, 1, 0, false},
  {G_MIDI, T_ACCION, "PROBAR MIDI", 0, 0, 0, 0, false},

  {G_PANTALLA, T_LISTA, "VISTA", 0, N_VISTAS - 1, 1, V_PENDULOS, false},
  {G_PANTALLA, T_LISTA, "CONTROLADOR", 0, 1, 1, 0, true},
  {G_PANTALLA, T_BOOL, "INVERTIR", 0, 1, 1, 0, false},
  {G_PANTALLA, T_LISTA, "VELOCIDAD SPI", 0, 2, 1, 0, true},
  {G_PANTALLA, T_NUM, "LUZ", 1, 10, 1, 7, false},
  {G_PANTALLA, T_ACCION, "PROBAR PANTALLA", 0, 0, 0, 0, false},

  {G_VOL, T_NUM, "VOLUMEN", 0, 2, 0.05f, 1, false},                       // digital, con limitador: no satura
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

static inline float f0Hz(float log2hz) { return exp2f(log2hz); }
static inline float baseHz(float semitonos) { return 110.f * exp2f(semitonos / 12.f); }
static inline float d0Grados(float log10g) { return powf(10.f, log10g); }

// carga la afinación k en el núcleo (lo hace el hilo de audio: Afin no es atómica)
static inline void cargarAfinacion(lyap::Nucleo& n, int k) {
  espectros::Afin& a = n.afin;
  k = k < 0 ? 0 : (k >= N_AFINACIONES ? N_AFINACIONES - 1 : k);
  const espectros::Afinacion& t = AFINACIONES[k];
  a.n = t.n; a.periodo = t.periodo;
  for (int i = 0; i < t.n; ++i) a.cents[i] = t.cents[i];
}

// del ajuste al núcleo (asignaciones simples; el tiempo y la afinación los lleva el adaptador)
static inline void aplicar(const Ajustes& a, lyap::Nucleo& n) {
  n.regimen = a.entero(P_REGIMEN);
  n.sonido = a.entero(P_SONIDO);
  if (n.sonido == lyap::FM) n.f0 = f0Hz(a.v[P_F0F]); else n.f0 = f0Hz(a.v[P_F0A]);
  n.notasMelodia = true;
  n.baseHz = baseHz(a.v[P_BASE]);
  n.energia = a.v[P_ENERGIA];
  n.impulso = a.v[P_IMPULSO];
  n.d0Grados = d0Grados(a.v[P_D0]);
  n.mezcla = a.v[P_MEZCLA];
  n.nivel = a.v[P_NIVEL];
  n.autoSoltar = a.si(P_AUTO);
  n.afin.raizHz = n.baseHz;
  n.afin.atraccion = a.v[P_ATRACCION];
}

// la forma de la sonoridad (el modelo lo cambia el hilo de audio: elegir() apaga las voces)
template <class S> static inline void aplicarForma(const Ajustes& a, S& son) {
  son.fisica = a.v[P_FISICA];
  son.forma.ataque = a.v[P_ATAQUE]; son.forma.caida = a.v[P_CAIDA]; son.forma.masa = a.v[P_MASA]; son.forma.altura = a.v[P_ALTURA];
}

static inline int paramsDe(Grupo g, Param* lista) {
  int n = 0;
  for (int i = 0; i < N_PARAMS; ++i) if (DEFS[i].grupo == g) lista[n++] = (Param)i;
  return n;
}

static inline void textoHz(float hz, char* s, int tam) {
  if (hz < 1.f) snprintf(s, tam, "%.2f Hz", hz);
  else if (hz < 10.f) snprintf(s, tam, "%.1f Hz", hz);
  else snprintf(s, tam, "%.0f Hz", hz);
}

static inline void textoValor(const Ajustes& a, Param p, char* val, int tv, char* desc, int td) {
  const float x = a.v[p];
  desc[0] = 0;
  switch (p) {
    case P_REGIMEN: snprintf(val, tv, "%s", NOMBRE_REGIMEN[a.entero(p)]); snprintf(desc, td, "%s", DESC_REGIMEN[a.entero(p)]); break;
    case P_F0A: textoHz(f0Hz(x), val, tv); snprintf(desc, td, a.entero(P_SONIDO) == lyap::AUDIFICACION ? "la altura del péndulo (suena)" : "la altura en AUDIO (ahora: FM)"); break;
    case P_F0F: textoHz(f0Hz(x), val, tv); snprintf(desc, td, a.entero(P_SONIDO) == lyap::FM ? "el tempo de la melodía (suena)" : "el tempo en FM (ahora: AUDIO)"); break;
    case P_ENERGIA: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "ángulos al soltar (ESPACIO)"); break;
    case P_IMPULSO: snprintf(val, tv, "%+d %%", (int)roundf(x * 100)); snprintf(desc, td, x < -0.01f ? "fricción: se apaga" : (x > 0.01f ? "bombeo: gana energía" : "conservativo")); break;
    case P_D0: { const float g = d0Grados(x); if (g < 0.001f) snprintf(val, tv, "%.0e°", g); else snprintf(val, tv, "%.3g°", g); snprintf(desc, td, "cuánto difieren A y B al soltar"); break; }
    case P_TIEMPO: snprintf(val, tv, "x%.2f", x); snprintf(desc, td, x < 0.01f ? "congelado" : "escala del tiempo físico"); break;
    case P_AUTO: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "en DIVERGENCIA, volver a soltar"); break;
    case P_SONIDO: snprintf(val, tv, "%s", NOMBRE_SONIDO[a.entero(p)]); snprintf(desc, td, "%s", DESC_SONIDO[a.entero(p)]); break;
    case P_SONOR: snprintf(val, tv, "%s", NOMBRE_SONORIDAD[a.entero(p)]); snprintf(desc, td, "%s", FAMILIA_SONORIDAD[a.entero(p)]); break;
    case P_FISICA: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "la fórmula bajo la sonoridad"); break;
    case P_ATAQUE: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "de golpe seco a entrada lenta"); break;
    case P_CAIDA: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "de breve a larga"); break;
    case P_MASA: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "de brillante a oscura y grave"); break;
    case P_ALTURA: snprintf(val, tv, "%+d st", a.entero(p)); snprintf(desc, td, "transpone y vuelve a la afinación"); break;
    case P_BASE: { const float hz = baseHz(x); char n[16]; nombreAltura(hz, n, sizeof n); snprintf(val, tv, "%.1f Hz", hz); snprintf(desc, td, "%s · raíz de la afinación", n); break; }
    case P_AFIN: { const int k = a.entero(p); snprintf(val, tv, "%s", AFINACIONES[k].nombre); snprintf(desc, td, "%d/%d · %s", k + 1, N_AFINACIONES, AFINACIONES[k].grupo); break; }
    case P_ATRACCION: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "cuánto atrae la afinación"); break;
    case P_MEZCLA: {
      if (x < 0.05f) snprintf(val, tv, "A");
      else if (fabsf(x - 1.f) < 0.05f) snprintf(val, tv, "A + B");
      else if (x > 1.95f) snprintf(val, tv, "A - B");
      else snprintf(val, tv, "%.1f", x);
      snprintf(desc, td, "0 A · 1 suma · 2 diferencia"); break;
    }
    case P_NIVEL: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, "volumen del núcleo"); break;
    case P_VOLUMEN: snprintf(val, tv, "%d %%", (int)roundf(x * 100)); snprintf(desc, td, x > 1.01f ? "más fuerte: el limitador lo cuida" : "salida del Cardputer, sin saturar"); break;
    case P_PARLANTE: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, a.si(p) ? "suena el Cardputer" : "mudo: solo MIDI"); break;
    case P_MSAL: snprintf(val, tv, "%s", NOMBRE_SL[a.entero(p)]); snprintf(desc, td, "%s", DESC_SL[a.entero(p)]); break;
    case P_MCANAL: {
      const int c = a.entero(p), m = a.entero(P_MSAL);
      snprintf(val, tv, "%d", c);
      if (m == SL_OCHO) snprintf(desc, td, "del %d al %d, sin el 10", c, canalSinPercusion(c, 7) + 1);
      else if (m == SL_GEMELOS) snprintf(desc, td, "A en el %d, B en el %d", c, canalSinPercusion(c, 1) + 1);
      else snprintf(desc, td, "canal de salida");
      break;
    }
    case P_MBEND: snprintf(val, tv, "±%d", a.entero(p)); snprintf(desc, td, "igual en el sintetizador"); break;
    case P_MINSTR: snprintf(val, tv, "%s", GM[a.entero(p) & 127]); snprintf(desc, td, "General MIDI %d", a.entero(p) + 1); break;
    case P_MDUR: snprintf(val, tv, "%.1f s", x); snprintf(desc, td, "cuánto dura cada nota MIDI"); break;
    case P_MENT: snprintf(val, tv, "%s", a.si(p) ? "SÍ" : "NO"); snprintf(desc, td, "Unit en modo BYPASS"); break;
    case P_MPINES: snprintf(val, tv, "%s", NOMBRE_PINES[a.entero(p)]); snprintf(desc, td, "si no suena, cámbialo"); break;
    case P_MPRUEBA: snprintf(val, tv, "ENTER"); snprintf(desc, td, "la afinación por la Unit MIDI"); break;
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
  s.modo = m == SL_GEMELOS ? MS_UNICO : m;
  s.porGrupo = m == SL_GEMELOS;
  s.grupos = 2;
  s.base = a.entero(P_MCANAL);
  s.rango = a.entero(P_MBEND);
  s.programa = a.entero(P_MINSTR);
  s.duracion = a.v[P_MDUR];
}

struct MapaCC { uint8_t cc; Param p; };
static const MapaCC MAPA_CC[] = {
  {1, P_IMPULSO}, {7, P_NIVEL}, {71, P_F0A}, {72, P_F0F}, {73, P_CAIDA}, {74, P_MEZCLA}, {75, P_ATRACCION}, {76, P_TIEMPO}, {77, P_ENERGIA},
};
static const int N_MAPA_CC = sizeof(MAPA_CC) / sizeof(MAPA_CC[0]);
static inline float ccAValor(Param p, uint8_t v) {
  const Def& d = DEFS[p];
  float x = d.min + (d.max - d.min) * (v / 127.f);
  if (d.paso > 0) x = roundf(x / d.paso) * d.paso;
  return x < d.min ? d.min : (x > d.max ? d.max : x);
}
// una nota que entra pasa a ser la BASE (en semitonos respecto a La 110, dentro del rango)
static inline float notaABase(int nota) {
  float s = (float)(nota - 45);
  while (s > DEFS[P_BASE].max) s -= 12.f;
  while (s < DEFS[P_BASE].min) s += 12.f;
  return s;
}

}  // namespace lcard
