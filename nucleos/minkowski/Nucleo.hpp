// Nucleo.hpp — MINKOWSKI · síntesis por la geometría del espaciotiempo
// Núcleo compartido (sin dependencias de plataforma): VCV Rack, MetaModule, Daisy y el Cardputer.
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Unidades: c = 1, distancias en segundos-luz (ls), tiempos en segundos.
// Un anillo de 12 ls contiene relojes en reposo que emiten ticks (eventos). El observador viaja a velocidad β y
// solo oye un evento cuando este cruza su cono de luz pasado (ds² = 0). Todo se calcula con tiempos retardados
// exactos: el Doppler relativista D = √((1+β)/(1−β)) aparece solo, medido como d(t_ret)/dτ, sin fórmula impuesta.
//
//  INTERVALOS   altura y ritmo de lo que llega (Doppler): acercarse sube, alejarse baja
//  HIPÉRBOLAS   altura propia de cada reloj (invariante); los drones siguen el intervalo ds² al próximo tick
//  GEMELOS      paradoja de los gemelos: el reloj de casa y el del viajero, recibido por luz; al reencontrarse,
//               un acorde con la razón de edades 1/γ
//
// Con β ARMÓNICAS, β se ajusta a (n²−1)/(n²+1): el Doppler es exactamente n (5:4, 4:3, 3:2, 2:1, 3:1).
// Basado en SpacetimeEngine.h de la suite ESPECTROS.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "../comun/Salida.hpp"
#include "../comun/Afin.hpp"

namespace mink {

using espectros::Afin;
using espectros::Salida;
using espectros::TWO_PI_F;

enum Modo : uint8_t { INTERVALOS = 0, HIPERBOLAS = 1, GEMELOS = 2, N_MODOS };

static const float ANILLO = 12.0f;   // circunferencia del universo (ls)
static const int MAXF = 8;           // relojes en el anillo
static const int N_ARMONICAS = 6;
// β = (n²−1)/(n²+1) da D = n: 1 · 5:4 · 4:3 · 3:2 · 2:1 · 3:1
static const float BETA_ARMONICA[N_ARMONICAS] = {0.0f, 9.0f / 41.0f, 7.0f / 25.0f, 5.0f / 13.0f, 0.6f, 0.8f};
static const char* const RAZON_ARMONICA[N_ARMONICAS] = {"1:1", "5:4", "4:3", "3:2", "2:1", "3:1"};

static inline float envolverAnillo(float x) { return x - ANILLO * floorf(x / ANILLO); }
static inline float envolverMedio(float x) { return x - ANILLO * floorf((x + 0.5f * ANILLO) / ANILLO); }

// β pedida → la β armónica más cercana (con su signo)
static inline float betaArmonica(float b, int* indice = nullptr) {
  const float a = fabsf(b);
  int mejor = 0; float d = 9.f;
  for (int i = 0; i < N_ARMONICAS; ++i) { const float e = fabsf(a - BETA_ARMONICA[i]); if (e < d) { d = e; mejor = i; } }
  if (indice) *indice = mejor;
  return b < 0 ? -BETA_ARMONICA[mejor] : BETA_ARMONICA[mejor];
}

struct Fuente {
  float x = 0, periodo = 1, fase0 = 0, cents = 0;   // posición en el anillo, periodo y fase de su reloj, altura propia
  double ultimoN = -1e12, tretPrev = 0;
  float D = 1, s2 = 0, r = 0, flash = 0;            // Doppler medido, intervalo al próximo tick, posición relativa
  float dHz = 220, dObj = 220, dFase = 0;           // dron
  // instante (de laboratorio) del tick n de este reloj
  double instanteTick(double n) const { return (n - fase0) * periodo; }
};

class Nucleo {
 public:
  static constexpr int TAB = 1024;
  static constexpr int NPULSOS = 12;
  static constexpr int MAX_NOTAS = 12;
  static constexpr float REPOSO = 4.0f;   // s de reposo entre viajes de los gemelos
  static constexpr float FTICK = 2.0f;    // Hz de los relojes CASA y PROPIO

