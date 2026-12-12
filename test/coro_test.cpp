// Prueba del núcleo CORO sin adaptador: NaN, saturación, sincronía, afinación, nicho, calibrador y CPU.
// g++ -O2 -std=c++11 -Inucleos -o build/coro_test test/coro_test.cpp && build/coro_test [demo.wav]
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT
#include "coro/Nucleo.hpp"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <vector>
#include <algorithm>
using namespace coro;

static int fallas = 0;
#define CHEQUEA(c, ...) do { if (!(c)) { printf("✗ "); printf(__VA_ARGS__); printf("\n"); fallas++; } else { printf("✓ "); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Res { double pico = 0, ordenMedio = 0; int nan = 0; uint32_t cantos = 0; };

static Res correr(Nucleo& n, double seg, float sr, float (*oido)(double) = nullptr, std::vector<float>* wav = nullptr) {
  Res r; long M = (long)(seg * sr); double so = 0; long no = 0;
  uint32_t c0 = 0; for (int i = 0; i < NI; ++i) c0 += n.ins[i].cantos;
  for (long k = 0; k < M; ++k) {
    float l, d; n.process(oido ? oido(k / (double)sr) : 0.f, 0.f, l, d);
    if (!std::isfinite(l) || !std::isfinite(d)) { r.nan++; l = d = 0; }
    r.pico = std::max(r.pico, (double)std::max(fabsf(l), fabsf(d)));
    if (k > M / 2 && (k & 63) == 0) { so += n.orden; no++; }
    if (wav) { wav->push_back(l); wav->push_back(d); }
  }
  r.ordenMedio = no ? so / no : 0;
  for (int i = 0; i < NI; ++i) r.cantos += n.ins[i].cantos;
  r.cantos -= c0;
  return r;
}

static void escribirWav(const char* ruta, const std::vector<float>& x, int sr) {
  FILE* f = fopen(ruta, "wb"); if (!f) return;
  const uint32_t datos = x.size() * 2, total = 36 + datos; const uint16_t canales = 2, bits = 16, fmt = 1, bloque = 4;
  const uint32_t bps = sr * bloque, fmtLen = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&total, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtLen, 4, 1, f);
  fwrite(&fmt, 2, 1, f); fwrite(&canales, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&bps, 4, 1, f); fwrite(&bloque, 2, 1, f); fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&datos, 4, 1, f);
  for (float v : x) { const int16_t s = (int16_t)lrintf(std::max(-1.f, std::min(1.f, v)) * 32767.f); fwrite(&s, 2, 1, f); }
  fclose(f);
}

static void ponerAfinacion(Nucleo& n, int k) {
  const Afinacion& t = AFINACIONES[k];
  n.afin.n = t.n; n.afin.periodo = t.periodo;
  for (int i = 0; i < t.n; ++i) n.afin.cents[i] = t.cents[i];
}

static float zumbido(double t) { return 0.5f * (float)sin(2 * M_PI * 440.0 * t); }   // ocupa la banda de 440 Hz

