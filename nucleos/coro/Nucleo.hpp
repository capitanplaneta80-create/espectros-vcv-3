// Nucleo.hpp — CORO · un coro de insectos que canta en escalas no temperadas y se reparte el espectro
// Núcleo compartido (sin dependencias de plataforma): VCV Rack, MetaModule, Daisy y Cardputer.
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Ocho insectos, cada uno con su propio ritmo de canto. Tres comportamientos reales de los coros de
// grillos, cigarras y luciérnagas hacen la música:
//   · sincronía (modelo de Kuramoto): con ACOPLE bajo cada insecto canta a su tiempo; al subirlo
//     los ritmos se atraen hasta cantar juntos. El parámetro de orden r (0–1) mide cuánto.
//   · nicho acústico: cada insecto escucha (la mezcla del modular y a los demás) y busca una altura
//     libre del espectro, o calla y espera su turno, para no taparse.
//   · susto: un golpe fuerte en el oído calla al coro; luego vuelve a empezar casi al unísono y se
//     va abriendo de nuevo.
// Las alturas nacen en los grados de una afinación (comun/Afinaciones.hpp o un archivo Scala). En
// «Nativa» cantan la serie armónica de BASE.
//
// Además trae un CALIBRADOR para voces físicas: manda notas de prueba a cada salida, escucha la voz
// (detector de altura YIN), y ajusta una recta por voz. Así la microtonalidad llega afinada al modular.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "../comun/Salida.hpp"
#include "../comun/Afin.hpp"

namespace coro {

using namespace espectros;

static const int NI = 8;             // insectos (voces)
static const int NB = 16;            // bandas del oído: 40 Hz – 5 kHz
static const int MAXCAND = 64;
static const float C4_HZ = 261.6256f;
static const float BANDA_LO = 40.f, BANDA_HI = 5000.f;

// generador propio y reproducible (regla 6 del contrato)
struct Azar {
  uint32_t s = 0x9e3779b9u;
  inline uint32_t sig() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  inline float uni() { return (sig() >> 8) * (1.0f / 16777216.0f); }
  inline float bi() { return uni() * 2.f - 1.f; }
};

inline int bandaDe(float hz) {
  if (!(hz > BANDA_LO)) return 0;
  const int b = (int)(log2f(hz / BANDA_LO) / log2f(BANDA_HI / BANDA_LO) * NB);
  return b < 0 ? 0 : (b >= NB ? NB - 1 : b);
}
inline float centroBanda(int b) { return BANDA_LO * exp2f((b + 0.5f) / NB * log2f(BANDA_HI / BANDA_LO)); }

struct PasoBanda {   // biquad paso banda (ganancia 1 en el pico)
  float b0 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  void set(float sr, float fc, float q) {
    const float w = TWO_PI_F * fc / sr, c = cosf(w), s = sinf(w), al = s / (2 * q), a0 = 1 + al;
    b0 = al / a0; b2 = -al / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0; z1 = z2 = 0;
  }
  inline float process(float x) { const float y = b0 * x + z1; z1 = -a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};

struct Insecto {
  float fase = 0, omegaRel = 1, home = 0, deriva = 0, rasp = 30, pan = 0;
  // la nota y su compuerta
  float nota = 0;          // octavas respecto de C4 (0 = C4)
  float hz = 220;
  float vel = 0;
  float gateResta = 0;     // segundos que le quedan a la compuerta
  int hueco = 0;           // ticks de control en bajo antes de volver a subir (redisparo)
  uint32_t cantos = 0;
  float callado = 0;       // segundos desde que calló por el nicho (para la pantalla)
  // voz interna: estridulación (portadora × tren de pulsos del élitro)
  float vf = 0, rf = 0, env = 0, ataque = 0, dec = 0.999f;
};

// ============================================================ detector de altura (YIN)
// diezma ×4, ventana de 512 muestras, retardos de 3 a 300 (≈ 40 Hz – 4 kHz a 48 kHz)
struct Detector {
  static const int FR = 1024, W = 512, TMAX = 300, DEC = 4;
  float ring[FR] = {}, an[FR] = {}, d[TMAX + 1] = {};
  int pos = 0, nuevas = 0, cnt = 0, tau = 0;
  bool analizando = false;
  float sr = 48000, lp1z1 = 0, lp1z2 = 0, lp2z1 = 0, lp2z2 = 0;
  float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  float acum = 0, energia = 0;
  // última lectura
  float hz = 0, confianza = 0; uint32_t lecturas = 0;

