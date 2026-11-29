// vista_previa.cpp — dibuja las dos pantallas de MINKOWSKI para Cardputer en el computador, con el núcleo real
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
//   uso: vista_previa <carpeta> <segundos> [modo 0–2]
#define LGFX_LINUX_FB
#include <LovyanGFX.hpp>
#include <stdio.h>
#include "Interfaz.hpp"
#include "Dibujo.hpp"
using namespace mcard;

static void guardar(lgfx::LGFX_Sprite& s, const char* nombre, int esc) {
  lgfx::LGFX_Sprite rgb; rgb.setColorDepth(24); rgb.createSprite(s.width(), s.height());
  s.pushSprite(&rgb, 0, 0);
  char ruta[256]; snprintf(ruta, sizeof ruta, "%s.ppm", nombre);
  FILE* f = fopen(ruta, "wb"); fprintf(f, "P6 %d %d 255\n", s.width() * esc, s.height() * esc);
  for (int y = 0; y < s.height() * esc; ++y) for (int x = 0; x < s.width() * esc; ++x) {
    auto c = rgb.readPixelRGB(x / esc, y / esc); fputc(c.R8(), f); fputc(c.G8(), f); fputc(c.B8(), f);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  const char* dir = argc > 1 ? argv[1] : ".";
  const float segundos = argc > 2 ? (float)atof(argv[2]) : 20.f;
  const int modo = argc > 3 ? atoi(argv[3]) : 0;
  static mink::Nucleo n; static Ajustes a; static Estado e;
  a.deFabrica(); a.v[P_MODO] = (float)modo;
  if (modo == mink::GEMELOS) a.v[P_BETA] = 0.6f;
  aplicar(a, n); cargarAfinacion(n, a.entero(P_AFIN)); n.init(32000.f);
  e.n = &n; e.a = &a;
  SalidaNotas sal; configurar(sal, a); Bytes b; int bytes = 0, notas = 0;
  const int total = (int)(32000 * segundos);
  float peak = 0;
  for (int k = 0; k < total; ++k) {
    float I, D; n.process(I, D);
    peak = fmaxf(peak, fmaxf(fabsf(I), fabsf(D)));
    const uint32_t ms = (uint32_t)(k / 32);
    for (int j = 0; j < n.nNotas; ++j) {
      const mink::Nucleo::Nota& nt = n.notas[j];
      const float Dp = dopplerDeNota(n, nt.fuente);
      e.nota(nt.fuente, nt.hz, nt.vel, Dp, ms); ++notas;
      b.limpiar(); sal.nota(nt.hz, nt.vel, ms / 1000.f, b, nt.fuente < 0 ? 0 : nt.fuente); bytes += b.n;
    }
    if (n.relojCasa) e.casaT = ms;
    if (n.relojPropio) e.propioT = ms;
    if ((k & 255) == 0) { b.limpiar(); sal.tick(ms / 1000.f, b); bytes += b.n; e.ahora = ms; }
  }
  e.midiSalT = e.ahora - 50; e.cpu = 0.3f;
  printf("modo %d: %d notas, MIDI %d bytes, beta %.3f, gamma %.3f, otra parte %.0f, pico %.3f\n", modo, notas, bytes, n.beta, n.gamma, n.enOtraParte, peak);
  lgfx::LGFX_Sprite ext; ext.setColorDepth(8); ext.createSprite(320, 240); ext.createPalette(); prepararPaleta(ext);
  lgfx::LGFX_Sprite ctl; ctl.setColorDepth(16); ctl.createSprite(240, 135);
  char ruta[256];
  static const char* const NV[3] = {"CONOS", "ANILLO", "RELOJES"};
  for (int v = 0; v < N_VISTAS; ++v) { a.v[P_VISTA] = v; dibujarVisual(ext, e); snprintf(ruta, sizeof ruta, "%s/term512_%d_%s", dir, v, NV[v]); guardar(ext, ruta, 2); }
  struct { int g, s; const char* nom; bool aviso; } casos[] = {
    {G_VOL, 0, "ctl_volumen", false}, {G_VOL, 1, "ctl_parlante", false},
    {G_VIAJE, 1, "ctl_velocidad", false}, {G_VIAJE, 0, "ctl_modo", false}, {G_SONIDO, 1, "ctl_afinacion", false},
    {G_MIDI, 0, "ctl_salida", false}, {G_MIDI, 1, "ctl_canal", false}, {G_SONIDO, 5, "ctl_otra", false}, {G_VIAJE, 1, "ctl_aviso", true}};
  for (auto& c : casos) {
    e.grupo = c.g; e.sel = c.s; e.avisoHasta = 0;
    if (c.aviso) e.avisar("REINICIADO");
    dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/%s", dir, c.nom); guardar(ctl, ruta, 3);
  }
  e.ayuda = true; dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/ctl_ayuda", dir); guardar(ctl, ruta, 3);
  e.ayuda = false; a.v[P_ARMON] = 0; a.v[P_BETA] = -0.73f; e.grupo = G_VIAJE; e.sel = 1; dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/ctl_beta_libre", dir); guardar(ctl, ruta, 3);
  return 0;
}