  // ---- controles
  int modo = INTERVALOS;
  int fuentes = 6;                 // 1–8 relojes en el anillo
  float betaObj = 0.38f;           // −0.97…0.97: velocidad pedida
  bool armonicas = true;           // ajustar β a Doppler racionales
  float inercia = 1.5f;            // s: constante de tiempo de la aceleración
  float viaje = 16.f;              // s de casa que dura el viaje de los gemelos
  float tiempo = 1.f;              // escala del tiempo físico (0 = congelado)
  float baseHz = 220.f;            // raíz de la afinación y altura del reloj 0
  float decaimiento = 0.45f;       // s: resonancia de cada tick
  float drones = 0.6f;             // nivel de los drones (0 = sin drones)
  float otraParte = 0.6f;          // nivel del ruido «en otra parte» (eventos ya ocurridos que aún no se oyen)
  float nivel = 1.f;
  Afin afin;                       // afinación: grados de los relojes y atracción del Doppler

  // ---- lecturas
  float beta = 0, gamma = 1;       // β viva (con inercia) y γ
  double tObs = 0, tauObs = 0;     // tiempo de laboratorio y tiempo propio del observador
  float xObs = 0;
  Fuente f[MAXF];
  float enOtraParte = 0;           // cuántos ticks ya pasaron en mi presente pero no me han llegado
  // gemelos
  double tc = 0;
  float betaViaje = 0.6f, tViaje = 16.f, tauRecibido = 0, tauViajero = 0, Dgem = 1;
  bool reencuentro = false;
  uint32_t ticksCasa = 0, ticksPropio = 0, ciclos = 0;

  // ---- eventos de la última muestra (los consume el adaptador)
  struct Nota { float hz, vel; int8_t fuente; };   // fuente −1: reencuentro o nota tocada desde fuera
  Nota notas[MAX_NOTAS];
  int nNotas = 0;
  bool relojCasa = false, relojPropio = false;     // flancos de los relojes (en GEMELOS: casa y viajero recibido)

  // ---- acciones
  void reiniciar() { reiniciarReq_ = true; }
  void tocar(float hz, float vel) { tocarReq_ = true; tocarHz_ = hz; tocarVel_ = vel; }

  void init(float sr) {
    sr_ = sr; pasoAtaque_ = 1.f / (0.002f * sr);
    ctrl_ = (int)(sr / 1000.f); if (ctrl_ < 1) ctrl_ = 1;
    for (int i = 0; i <= TAB; ++i) tab_[i] = sinf(TWO_PI_F * i / TAB);
    salI_.init(sr); salD_.init(sr);
    salI_.trim = salD_.trim = 0.58f;
    cnt_ = 0;
    reset();
  }

  float hzFuente(int k) const { return baseHz * exp2f(f[k].cents / 1200.f); }
  // cents del grado k de la afinación (sin afinación: pentatónica, como el motor original)
  float centsGrado(int k) const {
    static const float penta[8] = {0, 300, 500, 700, 1000, 1200, 1500, 1700};
    if (afin.n <= 0) return penta[k & 7];
    const int oct = k / afin.n, i = k % afin.n;
    return oct * afin.periodo + afin.cents[i];
  }

  // una muestra estéreo (el paneo sigue la posición relativa de cada reloj)
  void process(float& izq, float& der) {
    nNotas = 0; relojCasa = relojPropio = false;
    if (cnt_ == 0) control();
    if (++cnt_ >= ctrl_) cnt_ = 0;

    float sI = 0, sD = 0;
    for (int v = 0; v < NPULSOS; ++v) {
      Pulso& p = pl_[v];
      if (p.env < 1e-4f) continue;
      p.ph += p.f / sr_; if (p.ph >= 1) p.ph -= 1;
      p.pm += p.f * p.razon / sr_; if (p.pm >= 1) p.pm -= 1;
      if (p.ata < 1.f) { p.ata += pasoAtaque_; if (p.ata > 1.f) p.ata = 1.f; }   // 2 ms de ataque: sin escalón al empezar
      const float m = senT(p.pm) * p.idx * p.env * (1.0f / TWO_PI_F);
      const float s = p.amp * p.env * p.ata * senT(p.ph + m);
      sI += s * p.gI; sD += s * p.gD;
      p.env *= p.dec;
    }
    if (drones > 0.001f) {
      int ns = fuentes;
      float a = drones * 0.03f;
      if (modo == GEMELOS) { ns = 2; a = drones * 0.10f; }
      else if (modo == HIPERBOLAS) a = drones * 0.05f;
      for (int k = 0; k < ns; ++k) {
        Fuente& q = f[k];
        q.dFase += q.dHz / sr_; if (q.dFase >= 1) q.dFase -= 1;
        const float s = a * (senT(q.dFase) + 0.3f * senT(2.0f * q.dFase));
        const float pan = panDe(q.r);
        sI += s * (1.f - pan); sD += s * pan;
      }
    }
    if (ruido_ > 1e-4f) {   // «en otra parte»: ruido filtrado, igual a ambos lados
      rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
      const float w = (int32_t)rng_ * (1.0f / 2147483648.0f);
      nlp_ += 0.12f * (w - nlp_);
      sI += ruido_ * nlp_ * 0.7f; sD += ruido_ * nlp_ * 0.7f;
    }
    const float g = 1.1f * nivel;
    izq = salI_(sI * g); der = salD_(sD * g);
  }