  void init(float sr_) {
    sr = sr_;
    const float fc = 0.42f * sr / (2 * DEC), w = TWO_PI_F * fc / sr, c = cosf(w), s = sinf(w), al = s / (2 * 0.7071f), a0 = 1 + al;
    b0 = (1 - c) * 0.5f / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    memset(ring, 0, sizeof ring); pos = nuevas = cnt = 0; analizando = false; hz = confianza = 0;
    lp1z1 = lp1z2 = lp2z1 = lp2z2 = 0;
  }
  inline float lp(float x, float& z1, float& z2) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }

  void process(float x) {
    const float y = lp(lp(x, lp1z1, lp1z2), lp2z1, lp2z2);
    if (++cnt >= DEC) {
      cnt = 0;
      ring[pos] = y; if (++pos >= FR) pos = 0;
      if (++nuevas >= W / 2 && !analizando) {
        nuevas = 0;
        for (int i = 0; i < FR; ++i) an[i] = ring[(pos + i) % FR];
        energia = 0; for (int i = 0; i < W; ++i) energia += an[i] * an[i];
        analizando = true; tau = 1; acum = 0; d[0] = 0;
      }
    }
    if (analizando) {   // un retardo por muestra: el costo queda repartido
      float s = 0; const float* p = an; const float* q = an + tau;
      for (int j = 0; j < W; ++j) { const float e = p[j] - q[j]; s += e * e; }
      d[tau] = s;
      if (++tau > TMAX) { terminar(); analizando = false; }
    }
  }
  void terminar() {
    const float rms = sqrtf(energia / W);
    if (rms < 2e-3f) { hz = 0; confianza = 0; ++lecturas; return; }
    // diferencia normalizada acumulada
    float suma = 0; int mejor = -1; float vmin = 1e9f;
    static const int TMIN = 3;
    float cm[TMAX + 1]; cm[0] = 1;
    for (int t = 1; t <= TMAX; ++t) { suma += d[t]; cm[t] = d[t] * t / (suma + 1e-12f); }
    for (int t = TMIN; t <= TMAX; ++t) {
      if (cm[t] < 0.15f) { while (t + 1 <= TMAX && cm[t + 1] < cm[t]) ++t; mejor = t; break; }
      if (cm[t] < vmin) { vmin = cm[t]; mejor = t; }
    }
    if (mejor < TMIN || mejor >= TMAX) { hz = 0; confianza = 0; ++lecturas; return; }
    float t = (float)mejor;
    const float a = cm[mejor - 1], b = cm[mejor], c = cm[mejor + 1], den = a - 2 * b + c;
    if (fabsf(den) > 1e-9f) t += 0.5f * (a - c) / den;
    hz = sr / DEC / t;
    confianza = 1.f - (b < 0 ? 0 : (b > 1 ? 1 : b));
    ++lecturas;
  }
};

// ============================================================ calibrador de voces físicas
// Trabaja en «voltios nominales» (1 V/oct): el adaptador los saca tal cual mientras calibra.
// Resultado por voz: altura en octavas respecto de C4 = a + b·V. Para tocar la octava o: V = (o − a)/b.
struct Calibrador {
  enum Estado : int { QUIETO = 0, ESPERA, SUENA, LISTO };
  enum Resultado : int { SIN_CALIBRAR = 0, AFINADA, SIN_SENAL, NO_SIGUE };
  static const int NP = 4, NMED = 24;
  float puntos[NP] = {0.f, 0.7f, 1.4f, 2.1f};
  float a[NI] = {}, b[NI] = {1, 1, 1, 1, 1, 1, 1, 1};
  int resultado[NI] = {};
  float errorCents[NI] = {};     // error máximo de la recta después del ajuste
  int estado = QUIETO, voz = -1, punto = 0;
  uint32_t mascara = 0;
  float t = 0, med[NMED] = {}; int nm = 0;
  float medido[NP] = {}; bool valido[NP] = {};
  uint32_t lecturaVista = 0;
  float ultimoHz = 0;

