// vista_previa.cpp — dibuja las dos pantallas de LYAPUNOV para Cardputer en el computador, con el núcleo real
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
#define LGFX_LINUX_FB
#include <LovyanGFX.hpp>
#include <stdio.h>
#include "Interfaz.hpp"
#include "Dibujo.hpp"
using namespace lcard;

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
  const float segundos = argc > 2 ? (float)atof(argv[2]) : 30.f;
  static lyap::Nucleo n; static Ajustes a; static Estado e;
  a.deFabrica();
  aplicar(a, n); cargarAfinacion(n, a.entero(P_AFIN)); n.init(32000.f);
  e.n = &n; e.a = &a;
  SalidaNotas sal; configurar(sal, a); Bytes b; int bytes = 0;
  bool sepAntes = false;
  const int total = (int)(32000 * segundos);
  float peak = 0;
  for (int k = 0; k < total; ++k) {
    float A, B, M; n.process(A, B, M);
    peak = fmaxf(peak, fabsf(M));
    const uint32_t ms = (uint32_t)(k / 32);
    if (n.notaA.on) { e.nota(0, n.notaA.hz, n.notaA.vel, ms); b.limpiar(); sal.nota(n.notaA.hz, n.notaA.vel, ms / 1000.f, b, 0); bytes += b.n; }
    if (n.notaB.on) { e.nota(1, n.notaB.hz, n.notaB.vel, ms); b.limpiar(); sal.nota(n.notaB.hz, n.notaB.vel, ms / 1000.f, b, 1); bytes += b.n; }
    if (n.horizonte) e.horizonteT = ms;
    if ((k & 255) == 0) { b.limpiar(); sal.tick(ms / 1000.f, b); bytes += b.n; e.ahora = ms; }
  }
  (void)sepAntes;
  e.midiSalT = e.ahora - 50; e.cpu = 0.3f;
  printf("vuelcos %u, MIDI %d bytes, lambda %.3f, tauSplit %.1f, pico %.3f\n", e.vuelcos, bytes, n.lambda, n.tauSplit, peak);
  lgfx::LGFX_Sprite ext; ext.setColorDepth(8); ext.createSprite(320, 240); ext.createPalette(); prepararPaleta(ext);
  lgfx::LGFX_Sprite ctl; ctl.setColorDepth(16); ctl.createSprite(240, 135);
  char ruta[256];
  static const char* const NV[3] = {"PENDULOS", "DIVERGENCIA", "CANTO"};
  for (int v = 0; v < N_VISTAS; ++v) { a.v[P_VISTA] = v; dibujarVisual(ext, e); snprintf(ruta, sizeof ruta, "%s/term512_%d_%s", dir, v, NV[v]); guardar(ext, ruta, 2); }
  struct { int g, s; const char* nom; bool aviso; } casos[] = {
    {G_VOL, 0, "ctl_volumen", false}, {G_VOL, 1, "ctl_parlante", false},
    {G_PENDULO, 0, "ctl_regimen", false}, {G_PENDULO, 4, "ctl_separacion", false}, {G_SONIDO, 2, "ctl_afinacion", false},
    {G_MIDI, 0, "ctl_salida", false}, {G_SONIDO, 1, "ctl_base", false}, {G_PENDULO, 1, "ctl_aviso", true}};
  for (auto& c : casos) {
    e.grupo = c.g; e.sel = c.s; e.avisoHasta = 0;
    if (c.aviso) e.avisar("PÉNDULOS SUELTOS");
    dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/%s", dir, c.nom); guardar(ctl, ruta, 3);
  }
  e.ayuda = true; dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/ctl_ayuda", dir); guardar(ctl, ruta, 3);
  // una afinación de nombre largo
  e.ayuda = false; a.v[P_AFIN] = 15; e.grupo = G_SONIDO; e.sel = 2; dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/ctl_afin_larga", dir); guardar(ctl, ruta, 3);
  return 0;
}
