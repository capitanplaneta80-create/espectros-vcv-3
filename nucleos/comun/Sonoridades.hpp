// Sonoridades.hpp — sonoridades según la clasificación de Hornbostel y Sachs (1914)
// Núcleo compartido (sin dependencias de plataforma). Es el Timbre.h de la suite web ESPECTROS, con estado por
// instancia y la afinación de cada instrumento: lo usan el Cardputer y, cuando se quiera, VCV, MetaModule y Daisy.
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Cada evento de un motor físico (una nota) o cada tono continuo (drones, voces FM) se vuelve un sonido
// instrumental: idiófono, membranófono, cordófono, aerófono o electrófono. La física decide CUÁNDO y A QUÉ
// ALTURA; la sonoridad decide CON QUÉ CUERPO suena. Toda altura vuelve a caer en la afinación (Afin).
//
// Síntesis: banco aditivo de hasta 10 parciales (razones, amplitudes y caídas propias de cada cuerpo vibrante)
// + ráfaga o soplo de ruido filtrado + vibrato, glissando, FM y zumbido, y una reverberación FDN de 4 líneas.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "Salida.hpp"
#include "Afin.hpp"

namespace espectros {

static const int N_SONORIDADES = 21;   // 0 = la física sola; 1..20 = cuerpos
static const char* const NOMBRE_SONORIDAD[N_SONORIDADES] = {
  "FÍSICA",
  "MADERA", "CAMPANA", "LAMELÓFONO", "CRISTAL",
  "TAMBOR DE MARCO", "TIMBAL", "TABLA", "TAMBOR PARLANTE",
  "PULSADA", "FROTADA", "PERCUTIDA", "JAWARI",
  "FLAUTA", "CAÑA", "METAL", "LENGÜETA LIBRE",
  "SENOIDAL", "FM", "CUADRADA", "RUIDO RESONANTE"};
static const char* const FAMILIA_SONORIDAD[N_SONORIDADES] = {
  "el sonido propio de la fórmula",
  "idiófono · marimba", "idiófono · bronce", "idiófono · mbira", "idiófono · copa frotada",
  "membranófono · pandero", "membranófono · caldera", "membranófono · armónico", "membranófono · glissando",
  "cordófono · arpa, laúd", "cordófono · arco", "cordófono · salterio", "cordófono · sitar",
  "aerófono · bisel", "aerófono · clarinete", "aerófono · boquilla", "aerófono · sheng",
  "electrófono · theremin", "electrófono · campana eléctrica", "electrófono · 8 bits", "electrófono · filtro estrecho"};

namespace son {

static const int NP = 10;

struct Receta {
  int np = 1;
  float ratio[NP] = {1}, amp[NP] = {1}, dec[NP] = {1};
  float atk = 0.002f, tau = 1.f;
  bool sostenido = false;
  float ruido = 0, ruidoDec = 0.01f, ruidoRatio = 4, ruidoQ = 1;
  float vib = 0, vibRate = 5;
  float glide = 0, glideT = 0.1f;
  float fm = 0, fmRatio = 1, fmDec = 0.5f;
  float escalon = 0;
  float zumbido = 0;
  float porta = 0;
  bool vozDeRuido = false;
};

static inline float clampf(float x, float lo, float hi) { if (x < lo) return lo; if (x > hi) return hi; return x; }
static inline float softclip(float x) { if (x > 3.f) x = 3.f; if (x < -3.f) x = -3.f; return x * (27.f + x * x) / (27.f + 9.f * x * x); }

static inline void armonicos(Receta& r, int n, float tilt, float pos = 0) {
  r.np = n;
  for (int k = 0; k < n; ++k) {
    const float h = (float)(k + 1);
    r.ratio[k] = h;
    if (pos > 0) r.amp[k] = fabsf(sinf(3.14159265f * h * pos)) / h; else r.amp[k] = 1.f / powf(h, tilt);
    r.dec[k] = 1.f;
  }
}
static inline void poner(Receta& r, int np, const float* ra, const float* am, const float* de) {
  r.np = np; for (int k = 0; k < np; ++k) { r.ratio[k] = ra[k]; r.amp[k] = am[k]; r.dec[k] = de[k]; }
}

static inline const Receta& receta(int m) {
  static Receta R[N_SONORIDADES];
  static bool listo = false;
  if (!listo) {
    listo = true;
    // ---------- IDIÓFONOS
    { Receta& r = R[1]; const float ra[] = {1, 3.98f, 9.85f}, am[] = {1, .32f, .06f}, de[] = {1, .45f, .2f}; poner(r, 3, ra, am, de); r.tau = 0.9f; r.ruido = .25f; r.ruidoDec = .012f; r.ruidoRatio = 6; r.ruidoQ = 2; }
    { Receta& r = R[2]; const float ra[] = {.5f, 1, 1.183f, 1.506f, 2, 2.514f, 2.662f, 3.011f}, am[] = {.45f, .7f, .55f, .35f, 1, .3f, .25f, .2f}, de[] = {1.6f, 1.2f, 1, .8f, .9f, .6f, .55f, .45f}; poner(r, 8, ra, am, de); r.atk = .001f; r.tau = 3.5f; r.ruido = .15f; r.ruidoDec = .01f; r.ruidoRatio = 8; r.ruidoQ = 1.5f; }
    { Receta& r = R[3]; const float ra[] = {1, 5.87f, 12.3f}, am[] = {1, .28f, .06f}, de[] = {1, .35f, .15f}; poner(r, 3, ra, am, de); r.tau = 1.4f; r.ruido = .2f; r.ruidoDec = .008f; r.ruidoRatio = 10; r.zumbido = .35f; }
    { Receta& r = R[4]; const float ra[] = {1, 1.0028f, 2.32f, 4.25f}, am[] = {.6f, .6f, .12f, .05f}, de[] = {1, 1, .6f, .4f}; poner(r, 4, ra, am, de); r.atk = .12f; r.tau = 3.2f; }
    // ---------- MEMBRANÓFONOS
    { Receta& r = R[5]; const float ra[] = {1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f}, am[] = {1, .75f, .55f, .5f, .35f, .3f, .22f}, de[] = {1, .7f, .55f, .5f, .4f, .35f, .3f}; poner(r, 7, ra, am, de); r.atk = .001f; r.tau = .32f; r.ruido = .6f; r.ruidoDec = .03f; r.ruidoRatio = 3; r.ruidoQ = .8f; }
    { Receta& r = R[6]; const float ra[] = {1, 1.504f, 1.742f, 2, 2.245f, 2.494f}, am[] = {1, .6f, .3f, .35f, .2f, .15f}, de[] = {1, .8f, .6f, .6f, .5f, .4f}; poner(r, 6, ra, am, de); r.atk = .003f; r.tau = 1.6f; r.ruido = .25f; r.ruidoDec = .02f; r.ruidoRatio = 2; }
    { Receta& r = R[7]; const float ra[] = {1, 2, 3, 4, 5, 6}, am[] = {1, .7f, .5f, .3f, .2f, .12f}, de[] = {1, .8f, .65f, .5f, .4f, .3f}; poner(r, 6, ra, am, de); r.atk = .001f; r.tau = .8f; r.ruido = .3f; r.ruidoDec = .01f; r.ruidoRatio = 4; r.ruidoQ = 2; r.glide = .6f; r.glideT = .08f; }
    { Receta& r = R[8]; const float ra[] = {1, 1.594f, 2.136f}, am[] = {1, .5f, .3f}, de[] = {1, .6f, .4f}; poner(r, 3, ra, am, de); r.tau = .55f; r.ruido = .4f; r.ruidoDec = .02f; r.ruidoRatio = 3; r.glide = 7; r.glideT = .18f; }
    // ---------- CORDÓFONOS
    { Receta& r = R[9]; armonicos(r, 8, 1, .18f); for (int k = 0; k < 8; ++k) r.dec[k] = 1.f / powf(k + 1.f, .6f); r.atk = .001f; r.tau = 1.8f; r.ruido = .12f; r.ruidoDec = .004f; r.ruidoRatio = 8; }
    { Receta& r = R[10]; armonicos(r, 8, 1); r.sostenido = true; r.atk = .14f; r.tau = .35f; r.ruido = .08f; r.ruidoRatio = 3; r.ruidoQ = .7f; r.vib = 18; r.vibRate = 5.4f; }
    { Receta& r = R[11]; r.np = 9; for (int k = 0; k < 8; ++k) { const float n = k + 1.f; r.ratio[k] = n * sqrtf(1 + .0006f * n * n); r.amp[k] = 1.f / n; r.dec[k] = 1.f / powf(n, .8f); } r.ratio[8] = 1.0015f; r.amp[8] = .7f; r.dec[8] = 1; r.atk = .001f; r.tau = 3.f; r.ruido = .2f; r.ruidoDec = .006f; r.ruidoRatio = 12; }
    { Receta& r = R[12]; armonicos(r, 8, .7f); for (int k = 0; k < 8; ++k) r.dec[k] = 1.f + .08f * k; r.atk = .002f; r.tau = 2.6f; r.zumbido = .5f; r.ruido = .1f; r.ruidoDec = .005f; r.ruidoRatio = 6; }
    // ---------- AERÓFONOS
    { Receta& r = R[13]; const float ra[] = {1, 2, 3, 4}, am[] = {1, .22f, .09f, .03f}, de[] = {1, 1, 1, 1}; poner(r, 4, ra, am, de); r.sostenido = true; r.atk = .07f; r.tau = .18f; r.ruido = .22f; r.ruidoRatio = 2; r.ruidoQ = .6f; r.vib = 12; r.vibRate = 5; }
    { Receta& r = R[14]; const float ra[] = {1, 2, 3, 4, 5, 6, 7, 8, 9}, am[] = {1, .05f, .55f, .04f, .32f, .03f, .18f, .02f, .1f}, de[] = {1, 1, 1, 1, 1, 1, 1, 1, 1}; poner(r, 9, ra, am, de); r.sostenido = true; r.atk = .035f; r.tau = .12f; r.ruido = .05f; r.ruidoRatio = 4; r.vib = 4; }
    { Receta& r = R[15]; armonicos(r, 8, .7f); r.sostenido = true; r.atk = .045f; r.tau = .2f; r.escalon = .05f; r.ruido = .04f; r.vib = 6; r.vibRate = 5.5f; }
    { Receta& r = R[16]; const float ra[] = {1, 2, 3, 4, 5, 6, 7, 8, 1.004f}, am[] = {1, .75f, .6f, .45f, .35f, .28f, .2f, .15f, .6f}, de[] = {1, 1, 1, 1, 1, 1, 1, 1, 1}; poner(r, 9, ra, am, de); r.sostenido = true; r.atk = .03f; r.tau = .15f; }
    // ---------- ELECTRÓFONOS
    { Receta& r = R[17]; r.np = 1; r.sostenido = true; r.atk = .02f; r.tau = .25f; r.vib = 22; r.vibRate = 6.2f; r.porta = .07f; }
    { Receta& r = R[18]; const float ra[] = {1, 4}, am[] = {1, .12f}, de[] = {1, .3f}; poner(r, 2, ra, am, de); r.atk = .001f; r.tau = 2.2f; r.fm = 3.2f; r.fmRatio = 1; r.fmDec = .5f; }
    { Receta& r = R[19]; r.np = 8; for (int k = 0; k < 8; ++k) { const float n = 2.f * k + 1; r.ratio[k] = n; r.amp[k] = 1.f / n; r.dec[k] = 1; } r.sostenido = true; r.atk = .002f; r.tau = .08f; }
    { Receta& r = R[20]; const float ra[] = {1}, am[] = {.25f}, de[] = {1}; poner(r, 1, ra, am, de); r.atk = .02f; r.tau = 1.2f; r.ruido = .7f; r.ruidoRatio = 1; r.ruidoQ = 40; r.vozDeRuido = true; }
  }
  if (m < 0 || m >= N_SONORIDADES) m = 0;
  return R[m];
}

// Reverberación FDN de 4 líneas (Householder) con amortiguación; las líneas se escalan con la frecuencia de muestreo
struct Reverb {
  static const int M0 = 1559, M1 = 1877, M2 = 2269, M3 = 2753;   // largos a 48 kHz (los máximos)
  float b0[M0], b1[M1], b2[M2], b3[M3];
  int L0 = M0, L1 = M1, L2 = M2, L3 = M3, i0 = 0, i1 = 0, i2 = 0, i3 = 0;
  float l0 = 0, l1 = 0, l2 = 0, l3 = 0;
  float fb = 0.82f, amort = 0.35f, mezcla = 0.22f;
  void init(float sr) {
    float e = sr / 48000.f; if (e > 1.f) e = 1.f;
    L0 = (int)(M0 * e); L1 = (int)(M1 * e); L2 = (int)(M2 * e); L3 = (int)(M3 * e);
    memset(b0, 0, sizeof b0); memset(b1, 0, sizeof b1); memset(b2, 0, sizeof b2); memset(b3, 0, sizeof b3);
    i0 = i1 = i2 = i3 = 0; l0 = l1 = l2 = l3 = 0;
  }
  inline float process(float x) {
    const float o0 = b0[i0], o1 = b1[i1], o2 = b2[i2], o3 = b3[i3];
    l0 += amort * (o0 - l0); l1 += amort * (o1 - l1); l2 += amort * (o2 - l2); l3 += amort * (o3 - l3);
    const float h = 0.5f * (l0 + l1 + l2 + l3);
    const float in = 0.35f * x;
    b0[i0] = (l0 - h) * fb + in; b1[i1] = (l1 - h) * fb + in;
    b2[i2] = (l2 - h) * fb + in; b3[i3] = (l3 - h) * fb + in;
    if (++i0 >= L0) i0 = 0;
    if (++i1 >= L1) i1 = 0;
    if (++i2 >= L2) i2 = 0;
    if (++i3 >= L3) i3 = 0;
    return x * (1.f - mezcla) + mezcla * 0.6f * (o0 + o1 + o2 + o3);
  }
};

}  // namespace son

// Forma (0..1 salvo altura): ataque, cuerpo, caída, grano, masa, altura (semitonos)
struct Forma { float ataque = .5f, cuerpo = .5f, caida = .5f, grano = 0, masa = .5f, altura = 0; };

// NV voces de nota y NTV voces de tono (las del Cardputer son menos que las de la web). DIV = 2 calcula los
// cuerpos a media frecuencia de muestreo e interpola: la mitad del costo, para procesadores pequeños.
template <int NV = 12, int NTV = 6, int DIV = 1>
class Sonoridades {
 public:
  int maxVoces = NV;       // el anfitrión lo baja si le falta CPU (las voces más débiles ceden su lugar)
  int modelo = 0;          // 0 = la física sola
  Forma forma;
  float fisica = 0.35f;    // cuánto de la física se oye bajo la sonoridad
  float nivel = 1.f;
  const Afin* afin = nullptr;

