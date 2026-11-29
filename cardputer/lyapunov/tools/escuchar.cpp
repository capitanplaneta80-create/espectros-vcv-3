// escuchar.cpp — la cadena de audio de LYAPUNOV para Cardputer en el computador: núcleo → sonoridad → parlante
// Mide CPU, nivel, picos y saltos bruscos, y escribe un WAV para escuchar.
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//   uso: escuchar <salida.wav> <segundos> <sonido 0=AUDIO 1=FM> <sonoridad 0–20> [afinación] [antes 0/1]
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "Interfaz.hpp"
using namespace lcard;

static void wav(const char* ruta, const int16_t* x, int n, int sr) {
  FILE* f = fopen(ruta, "wb"); if (!f) return;
  const int datos = n * 2; int v;
  fwrite("RIFF", 1, 4, f); v = 36 + datos; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  v = 16; fwrite(&v, 4, 1, f); short s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f); fwrite(&sr, 4, 1, f);
  v = sr * 2; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&datos, 4, 1, f); fwrite(x, 2, n, f); fclose(f);
}

int main(int argc, char** argv) {
  const char* ruta = argv[1];
  const float seg = (float)atof(argv[2]);
  const int sonido = atoi(argv[3]), modelo = atoi(argv[4]);
  const int afin = argc > 5 ? atoi(argv[5]) : 1;
  const bool antes = argc > 6 && atoi(argv[6]);
  const float SR = 32000.f;
  static lyap::Nucleo n; static espectros::Sonoridades<8, 4, 2> so; static Ajustes a;
  a.deFabrica(); a.v[P_SONIDO] = (float)sonido; a.v[P_SONOR] = (float)modelo; a.v[P_AFIN] = (float)afin;
  aplicar(a, n); cargarAfinacion(n, afin); n.init(SR);
  so.afin = &n.afin; so.init(SR); so.elegir(modelo); aplicarForma(a, so);
  espectros::Biquad hp; hp.highpass(SR, 110.f);
  const int N = (int)(seg * SR);
  int16_t* out = (int16_t*)malloc(N * 2);
  double suma2 = 0; float pico = 0, prev = 0; int saltos = 0, notas = 0;
  const clock_t c0 = clock();
  for (int i = 0; i < N; ++i) {
    float A, B, M; n.process(A, B, M);
    float s;
    if (antes) s = M;   // el firmware anterior: la física sola, sin filtro de parlante
    else {
      if (n.notaA.on) { so.nota(n.notaA.hz, n.notaA.vel, 0.25f); ++notas; }
      if (n.notaB.on) { so.nota(n.notaB.hz, n.notaB.vel, 0.25f); ++notas; }
      if (n.tonos) { so.tono(0, n.tonoA.hz, n.tonoA.amp); so.tono(1, n.tonoB.hz, n.tonoB.amp); }
      s = hp.process(so.process(M)) * 0.8f;
    }
    s = fminf(0.95f, fmaxf(-0.95f, s));
    out[i] = (int16_t)(s * 32000.f);
    suma2 += s * s; pico = fmaxf(pico, fabsf(s));
    if (fabsf(s - prev) > 0.25f) ++saltos;   // un salto de más de 1/4 de escala en una muestra: un chasquido
    prev = s;
  }
  const double cpu = 100.0 * (clock() - c0) / (seg * CLOCKS_PER_SEC);
  wav(ruta, out, N, (int)SR);
  printf("%-16s %-5s rms %.3f pico %.2f saltos %4d notas %4d  cpu total %.2f%%\n",
         antes ? "ANTES" : espectros::NOMBRE_SONORIDAD[modelo], sonido ? "FM" : "AUDIO", sqrt(suma2 / N), pico, saltos, notas, cpu);
  return 0;
}