  bool activo() const { return estado == ESPERA || estado == SUENA; }
  bool calibrada(int i) const { return resultado[i] == AFINADA; }
  float volts(int i, float oct) const { return calibrada(i) ? (oct - a[i]) / b[i] : oct; }
  float voltPrueba() const { return puntos[punto < NP ? punto : NP - 1]; }
  bool gatePrueba() const { return estado == SUENA && t < 0.55f; }
  void borrar(int i) { a[i] = 0; b[i] = 1; resultado[i] = SIN_CALIBRAR; errorCents[i] = 0; }

  void iniciar(uint32_t mask) {
    mascara = mask; voz = -1; estado = LISTO;
    siguienteVoz();
  }
  void abortar() { estado = QUIETO; voz = -1; }
  void siguienteVoz() {
    for (int i = voz + 1; i < NI; ++i) if (mascara & (1u << i)) { voz = i; punto = 0; empezarPunto(); return; }
    estado = QUIETO; voz = -1;
  }
  void empezarPunto() { estado = ESPERA; t = 0; nm = 0; }

  void paso(float dt, const Detector& det) {
    if (!activo()) return;
    t += dt;
    if (estado == ESPERA) { if (t >= 0.18f) { estado = SUENA; t = 0; lecturaVista = det.lecturas; } return; }
    // SUENA: la voz está disparada; se leen alturas entre 0,1 y 0,5 s
    if (det.lecturas != lecturaVista) {
      lecturaVista = det.lecturas;
      if (t > 0.1f && t < 0.52f && det.confianza > 0.75f && det.hz > 20.f && nm < NMED) { med[nm++] = det.hz; ultimoHz = det.hz; }
    }
    if (t >= 0.7f) {
      if (nm >= 2) {
        // mediana
        for (int i = 1; i < nm; ++i) { const float v = med[i]; int j = i - 1; while (j >= 0 && med[j] > v) { med[j + 1] = med[j]; --j; } med[j + 1] = v; }
        medido[punto] = log2f(med[nm / 2] / C4_HZ); valido[punto] = true;
      } else valido[punto] = false;
      if (++punto >= NP) { ajustar(voz); siguienteVoz(); }
      else empezarPunto();
    }
  }

  void ajustar(int i) {
    bool usar[NP];
    int n = 0;
    for (int k = 0; k < NP; ++k) { usar[k] = valido[k]; n += usar[k]; }
    if (n < 2) { resultado[i] = SIN_SENAL; return; }
    // errores de octava del detector: alinear cada lectura a la octava que predice la vecina
    for (int pasada = 0; pasada < 2; ++pasada) {
      float A = 0, B = 1;
      recta(usar, A, B);
      for (int k = 0; k < NP; ++k) if (usar[k]) {
        const float pred = A + B * puntos[k];
        float r = medido[k] - pred;
        const float sal = roundf(r);   // salto de octava entero
        if (fabsf(sal) >= 1.f && fabsf(r - sal) < 0.25f) medido[k] -= sal;
      }
    }
    float A = 0, B = 1;
    recta(usar, A, B);
    // descarta el punto peor si se aleja más de un cuarto de octava
    if (n >= 3) {
      int peor = -1; float pe = 0;
      for (int k = 0; k < NP; ++k) if (usar[k]) { const float e = fabsf(medido[k] - (A + B * puntos[k])); if (e > pe) { pe = e; peor = k; } }
      if (pe > 0.25f) { usar[peor] = false; recta(usar, A, B); }
    }
    float em = 0;
    for (int k = 0; k < NP; ++k) if (usar[k]) em = fmaxf(em, fabsf(medido[k] - (A + B * puntos[k])));
    if (!(B > 0.5f && B < 1.8f)) { resultado[i] = NO_SIGUE; return; }
    a[i] = A; b[i] = B; errorCents[i] = em * 1200.f; resultado[i] = AFINADA;
  }
  void recta(const bool* usar, float& A, float& B) const {
    float sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    for (int k = 0; k < NP; ++k) if (usar[k]) { sx += puntos[k]; sy += medido[k]; sxx += puntos[k] * puntos[k]; sxy += puntos[k] * medido[k]; ++n; }
    const float den = n * sxx - sx * sx;
    if (n < 2 || fabsf(den) < 1e-9f) { A = n ? sy / n : 0; B = 1; return; }
    B = (n * sxy - sx * sy) / den; A = (sy - B * sx) / n;
  }
};

// ============================================================ el coro
class Nucleo {
 public:
  // ---- parámetros (unidades musicales)
  float tempoHz = 1.2f;      // ritmo medio de canto (0,1–8 cantos por segundo)
  float acople = 0.25f;      // 0 = cada uno a su tiempo · 1 = sincronía
  float dispersion = 0.4f;   // diferencia entre los ritmos propios (0–1)
  float densidad = 0.75f;    // probabilidad de cantar en cada ciclo
  float nicho = 0.5f;        // 0 = ignoran lo que oyen · 1 = buscan siempre una banda libre
  float registro = 2.f;      // octavas que abarca el coro, del grave al agudo
  float baseHz = 110.f;      // el más grave; raíz de la afinación
  float duracion = 0.35f;    // compuerta como fracción del ciclo de cada insecto
  float nivel = 1.f;
  int voces = 8;
  bool susto = true;
  Afin afin;                 // la escribe el adaptador (raizHz = baseHz)