 private:
  struct Pulso { float ph = 0, pm = 0, f = 220, razon = 1, idx = 2.5f, env = 0, dec = 0.9999f, amp = 0.3f, gI = 0.7f, gD = 0.7f, ata = 1.f; };
  float tab_[TAB + 1];
  Salida salI_, salD_;
  float sr_ = 48000, pasoAtaque_ = 0.01f;
  int ctrl_ = 48, cnt_ = 0, sigV_ = 0;
  int ultFuentes_ = -1, ultModo_ = -1;
  float ultAfinFirma_ = -1.f;
  bool reiniciarReq_ = false, tocarReq_ = false;
  float tocarHz_ = 220, tocarVel_ = 0.8f;
  Pulso pl_[NPULSOS];
  float ruido_ = 0, nlp_ = 0, densidad_ = 0;
  uint32_t rng_ = 22222u;
  double tretGemPrev_ = 0, ultCasa_ = 0, ultViaj_ = 0, ultCasaLab_ = 0, ultPropio_ = 0;

  inline float senT(float ph) const {
    ph -= floorf(ph);
    const float x = ph * TAB; int i = (int)x; if (i >= TAB) i = TAB - 1; if (i < 0) i = 0; const float fr = x - i;
    return tab_[i] + (tab_[i + 1] - tab_[i]) * fr;
  }
  static inline float panDe(float r) { float p = 0.5f + r / 12.f; if (p < 0.05f) p = 0.05f; if (p > 0.95f) p = 0.95f; return p; }

  void anotar(float hz, float vel, int fuente) {
    if (nNotas >= MAX_NOTAS) return;
    Nota& n = notas[nNotas++]; n.hz = hz; n.vel = vel; n.fuente = (int8_t)fuente;
  }
  // un tick: pulsación FM (la cuerda de luz). Si se superponen muchos, cada uno baja 1/√N
  void pulsar(float hz, float amp, float decSeg, float razon, float idx, float r, float vel, int fuente, bool afinar = true) {
    if (afinar) hz = afin.snapHz(hz);
    Pulso& p = pl_[sigV_]; sigV_ = (sigV_ + 1) % NPULSOS;
    densidad_ += 1.f;
    const float N = (densidad_ / 2.f) * decSeg / 3.f;
    float norma = 1.f; if (N > 1.f) norma = 1.f / sqrtf(N);
    p.f = hz; p.amp = amp * norma; p.env = 1.f; p.ata = 0.f; p.razon = razon; p.idx = idx;
    p.dec = expf(-1.0f / (decSeg * sr_));
    const float pan = panDe(r); p.gI = 1.f - pan; p.gD = pan;
    anotar(hz, vel, fuente);
  }