  void init(float sr) {
    sr_ = sr / DIV; rev_.init(sr_); lim_.init(sr);
    yA_ = yB_ = 0; fase_ = 0;
    sr = sr_;
    cA_ = 1.f - expf(-1.f / (.01f * sr)); cR_ = 1.f - expf(-1.f / (.3f * sr));
    gA_ = 1.f - expf(-1.f / (.006f * sr)); gR_ = 1.f - expf(-1.f / (.35f * sr));
    for (int i = 0; i < N_SIN; ++i) sin_[i] = sinf(TWO_PI_F * i / (N_SIN - 1));
    todoApagado();
  }
  void elegir(int m) { if (m < 0) m = 0; if (m >= N_SONORIDADES) m = N_SONORIDADES - 1; if (m != modelo) todoApagado(); modelo = m; }
  void todoApagado() { for (int i = 0; i < NV; ++i) v_[i].on = false; for (int i = 0; i < NTV; ++i) { tv_[i].id = -1; tv_[i].v.on = false; } for (int i = 0; i < NTONO; ++i) treq_[i].edad = 9; }

  // una nota (un evento de la física): suena con el cuerpo elegido
  void nota(float hz, float vel, float dur) {
    if (modelo == 0 || !(hz > 8.f)) return;
    const son::Receta& r = son::receta(modelo);
    int mejor = -1; float bq = 1e9f;
    int nv = maxVoces; if (nv < 1) nv = 1; if (nv > NV) nv = NV;
    for (int i = nv; i < NV; ++i) v_[i].on = false;
    for (int i = 0; i < nv; ++i) {
      if (!v_[i].on) { mejor = i; break; }
      float q = 0; for (int k = 0; k < r.np; ++k) q += v_[i].e[k] * v_[i].a[k];
      if (q < bq) { bq = q; mejor = i; }
    }
    iniciar(v_[mejor], r, ubicar(hz), vel, dur);
  }
  // un tono continuo de la física (id estable, altura, nivel 0..1), a tasa de control
  void tono(int id, float hz, float amp) {
    if (id < 0 || id >= NTONO || !(hz > 8.f)) return;
    if (amp < 0) amp = 0;
    if (amp > 1) amp = 1;
    Tono& q = treq_[id]; q.hz = hz; q.amp = amp; q.edad = 0;
  }
  int activas() const { int n = 0; for (int i = 0; i < NV; ++i) n += v_[i].on; for (int i = 0; i < NTV; ++i) n += (tv_[i].id >= 0 && tv_[i].v.on); return n; }

