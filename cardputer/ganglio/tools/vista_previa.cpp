// vista_previa.cpp — dibuja las dos pantallas de GANGLIO para Cardputer en el computador, con el núcleo real
// corriendo ~45 s de audio simulado. Usa LovyanGFX para el escritorio (mismo motor que M5GFX).
// Ph.D. Mauricio Vásquez Arias · Escuela de Artes y Humanidades, Universidad EAFIT
#define LGFX_LINUX_FB
#include <LovyanGFX.hpp>
#include <stdio.h>
#include "Interfaz.hpp"
#include "Dibujo.hpp"
using namespace gcard;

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
  const int temp = argc > 2 ? atoi(argv[2]) : 0;
  static ganglio::Nucleo n; static Ajustes a; static Estado e;
  a.deFabrica(); a.v[P_TEMP] = temp; a.v[P_PLAST] = 0.6f; a.v[P_MEZCLA] = 0.4f; a.v[P_UMBRAL] = 0.6f;
  aplicar(a, n); n.init(32000.f);
  e.n = &n; e.a = &a;
  SalidaCanto sal; Bytes b; int bytesMidi = 0;
  const int total = 32000 * 45;
  for (int k = 0; k < total; ++k) {
    float l, r; n.process(l, r);
    if ((k & 255) == 0) {
      const uint32_t ms = (uint32_t)(k / 32);
      ganglio::Evento ev;
      while (n.sacarEvento(ev)) {
        if (ev.on) e.notaOn(ev.neurona, ev.hz, ev.vel, ms); else e.notaOff(ev.neurona, ms);
        b.limpiar(); sal.evento(ev, b); bytesMidi += b.n;
      }
      e.ahora = ms;
    }
  }
  e.midiSalT = e.ahora - 50; e.midiEntT = e.ahora - 50; snprintf(e.midiEntTexto, sizeof e.midiEntTexto, "in Re4");
  e.cpu = 0.23f;
  printf("notas %lu, MIDI %d bytes en 45 s, hábito %.2f\n", (unsigned long)n.nNotas, bytesMidi, n.habito());

  lgfx::LGFX_Sprite ext; ext.setColorDepth(8); ext.createSprite(320, 240); ext.createPalette(); prepararPaleta(ext);
  lgfx::LGFX_Sprite ctl; ctl.setColorDepth(16); ctl.createSprite(240, 135);
  char ruta[256];
  for (int v = 0; v < N_VISTAS; ++v) {
    a.v[P_VISTA] = v; dibujarVisual(ext, e);
    snprintf(ruta, sizeof ruta, "%s/term512_%d_%s", dir, v, v == 3 ? "HABITO" : NOMBRE_VISTA[v]); guardar(ext, ruta, 2);
  }
  e.prueba = true; dibujarVisual(ext, e); snprintf(ruta, sizeof ruta, "%s/term512_prueba", dir); guardar(ext, ruta, 2); e.prueba = false;
  struct { int g, s; const char* nom; bool aviso; } casos[] = {
    {G_VOL, 0, "ctl_volumen", false}, {G_VOL, 1, "ctl_parlante", false},
    {G_RED, 0, "ctl_temperamento", false}, {G_SONIDO, 0, "ctl_tonica", false}, {G_CAPAS, 4, "ctl_plasticidad", false},
    {G_MIDI, 0, "ctl_salida_midi", false}, {G_MIDI, 3, "ctl_instrumento", false}, {G_RED, 1, "ctl_aviso", true}};
  for (auto& c : casos) {
    e.grupo = c.g; e.sel = c.s; e.avisoHasta = 0;
    if (c.aviso) e.avisar("OLVIDÓ EL HÁBITO");
    dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/%s", dir, c.nom); guardar(ctl, ruta, 3);
  }
  e.ayuda = true; dibujarControl(ctl, e); snprintf(ruta, sizeof ruta, "%s/ctl_ayuda", dir); guardar(ctl, ruta, 3);
  return 0;
}
