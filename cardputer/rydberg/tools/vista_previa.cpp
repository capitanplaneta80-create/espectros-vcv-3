// vista_previa.cpp — dibuja las dos pantallas de RYDBERG para Cardputer en el computador, con el núcleo real
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
#define LGFX_LINUX_FB
#include <LovyanGFX.hpp>
#include <stdio.h>
#include "Interfaz.hpp"
#include "Dibujo.hpp"
using namespace rcard;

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
  const int modo = argc > 2 ? atoi(argv[2]) : 0;
  static rydberg::Nucleo n; static Ajustes a; static Estado e;
  a.deFabrica(); a.v[P_MODO] = modo; a.v[P_NMAX] = 8; a.v[P_ATOMOS] = 3; a.v[P_TEMP] = 1.f; a.v[P_CAMPO] = 0.5f;
  aplicar(a, n); n.init(32000.f);
  e.n = &n; e.a = &a;
  SalidaFotones sal; Bytes b; int bytes = 0, notas = 0;
  uint32_t visto = 0;
  const int total = 32000 * 40;
  for (int k = 0; k < total; ++k) {
    float l, r; n.process(l, r);
    if ((k & 255) == 0) {
      const uint32_t ms = (uint32_t)(k / 32);
      uint32_t nuevos = n.emitidos - visto; if (nuevos > (uint32_t)rydberg::NFOTON) nuevos = rydberg::NFOTON;
      for (uint32_t j = nuevos; j >= 1; --j) {
        const rydberg::Foton& f = n.fotones[(n.fotonCabeza - (int)j + rydberg::NFOTON) % rydberg::NFOTON];
        const float hz = n.lineaHz(f.hi, f.lo);
        e.foton(f.hi, f.lo, f.atomo, hz, ms);
        b.limpiar(); sal.foton(f.hi, f.lo, hz, ms / 1000.f, b); bytes += b.n; ++notas;
      }
      visto = n.emitidos;
      b.limpiar(); sal.tick(ms / 1000.f, b); bytes += b.n;
      e.ahora = ms;
    }
  }
  e.midiSalT = e.ahora - 50; e.cpu = 0.2f;
  printf("fotones %lu, notas %d, MIDI %d bytes en 40 s\n", (unsigned long)n.emitidos, notas, bytes);
  lgfx::LGFX_Sprite ext; ext.setColorDepth(8); ext.createSprite(320, 240); ext.createPalette(); prepararPaleta(ext);
  lgfx::LGFX_Sprite ctl; ctl.setColorDepth(16); ctl.createSprite(240, 135);
  char ruta[256];
  static const char* const NV[3] = {"ATOMO", "ESPECTRO", "CANTO"};
  for (int v = 0; v < N_VISTAS; ++v) { a.v[P_VISTA] = v; dibujarVisual(ext, e); snprintf(ruta, sizeof ruta, "%s/term512_%d_%s", dir, v, NV[v]); guardar(ext, ruta, 2); }
  e.prueba = true; dibujarVisual(ext, e); snprintf(ruta, sizeof ruta, "%s/term512_prueba", dir); guardar(ext, ruta, 2); e.prueba = false;
  struct { int g, s; const char* nom; bool aviso; } casos[] = {
    {G_VOL, 0, "ctl_volumen", false}, {G_VOL, 1, "ctl_parlante", false},
    {G_ATOMO, 0, "ctl_modo", false}, {G_ATOMO, 2, "ctl_temperatura", false}, {G_SONIDO, 0, "ctl_halfa", false},
    {G_MIDI, 0, "ctl_salida", false}, {G_MIDI, 4, "ctl_duracion", false}, {G_ATOMO, 1, "ctl_aviso", true}};
  for (auto& c : casos) {
    e.grupo = c.g; e.sel = c.s; e.avisoHasta = 0;
    if (c.aviso) e.avisar("ÁTOMOS EXCITADOS");
    dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/%s", dir, c.nom); guardar(ctl, ruta, 3);
  }
  e.ayuda = true; dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/ctl_ayuda", dir); guardar(ctl, ruta, 3);
  return 0;
}