  float firmaAfin() const {   // cambia si cambia la afinación o la base: hay que recolocar los relojes
    float s = (float)afin.n * 7.f + afin.periodo + baseHz * 0.001f;
    for (int i = 0; i < afin.n && i < 24; ++i) s += afin.cents[i] * (i + 1) * 1e-3f;
    return s;
  }
  void colocarFuentes() {
    static const float periodos[8] = {1.0f, 0.75f, 1.5f, 0.5f, 2.0f, 1.25f, 0.6666667f, 1.0f};
    static const float fases[8] = {0.0f, 0.37f, 0.11f, 0.5f, 0.73f, 0.29f, 0.61f, 0.83f};
    static const float desorden[8] = {0.2f, -0.3f, 0.1f, 0.35f, -0.15f, 0.25f, -0.4f, 0.05f};
    static const int grado[8] = {0, 4, 2, 6, 1, 5, 3, 7};
    const int n = fuentes < 1 ? 1 : fuentes;
    for (int k = 0; k < MAXF; ++k) {
      Fuente& s = f[k];
      s.x = envolverAnillo((k + 0.5f + desorden[k]) * ANILLO / n);
      s.periodo = periodos[k]; s.fase0 = fases[k];
      s.cents = centsGrado(grado[k]);
      s.ultimoN = -1e12;
      s.dHz = s.dObj = hzFuente(k);
    }
    ultFuentes_ = fuentes; ultAfinFirma_ = firmaAfin();
  }
  float betaPedida() const {
    float b = betaObj;
    if (b > 0.97f) b = 0.97f;
    if (b < -0.97f) b = -0.97f;
    if (armonicas) b = betaArmonica(b);
    return b;
  }
  void nuevoViaje() {
    betaViaje = fabsf(betaPedida());
    if (betaViaje < 0.05f) betaViaje = 0.6f;
    if (betaViaje > 0.97f) betaViaje = 0.97f;
    tViaje = viaje;
    ultCasa_ = ultViaj_ = 0; tretGemPrev_ = 0; reencuentro = false; Dgem = 1;
  }
  void reset() {
    tObs = 0; tauObs = 0; xObs = 0; tc = 0;
    ticksCasa = ticksPropio = 0; ultCasaLab_ = ultPropio_ = 0;
    nuevoViaje();
    colocarFuentes();
    for (int i = 0; i < NPULSOS; ++i) pl_[i].env = 0;
    ultModo_ = modo;
  }

  void control() {
    if (reiniciarReq_) { reiniciarReq_ = false; reset(); }
    if (modo != ultModo_) reset();
    if (fuentes != ultFuentes_ || fabsf(firmaAfin() - ultAfinFirma_) > 1e-4f) colocarFuentes();
    if (tocarReq_) { tocarReq_ = false; pulsar(tocarHz_, 0.16f + 0.14f * tocarVel_, decaimiento * (0.6f + tocarVel_), 2.0f, 1.2f + 2.f * tocarVel_, 0.f, tocarVel_, -1); }

    float esc = tiempo; if (esc < 0.f) esc = 0.f;
    const float dtau = (float)ctrl_ / sr_ * esc;
    const float dReal = (float)ctrl_ / sr_;
    densidad_ *= expf(-dtau / 2.f);
    // aceleración suave hacia la velocidad pedida (constante de tiempo en tiempo real)
    const float in = inercia < 0.01f ? 0.01f : inercia;
    beta += (betaPedida() - beta) * (1.f - expf(-dReal / in));
    if (beta > 0.97f) beta = 0.97f;
    if (beta < -0.97f) beta = -0.97f;
    gamma = 1.0f / sqrtf(1.0f - beta * beta);
    for (int k = 0; k < MAXF; ++k) f[k].flash *= 0.985f;

    if (modo == GEMELOS) { controlGemelos(dtau); return; }

    // ---- observador inercial (por tramos) que recorre el anillo
    const float dt = gamma * dtau;   // dt_lab = γ dτ
    tObs += dt; tauObs += dtau;
    xObs = envolverAnillo(xObs + beta * dt);
    // relojes CASA (tiempo del anillo) y PROPIO (tiempo del observador): la dilatación como ritmo
    const double nc = floor(tObs * FTICK), np = floor(tauObs * FTICK);
    if (nc > ultCasaLab_) { ultCasaLab_ = nc; relojCasa = true; ++ticksCasa; }
    if (np > ultPropio_) { ultPropio_ = np; relojPropio = true; ++ticksPropio; }

    float cuenta = 0;
    const int n = fuentes;
    for (int k = 0; k < n; ++k) {
      Fuente& s = f[k];
      const float r = envolverMedio(s.x - xObs);
      s.r = r;
      const double tret = tObs - fabsf(r);       // instante de emisión que me llega ahora
      const double nd = floor(tret / s.periodo + s.fase0);
      const float fk = hzFuente(k);
      // Doppler medido: d(t_ret)/dτ
      const double dtr = tret - s.tretPrev;
      if (fabs(dtr) < 0.2 && dtau > 1e-6f) {
        float Di = (float)(dtr / dtau);
        if (Di < 0.05f) Di = 0.05f;
        if (Di > 20.f) Di = 20.f;
        s.D += 0.03f * (Di - s.D);
      }
      s.tretPrev = tret;
      if (s.ultimoN < -1e11) s.ultimoN = nd;
      if (nd > s.ultimoN) {
        if (nd - s.ultimoN <= 3) {
          float hz = fk;
          if (modo == INTERVALOS) hz = fk * s.D;
          const float cerca = 1.f - fminf(1.f, fabsf(r) / 6.f);
          pulsar(hz, 0.28f, decaimiento, 1.0f, 2.5f, r, 0.5f + 0.25f * cerca, k);
          s.flash = 1.0f;
        }
        s.ultimoN = nd;
      }
      // intervalo invariante entre mi aquí-ahora y el próximo tick: >0 temporal (futuro), <0 espacial (en otra parte)
      const float dT = (float)(s.instanteTick(nd + 1.0) - tObs);
      s.s2 = dT * dT - r * r;
      // ticks que ya ocurrieron según MI simultaneidad (t' < 0) pero que aún no me llegan
      const double nAhora = floor((tObs + beta * r) / s.periodo + s.fase0);
      if (nAhora > nd) cuenta += (float)(nAhora - nd);
      if (modo == INTERVALOS) s.dObj = fk * s.D;
      else s.dObj = fk * exp2f(7.0f * tanhf(s.s2 / 3.0f) / 12.0f);
      s.dHz += 0.02f * (s.dObj - s.dHz);
    }
    enOtraParte = cuenta;
    const float obj = 0.18f * otraParte * (cuenta / (cuenta + 6.0f));
    ruido_ += 0.01f * (obj - ruido_);
  }