  // ---- lecturas
  Insecto ins[NI];
  float orden = 0, faseMedia = 0;   // parámetro de orden de Kuramoto
  uint32_t pulsos = 0;              // vueltas de la fase media: el reloj del coro
  float oido[NB] = {}, coro[NB] = {}, nivelOido = 0;
  bool asustado = false; float sustoResta = 0; uint32_t sustos = 0;
  double tiempo = 0;

  void init(float sr_, uint32_t semilla = 0x5eed1234u) {
    sr = sr_;
    azar.s = semilla ? semilla : 1;
    const float q = 2.2f;
    for (int b = 0; b < NB; ++b) { bp[b].set(sr, centroBanda(b), q); envB[b] = 0; }
    salL.init(sr); salR.init(sr);
    det.init(sr);
    for (int i = 0; i < NI; ++i) {
      Insecto& s = ins[i];
      s = Insecto();
      s.omegaRel = azar.bi();
      s.home = NI > 1 ? (float)i / (NI - 1) : 0.f;
      s.rasp = 16.f + 60.f * azar.uni();
      s.pan = (i % 2 ? 1.f : -1.f) * (0.25f + 0.6f * (float)(i / 2) / (NI / 2));
      s.fase = azar.uni();
    }
    // orden de los registros barajado: el insecto 1 no es siempre el más grave
    for (int i = NI - 1; i > 0; --i) { const int j = (int)(azar.uni() * (i + 1)) % (i + 1); const float h = ins[i].home; ins[i].home = ins[j].home; ins[j].home = h; }
    kc = 0; envRap = envLen = 0; tiempo = 0; mediaPrev = 0; refractario = 0; asustado = false;
    kDiv = 32; dtc = kDiv / sr;
    relojPeriodo = 0; desdeReloj = 1e9f;
  }

  // ---- gestos
  void sacudir() { for (int i = 0; i < NI; ++i) ins[i].fase = azar.uni(); }
  void reloj() {   // pulso externo: el tempo del coro lo sigue
    if (desdeReloj > 0.02f && desdeReloj < 20.f) relojPeriodo = relojPeriodo > 0 ? relojPeriodo * 0.6f + desdeReloj * 0.4f : desdeReloj;
    desdeReloj = 0;
  }
  bool relojActivo() const { return relojPeriodo > 0 && desdeReloj < 4.f * relojPeriodo + 0.5f; }
  float tempoEfectivo() const { return relojActivo() ? 1.f / relojPeriodo : tempoHz; }

  // compuerta del insecto i (la lee el adaptador en cada muestra)
  bool gate(int i) const { return ins[i].gateResta > 0 && ins[i].hueco == 0; }