  // una muestra: entra la física (ya limitada), sale la mezcla; con modelo 0 la física pasa tal cual
  inline float process(float fis) {
    if (modelo == 0) return fis;
    if (DIV > 1) {   // a media tasa: una muestra nueva cada DIV, interpolada
      if (fase_ == 0) { yA_ = yB_; yB_ = cuerpos(); }
      const float y = yA_ + (yB_ - yA_) * ((float)(fase_ + 1) / DIV);
      if (++fase_ >= DIV) fase_ = 0;
      return lim_.process(y * 3.f + fis * fisica);
    }
    return lim_.process(cuerpos() * 3.f + fis * fisica);
  }

 private:
  float yA_ = 0, yB_ = 0; int fase_ = 0;
  // los cuerpos que suenan, con su reverberación y su compresor (a la tasa interna)
  inline float cuerpos() {
    const son::Receta& r = son::receta(modelo);
    if ((ctl_++ & 127) == 0) controlTonos(r);
    float s = 0, st = 0; int act = 0, nt = 0;
    for (int i = 0; i < NV; ++i) if (v_[i].on) { s += voz(v_[i], r); ++act; }
    for (int i = 0; i < NTV; ++i) {
      TV& t = tv_[i];
      if (t.id >= 0 && t.v.on) { t.g += (t.gT - t.g) * .0015f; st += voz(t.v, r) * t.g; ++act; ++nt; }
    }
    float objetivo = 1.f;
    if (act > 1) objetivo = 1.f / sqrtf(act * .6f);
    if (objetivo > 1.f) objetivo = 1.f;
    norma_ += (objetivo - norma_) * .002f;
    float ntf = 1.f; if (nt > 1) ntf = sqrtf((float)nt);
    const float y = (s + st * .5f / ntf) * .2f * norma_ * nivel;
    float z = rev_.process(y) * 1.1f;
    // compresor de bus: solo actúa sobre el exceso
    const float ms = z * z;
    if (ms > env2_) env2_ += (ms - env2_) * cA_; else env2_ += (ms - env2_) * cR_;
    if ((ctl_ & 15) == 0) { const float rms = sqrtf(env2_); cgT_ = 1.f; if (rms > thr_) cgT_ = powf(thr_ / rms, .75f); }
    if (cgT_ < cg_) cg_ += (cgT_ - cg_) * gA_; else cg_ += (cgT_ - cg_) * gR_;
    z *= cg_;
    return z;
  }