int main(int argc, char** argv) {
  const float sr = 48000;
  printf("estado del núcleo: %u bytes (presupuesto 32768)\n", (unsigned)sizeof(Nucleo));
  CHEQUEA(sizeof(Nucleo) <= 32768, "cabe en 32 KB");

  // 1. sin NaN ni saturación, normal y extremo
  for (int ext = 0; ext < 2; ++ext) {
    Nucleo n; n.init(sr);
    if (ext) { n.tempoHz = 8; n.densidad = 1; n.duracion = 0.9f; n.nivel = 1.5f; n.registro = 4; n.baseHz = 880; }
    ponerAfinacion(n, 1);
    Res r = correr(n, 30, sr);
    CHEQUEA(!r.nan && r.pico <= 0.985 && r.cantos > 10, "%s: pico %.3f · cantos %u · nan %d", ext ? "extremo" : "normal ", r.pico, r.cantos, r.nan);
  }

  // 2. sincronía: el parámetro de orden sube con el acople
  {
    Nucleo a; a.init(sr); a.acople = 0; a.dispersion = 0.6f;
    Nucleo b; b.init(sr); b.acople = 1; b.dispersion = 0.6f;
    Res ra = correr(a, 40, sr), rb = correr(b, 40, sr);
    CHEQUEA(rb.ordenMedio > 0.85 && ra.ordenMedio < 0.6, "Kuramoto: orden con acople 0 = %.2f · con acople 1 = %.2f", ra.ordenMedio, rb.ordenMedio);
  }

  // 3. afinación: cada nota cae en un grado de la escala (Slendro y Bohlen-Pierce)
  for (int k : {1, 35}) {
    Nucleo n; n.init(sr); ponerAfinacion(n, k); n.tempoHz = 4;
    float peor = 0; uint32_t vistos[NI] = {}; int notas = 0;
    for (long s = 0; s < (long)(20 * sr); ++s) {
      float l, d; n.process(0, 0, l, d);
      for (int i = 0; i < NI; ++i) if (n.ins[i].cantos != vistos[i]) {
        vistos[i] = n.ins[i].cantos; notas++;
        const float c = 1200.f * log2f(n.ins[i].hz / n.baseHz);
        const float sn = n.afin.snapCents(c);
        peor = std::max(peor, fabsf(c - sn));
      }
    }
    CHEQUEA(peor < 0.5f && notas > 20, "afinación «%s»: %d notas, desvío máximo %.3f cents", AFINACIONES[k].nombre, notas, peor);
  }

  // 4. nicho: con un zumbido en 440 Hz, el coro evita esa banda cuando NICHO = 1
  {
    int enBanda[2] = {}, tot[2] = {};
    for (int m = 0; m < 2; ++m) {
      Nucleo n; n.init(sr); n.nicho = m ? 1.f : 0.f; n.baseHz = 220; n.registro = 1.f; n.tempoHz = 4; n.susto = false;
      uint32_t vistos[NI] = {};
      for (long s = 0; s < (long)(30 * sr); ++s) {
        float l, d; n.process(zumbido(s / (double)sr), 0, l, d);
        for (int i = 0; i < NI; ++i) if (n.ins[i].cantos != vistos[i]) {
          vistos[i] = n.ins[i].cantos; tot[m]++;
          if (bandaDe(n.ins[i].hz) == bandaDe(440.f)) enBanda[m]++;
        }
      }
    }
    const double p0 = tot[0] ? (double)enBanda[0] / tot[0] : 0, p1 = tot[1] ? (double)enBanda[1] / tot[1] : 0;
    CHEQUEA(p1 < p0 * 0.6, "nicho: notas en la banda ocupada %.0f %% (nicho 0) → %.0f %% (nicho 1)", p0 * 100, p1 * 100);
  }

  // 5. susto: un golpe calla al coro
  {
    Nucleo n; n.init(sr);
    for (long s = 0; s < (long)(4 * sr); ++s) { float l, d; n.process(0.01f * sinf(s * 0.05f), 0, l, d); }
    for (long s = 0; s < 400; ++s) { float l, d; n.process((s & 8) ? 0.9f : -0.9f, 0, l, d); }
    float l, d; n.process(0, 0, l, d);
    CHEQUEA(n.sustos == 1 && n.asustado, "susto: el golpe calla al coro (sustos %u)", n.sustos);
  }

  // 6. calibrador: voces simuladas con errores de escala y de afinación, ondas ricas en armónicos
  struct Voz { float a, b; int forma; };
  const Voz voces[3] = {{-1.30f, 0.93f, 0}, {0.42f, 1.07f, 1}, {-2.05f, 1.0f, 2}};
  for (int v = 0; v < 3; ++v) {
    Nucleo n; n.init(sr);
    const int vozIdx = v + 2;
    n.cal.iniciar(1u << vozIdx);
    double fase = 0; float env = 0; bool gPrev = false;
    long pasos = 0;
    while (n.cal.activo() && pasos < (long)(30 * sr)) {
      // la voz física: altura = C4·2^(a + b·V) · se enciende con la compuerta y decae
      const float V = n.cal.voltPrueba();
      const float hz = C4_HZ * exp2f(voces[v].a + voces[v].b * V);
      const bool g = n.cal.gatePrueba() && n.cal.voz == vozIdx;
      if (g && !gPrev) env = 1.f;
      gPrev = g;
      env *= voces[v].forma == 2 ? 0.99996f : 0.99999f;   // forma 2: decae como una cuerda pulsada
      fase += hz / sr; fase -= floor(fase);
      float x;
      if (voces[v].forma == 0) x = (float)sin(2 * M_PI * fase);
      else if (voces[v].forma == 1) x = (float)(2 * fase - 1);              // diente de sierra
      else x = (float)(fase < 0.3 ? 1 : -0.43);                             // pulso
      x *= 0.4f * env;
      float l, d; n.process(0, x, l, d);
      pasos++;
    }
    const float da = (n.cal.a[vozIdx] - voces[v].a) * 1200.f, db = (n.cal.b[vozIdx] - voces[v].b) * 1200.f;
    CHEQUEA(n.cal.calibrada(vozIdx) && fabsf(da) < 8 && fabsf(db) < 8,
            "calibrador, voz %d (%s): a %.3f (real %.3f) · b %.4f (real %.4f) · error de la recta %.1f cents",
            vozIdx + 1, voces[v].forma == 0 ? "seno" : voces[v].forma == 1 ? "sierra" : "pulso que decae",
            n.cal.a[vozIdx], voces[v].a, n.cal.b[vozIdx], voces[v].b, n.cal.errorCents[vozIdx]);
    // la corrección: pedir A4 y comprobar lo que suena
    const float o = log2f(440.f / C4_HZ), V = n.cal.volts(vozIdx, o);
    const float suena = C4_HZ * exp2f(voces[v].a + voces[v].b * V);
    CHEQUEA(fabsf(1200.f * log2f(suena / 440.f)) < 8, "   pide A4 → suena %.2f Hz", suena);
  }
  // sin señal: no inventa una calibración
  {
    Nucleo n; n.init(sr); n.cal.iniciar(1u);
    long pasos = 0; while (n.cal.activo() && pasos < (long)(30 * sr)) { float l, d; n.process(0, 0, l, d); pasos++; }
    CHEQUEA(n.cal.resultado[0] == Calibrador::SIN_SENAL, "calibrador sin señal: la voz queda sin calibrar");
  }

  // 7. CPU
  {
    Nucleo n; n.init(sr); ponerAfinacion(n, 33); n.tempoHz = 6; n.densidad = 1;
    auto t0 = std::chrono::high_resolution_clock::now();
    correr(n, 20, sr, zumbido);
    auto t1 = std::chrono::high_resolution_clock::now();
    const double s = std::chrono::duration<double>(t1 - t0).count();
    printf("CPU: %.2f %% de un núcleo (20 s de audio en %.3f s)\n", s / 20 * 100, s);
    Nucleo c; c.init(sr); c.cal.iniciar(0xff);
    t0 = std::chrono::high_resolution_clock::now();
    for (long k = 0; k < (long)(5 * sr); ++k) { float l, d; c.process(0, 0.3f * sinf(k * 0.03f), l, d); }
    t1 = std::chrono::high_resolution_clock::now();
    printf("CPU calibrando: %.2f %% de un núcleo\n", std::chrono::duration<double>(t1 - t0).count() / 5 * 100);
  }

  if (argc > 1) {
    Nucleo n; n.init(sr); ponerAfinacion(n, 33); n.acople = 0.0f; n.tempoHz = 2.5f;
    std::vector<float> w;
    correr(n, 10, sr, nullptr, &w);
    n.acople = 1.f;
    correr(n, 15, sr, nullptr, &w);
    escribirWav(argv[1], w, (int)sr);
    printf("demo: %s (10 s sin acople → 15 s acoplados)\n", argv[1]);
  }
  printf(fallas ? "\n%d fallas\n" : "\ntodo bien\n", fallas);
  return fallas ? 1 : 0;
}