  // ---- una muestra. oidoIn: lo que escucha el coro, normalizado (±1 ≈ ±5 V). calIn: la voz que se calibra.
  void process(float oidoIn, float calIn, float& l, float& r) {
    // oído: bandas y envolventes
    for (int b = 0; b < NB; ++b) { const float y = bp[b].process(oidoIn); envB[b] += (y * y - envB[b]) * 0.0004f; }
    const float a2 = oidoIn * oidoIn;
    envRap += (a2 - envRap) * 0.004f;      // ~5 ms
    envLen += (a2 - envLen) * 0.00004f;    // ~500 ms
    if (cal.activo()) det.process(calIn);

    if (++kc >= kDiv) { kc = 0; control(); }

    // voces internas: estridulación
    float sl = 0, srr = 0;
    for (int i = 0; i < voces && i < NI; ++i) {
      Insecto& s = ins[i];
      if (s.env < 1e-4f && s.ataque <= 0) continue;
      if (s.ataque > 0) { s.env += s.ataque; if (s.env >= s.vel) { s.env = s.vel; s.ataque = 0; } }
      else s.env *= s.dec;
      s.vf += s.hz / sr; if (s.vf >= 1) s.vf -= 1;
      s.rf += s.rasp / sr; if (s.rf >= 1) s.rf -= 1;
      const float pul = sinf(PI_F * s.rf);
      const float x = sinf(TWO_PI_F * s.vf) * (0.25f + 0.75f * pul * pul) * s.env;
      const float pr = 0.5f + 0.5f * s.pan;
      sl += x * (1 - pr); srr += x * pr;
    }
    l = salL(sl * 0.55f * nivel);
    r = salR(srr * 0.55f * nivel);
  }

  Calibrador cal;
  Detector det;

 private:
  float sr = 48000, dtc = 32.f / 48000.f;
  int kc = 0, kDiv = 32;
  Azar azar;
  PasoBanda bp[NB];
  float envB[NB] = {};
  float envRap = 0, envLen = 0;
  Salida salL, salR;
  float mediaPrev = 0, refractario = 0;
  float relojPeriodo = 0, desdeReloj = 1e9f;

  float ocupacion(float hz, int yo) const {
    const int b = bandaDe(hz);
    float o = oido[b] + 0.4f * coro[b];
    if (b > 0) o += 0.2f * (oido[b - 1] + 0.4f * coro[b - 1]);
    if (b < NB - 1) o += 0.2f * (oido[b + 1] + 0.4f * coro[b + 1]);
    (void)yo;
    return o > 1.f ? 1.f : o;
  }

  // la altura del próximo canto: cerca de su registro, en la afinación, en una banda libre
  float elegir(int i, float& ocup) {
    Insecto& s = ins[i];
    s.deriva = s.deriva * 0.92f + 0.07f * azar.bi();
    if (s.deriva > 0.3f) s.deriva = 0.3f; else if (s.deriva < -0.3f) s.deriva = -0.3f;
    const float lbase = log2f(baseHz);
    const float c = lbase + s.home * registro + s.deriva;     // octavas absolutas (log2 Hz)
    const float ancho = 0.55f;
    float cand[MAXCAND]; int nc = 0;
    if (afin.n > 0) {
      const float lr = log2f(afin.raizHz), per = afin.periodo / 1200.f;
      const int k0 = (int)floorf((c - ancho - lr) / per) - 1, k1 = (int)ceilf((c + ancho - lr) / per) + 1;
      for (int k = k0; k <= k1 && nc < MAXCAND; ++k)
        for (int g = 0; g < afin.n && nc < MAXCAND; ++g) {
          const float o = lr + k * per + afin.cents[g] / 1200.f;
          if (o >= c - ancho && o <= c + ancho) cand[nc++] = o;
        }
    } else {   // nativa: la serie armónica de BASE
      for (int m = 1; m <= 96 && nc < MAXCAND; ++m) { const float o = lbase + log2f((float)m); if (o >= c - ancho && o <= c + ancho) cand[nc++] = o; if (o > c + ancho) break; }
    }
    if (nc == 0) { ocup = ocupacion(exp2f(c), i); return c; }
    float mejor = c, pm = -1e9f, om = 0;
    for (int k = 0; k < nc; ++k) {
      const float hz = exp2f(cand[k]);
      const float oc = ocupacion(hz, i);
      const float p = -fabsf(cand[k] - c) * 2.f - nicho * 3.f * oc + 0.6f * azar.uni();
      if (p > pm) { pm = p; mejor = cand[k]; om = oc; }
    }
    ocup = om;
    return mejor;
  }