  struct Voz {
    bool on = false;
    float hz = 0, desde = 0, vel = 0, t = 0, holdT = 0;
    float ph[son::NP], e[son::NP], d[son::NP], a[son::NP], atkT[son::NP], fr[son::NP];
    int cc = 0; float f = 0, nf = .1f, lpk = .5f, fmAmt = 0;
    float fmPh = 0, subPh = 0, nLow = 0, nBand = 0, lp = 0, gG = 1, gT = 1, gCnt = 0, jit = 0, ruidoE = 0, ruidoD = 1, rel = 1;
    bool suelta = false;
  };
  struct Tono { float hz = 0, amp = 0, edad = 9, redoble = 0, ultHz = 0; };
  struct TV { int id = -1; Voz v; float g = 0, gT = 0; };
  static const int NTONO = 8, N_SIN = 1025;

  float sr_ = 48000, ultHz_ = 0, norma_ = 1;
  Voz v_[NV];
  Tono treq_[NTONO];
  TV tv_[NTV];
  son::Reverb rev_;
  Limitador lim_;
  float env2_ = 0, cg_ = 1, cgT_ = 1, thr_ = .15f, cA_ = .01f, cR_ = .0001f, gA_ = .01f, gR_ = .0001f;
  uint32_t ctl_ = 0, rng_ = 0x12345678u;
  float sin_[N_SIN];