  // ---- paradoja de los gemelos: casa en reposo, el viajero va y vuelve a betaViaje
  void controlGemelos(float dt) {
    ruido_ *= 0.99f; enOtraParte = 0;
    const float T = tViaje;
    tc += dt; tObs = tc;
    if (tc >= T + REPOSO) { tc = 0; ++ciclos; nuevoViaje(); }
    const float b = betaViaje;
    const float g = 1.0f / sqrtf(1.0f - b * b);
    // instante de laboratorio en que salió la luz del viajero que llega a casa ahora
    double te;
    if (tc <= 0.5 * T * (1.0 + b)) te = tc / (1.0 + b);
    else if (tc <= T) te = (tc - b * T) / (1.0 - b);
    else te = tc;
    if (te <= T) tauRecibido = (float)(te / g); else tauRecibido = (float)(T / g + (te - T));
    if (tc <= T) tauViajero = (float)(tc / g); else tauViajero = (float)(T / g + (tc - T));
    const double dtr = tauRecibido - tretGemPrev_;
    if (dtr >= 0 && dtr < 0.2 && dt > 1e-6f) Dgem += 0.05f * ((float)(dtr / dt) - Dgem);
    tretGemPrev_ = tauRecibido;
    tauObs = tauViajero;

    const float base = baseHz;
    const double nh = floor(tc * FTICK);
    if (nh > ultCasa_) { ultCasa_ = nh; ++ticksCasa; relojCasa = true; pulsar(2.0f * base, 0.22f, 0.25f, 2.0f, 1.5f, -3.f, 0.6f, 0); f[0].flash = 1; }
    const double nt = floor(tauRecibido * FTICK);
    if (nt > ultViaj_) { ultViaj_ = nt; ++ticksPropio; relojPropio = true; pulsar(2.0f * base * Dgem, 0.22f, 0.25f, 3.5f, 2.0f, 3.f, 0.6f, 1, false); f[1].flash = 1; }
    if (!reencuentro && tc >= T) {   // acorde con la razón de edades 1/γ
      reencuentro = true;
      pulsar(base, 0.35f, 2.5f, 1.0f, 1.2f, -1.f, 0.9f, -1, false);
      pulsar(base / g, 0.35f, 2.5f, 1.0f, 1.2f, 1.f, 0.9f, -1, false);
    }
    f[0].r = -3.f; f[1].r = 3.f;
    f[0].dObj = base; f[1].dObj = base * Dgem;
    for (int k = 0; k < 2; ++k) f[k].dHz += 0.02f * (f[k].dObj - f[k].dHz);
  }
};

}  // namespace mink