  void cantar(int i) {
    Insecto& s = ins[i];
    if (azar.uni() > densidad) return;
    float oc = 0;
    const float o = elegir(i, oc);
    if (azar.uni() < nicho * oc * 0.85f) { s.callado = 0.f; return; }   // espera su turno
    float hz = exp2f(o);
    if (hz < 16.f) hz = 16.f; else if (hz > 12000.f) hz = 12000.f;
    s.hz = hz;
    s.nota = log2f(hz / C4_HZ);
    s.vel = 0.55f + 0.45f * azar.uni() * (1.f - 0.5f * oc);
    const float periodo = 1.f / fmaxf(0.05f, tempoEfectivo() * (1.f + dispersion * 0.5f * s.omegaRel));
    float g = duracion * periodo;
    if (g < 0.008f) g = 0.008f; else if (g > 4.f) g = 4.f;
    if (s.gateResta > 0) s.hueco = 2;
    s.gateResta = g;
    s.cantos++;
    s.callado = -1.f;
    // voz interna
    s.ataque = s.vel / (0.004f * sr);
    s.dec = expf(-1.f / (fmaxf(0.03f, g * 1.4f) * sr * 0.35f));
    coro[bandaDe(hz)] += 0.6f;
  }

  void control() {
    const float dt = dtc;
    tiempo += dt;
    desdeReloj += dt;
    afin.raizHz = baseHz;

    // oído: bandas normalizadas a la más fuerte, con umbral absoluto
    float mx = 1e-9f;
    for (int b = 0; b < NB; ++b) mx = fmaxf(mx, envB[b]);
    nivelOido = sqrtf(envLen);
    const float pres = fminf(1.f, sqrtf(mx) / 0.03f);   // ~ −30 dB: debajo, el oído está en silencio
    // contraste: solo cuentan las bandas dominantes
    for (int b = 0; b < NB; ++b) { const float q = envB[b] / mx, v = pres * q * q; oido[b] += (v - oido[b]) * 0.08f; }
    for (int b = 0; b < NB; ++b) coro[b] *= expf(-dt / 0.6f);

    // susto: un golpe mucho más fuerte que el fondo
    if (refractario > 0) refractario -= dt;
    if (susto && !asustado && refractario <= 0 && envRap > 0.02f && envRap > 8.f * envLen + 0.004f) {
      asustado = true; sustoResta = 0.7f + 1.6f * azar.uni(); sustos++;
      for (int i = 0; i < NI; ++i) ins[i].gateResta = 0;
    }
    if (asustado) {
      sustoResta -= dt;
      if (sustoResta <= 0) {   // vuelven casi juntos
        asustado = false; refractario = 3.f;
        const float f0 = azar.uni();
        for (int i = 0; i < NI; ++i) ins[i].fase = f0 + 0.12f * azar.uni();
      }
    }

    // calibración: el coro calla mientras tanto
    if (cal.activo()) {
      cal.paso(dt, det);
      for (int i = 0; i < NI; ++i) { ins[i].gateResta = 0; ins[i].hueco = 0; }
      return;
    }

    // Kuramoto
    const int na = voces < 1 ? 1 : (voces > NI ? NI : voces);
    float cx = 0, cy = 0;
    for (int i = 0; i < na; ++i) { cx += cosf(TWO_PI_F * ins[i].fase); cy += sinf(TWO_PI_F * ins[i].fase); }
    cx /= na; cy /= na;
    orden = sqrtf(cx * cx + cy * cy);
    float psi = atan2f(cy, cx) / TWO_PI_F; if (psi < 0) psi += 1.f;
    if (orden > 0.25f && mediaPrev > 0.75f && psi < 0.25f) pulsos++;
    mediaPrev = psi; faseMedia = psi;
    const float tempo = tempoEfectivo();
    const float K = acople * 1.3f * tempo;
    for (int i = 0; i < na; ++i) {
      Insecto& s = ins[i];
      const float w = tempo * (1.f + dispersion * 0.5f * s.omegaRel);
      // forma de campo medio: K·r·sin(ψ − φ)
      const float acop = K * orden * sinf(TWO_PI_F * (psi - s.fase));
      s.fase += (w + acop) * dt;
      if (s.fase >= 1.f) { s.fase -= floorf(s.fase); if (!asustado) cantar(i); }
      else if (s.fase < 0) s.fase += 1.f;
    }
    for (int i = 0; i < NI; ++i) {
      Insecto& s = ins[i];
      if (s.hueco > 0) s.hueco--;
      else if (s.gateResta > 0) s.gateResta -= dt;
      if (s.callado >= 0) s.callado += dt;
      if (i >= na) s.gateResta = 0;
    }
  }
};

}  // namespace coro