  inline float uni() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return (rng_ >> 8) * (1.0f / 16777216.0f); }
  inline float bi() { return uni() * 2.f - 1.f; }
  inline float senT(float ph) const { ph -= floorf(ph); const float x = ph * (N_SIN - 1); int i = (int)x; if (i >= N_SIN - 1) i = N_SIN - 2; if (i < 0) i = 0; const float f = x - i; return sin_[i] + (sin_[i + 1] - sin_[i]) * f; }

  inline float ubicar(float hz) {
    hz *= exp2f(forma.altura / 12.f);
    if (afin) hz = afin->snapHz(hz);   // la transposición vuelve a caer en la afinación
    while (hz > 5000.f) hz *= .5f;
    while (hz < 20.f) hz *= 2.f;
    return hz;
  }
  void iniciar(Voz& o, const son::Receta& r, float hz, float vel, float dur, bool tonoSostenido = false) {
    o.on = true; o.hz = hz; o.desde = hz; if (r.porta > 0 && ultHz_ > 0) o.desde = ultHz_; ultHz_ = hz;
    o.vel = vel; o.t = 0; o.suelta = false; o.lp = 0; o.gG = 1; o.gT = 1; o.gCnt = 0; o.jit = 0;
    const float atkM = exp2f((forma.ataque - .5f) * 8.f), decM = exp2f((forma.caida - .5f) * 6.f);
    const float cuerpoAmp = .25f + 1.5f * forma.cuerpo, cuerpoDec = .5f + forma.cuerpo, tilt = forma.masa;
    o.holdT = 0.f;
    if (tonoSostenido) o.holdT = 1e9f; else if (r.sostenido) o.holdT = son::clampf(dur, .08f, 3.f);
    for (int k = 0; k < r.np; ++k) {
      float n = r.ratio[k]; if (n < 1.f) n = 1.f;
      o.ph[k] = uni(); o.fr[k] = r.ratio[k];
      float ca = 1.f; if (k) ca = cuerpoAmp;
      float cd = 1.f; if (k) cd = cuerpoDec;
      o.a[k] = r.amp[k] * ca / powf(n, tilt * 1.2f);
      o.atkT[k] = son::clampf(r.atk * atkM * (1.f + r.escalon * k * 20.f), .0005f, 2.5f);
      const float tau = son::clampf(r.tau * decM * r.dec[k] * cd, .01f, 30.f);
      o.d[k] = 1.f; if (!r.sostenido) o.d[k] = expf(-1.f / (tau * sr_));
      o.e[k] = 1.f;
    }
    o.rel = expf(-1.f / (son::clampf(r.tau * decM, .01f, 20.f) * sr_));
    float rd = r.ruidoDec; if (!r.sostenido) rd *= atkM;
    o.ruidoE = 1.f; o.ruidoD = expf(-1.f / (son::clampf(rd, .001f, 2.f) * sr_));
    o.nLow = o.nBand = 0; o.cc = 0; o.f = hz; o.fmPh = 0;
    control(o, r, 0);
  }

  void controlTonos(const son::Receta& r) {
    const float dtc = 128.f / sr_;
    int top[NTV]; float ta[NTV]; int nt = 0;
    for (int i = 0; i < NTONO; ++i) {
      Tono& q = treq_[i]; q.edad += dtc;
      float a = q.amp; if (q.edad > .3f) a = 0.f;
      if (a < .03f) continue;
      if (nt < NTV) { top[nt] = i; ta[nt++] = a; continue; }
      int mi = 0; for (int k = 1; k < NTV; ++k) if (ta[k] < ta[mi]) mi = k;
      if (a > ta[mi]) { top[mi] = i; ta[mi] = a; }
    }
    if (r.sostenido) {
      // cuerpos sostenidos: una voz por tono, que sigue su altura y su nivel
      for (int j = 0; j < NTV; ++j) { TV& t = tv_[j]; bool sigue = false; for (int k = 0; k < nt; ++k) if (top[k] == t.id) sigue = true; if (!sigue) t.gT = 0; }
      for (int k = 0; k < nt; ++k) {
        const int id = top[k]; TV* t = nullptr;
        for (int j = 0; j < NTV; ++j) if (tv_[j].id == id) t = &tv_[j];
        if (!t) for (int j = 0; j < NTV; ++j) if (tv_[j].id < 0 || (!tv_[j].v.on && tv_[j].g < 1e-3f)) { t = &tv_[j]; t->id = id; iniciar(t->v, r, ubicar(treq_[id].hz), 1.f, 0, true); t->g = 0; break; }
        if (!t) continue;
        t->gT = ta[k]; t->v.hz += (ubicar(treq_[id].hz) - t->v.hz) * .25f;
      }
      for (int j = 0; j < NTV; ++j) { TV& t = tv_[j]; if (t.id >= 0 && t.gT == 0 && t.g < 1e-3f) { t.id = -1; t.v.on = false; } }
    } else {
      // cuerpos que se golpean o se pulsan: el tono se vuelve redoble (más denso cuanto más fuerte)
      for (int k = 0; k < nt; ++k) {
        Tono& q = treq_[top[k]];
        q.redoble -= dtc;
        float cents = 1e9f; if (q.ultHz > 0) cents = fabsf(1200.f * log2f(q.hz / q.ultHz));
        if (q.redoble <= 0 || cents > 40.f) {
          nota(q.hz, .2f + .6f * ta[k], .3f);
          q.redoble = (1.5f - 1.3f * ta[k]) * (.8f + .4f * uni()); q.ultHz = q.hz;
        }
      }
    }
  }

  // tasa de control (cada 16 muestras): altura, grano, filtros
  inline void control(Voz& o, const son::Receta& r, float dtc) {
    float semis = o.jit;
    if (r.glide != 0) semis += r.glide * expf(-o.t / r.glideT);
    if (r.vib > 0) { float en = o.t / .3f; if (en > 1.f) en = 1.f; semis += (r.vib / 100.f) * senT(r.vibRate * o.t) * en; }
    float f = o.hz;
    if (r.porta > 0 && o.t < r.porta) f = o.desde + (o.hz - o.desde) * (o.t / r.porta);
    o.f = f * exp2f(semis / 12.f);
    if (forma.grano > .001f) {
      o.gCnt -= dtc;
      if (o.gCnt <= 0) { o.gCnt = (.01f + .045f * (1 - forma.grano)) * (.6f + .8f * uni()); o.gT = 1.f - forma.grano * .9f * uni(); o.jit = forma.grano * .3f * bi(); }
    }
    if (r.ruido > 0) { const float fc = fminf(o.f * r.ruidoRatio, sr_ * .15f); o.nf = 2.f * senT(.5f * fc / sr_); }
    const float corte = fminf(o.f * (1.5f + 26.f * (1 - forma.masa) * (1 - forma.masa)), sr_ * .45f);
    o.lpk = 1.f - expf(-TWO_PI_F * corte / sr_);
    o.fmAmt = 0.f; if (r.fm > 0) o.fmAmt = r.fm * expf(-o.t / r.fmDec) * .159f;
  }
  inline float voz(Voz& o, const son::Receta& r) {
    const float dt = 1.f / sr_;
    if ((o.cc++ & 15) == 0) control(o, r, 16.f * dt);
    o.t += dt;
    if (!o.suelta && o.t >= o.holdT && (r.sostenido || o.holdT > 0)) o.suelta = true;
    const float f = o.f;
    float s = 0, env0 = 0, mod = 0;
    if (o.fmAmt > 0) { mod = senT(o.fmPh) * o.fmAmt; o.fmPh += f * r.fmRatio * dt; if (o.fmPh >= 1) o.fmPh -= 1; }
    const float nyq = sr_ * .45f;
    for (int k = 0; k < r.np; ++k) {
      if (o.suelta) o.e[k] *= o.rel; else o.e[k] *= o.d[k];
      float ek = o.e[k];
      if (o.t < o.atkT[k]) ek *= o.t / o.atkT[k];
      if (k == 0) env0 = ek;
      const float fk = f * o.fr[k];
      if (fk >= nyq || ek * o.a[k] < 1e-4f) continue;
      o.ph[k] += fk * dt; if (o.ph[k] >= 1) o.ph[k] -= 1;
      float ph = o.ph[k]; if (k == 0) ph += mod;
      s += senT(ph) * o.a[k] * ek;
    }
    if (r.ruido > 0) {
      float lv = env0;
      if (!(r.vozDeRuido || r.sostenido)) { o.ruidoE *= o.ruidoD; lv = o.ruidoE; }
      if (lv > 1e-4f) {
        const float q = 1.f / r.ruidoQ, x = bi(), hi = x - o.nLow - q * o.nBand;
        o.nBand += o.nf * hi; o.nLow += o.nf * o.nBand;
        float g = .5f + forma.grano; if (r.vozDeRuido) g = 1.f;
        s += o.nBand * r.ruido * lv * g;
      }
    }
    if (forma.grano > .001f) { o.gG += (o.gT - o.gG) * .02f; s = s * o.gG + bi() * forma.grano * .06f * env0; }
    if (r.zumbido > 0) { const float bz = r.zumbido * (.5f + forma.grano); s = s * (1 - bz * .5f) + son::softclip(s * (2.f + 6.f * bz)) * bz * .35f; }
    if (forma.masa > .55f) { o.subPh += f * .5f * dt; if (o.subPh >= 1) o.subPh -= 1; s += senT(o.subPh) * (forma.masa - .55f) * 1.4f * env0; }
    o.lp += (s - o.lp) * o.lpk;
    if ((o.suelta || !r.sostenido) && o.t > o.atkT[0] + .01f && env0 < 2e-4f) o.on = false;
    return o.lp * o.vel;
  }
};

}  // namespace espectros
