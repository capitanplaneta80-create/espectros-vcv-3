// Pruebas del núcleo de VIGÍA 2 (sin Rack): lazos simulados con fallas conocidas.
// Cada hipótesis se pone a prueba con una falla fabricada que solo ella explica.
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT
#include "vigia/Nucleo.hpp"
#include <stdio.h>
#include <stdlib.h>
using namespace vigia;

static int fallos = 0;
static void comprobar(bool ok, const char* que) { printf("%s %s\n", ok ? "✓" : "✗", que); if (!ok) fallos++; }
static const char* NH[N_HIP] = {"MOTOR", "DATOS", "DENSIDAD", "USB", "FUENTE", "RELOJ"};

struct Lazo {
	int L;
	float buf[8192] = {};
	int w = 0;
	uint32_t semilla;
	explicit Lazo(int lat = 300, uint32_t s = 12345) : L(lat), semilla(s) {}
	float ruido(float a) { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return ((semilla & 0xffff) / 65535.f - 0.5f) * 2.f * a; }
	float pasar(float x, float nz = 1e-5f) { buf[w & 8191] = x; float r = buf[(w - L) & 8191]; w++; return r + ruido(nz); }
};

static int mejor(const Evidencia& E) {
	int m = 0;
	for (int k = 1; k < N_HIP; ++k) if (E.puntaje[k] > E.puntaje[m]) m = k;
	return m;
}
static void mostrar(const Evidencia& E) {
	for (int k = 0; k < N_HIP; ++k) printf("     %-9s %+.2f (%d)\n", NH[k], E.puntaje[k], E.datos[k]);
}

// patch simulado: ES-5 y 8GT con pulsos (como el VCO lento de «Hidrógeno en el cristal»)
struct Patch {
	float fg = 0.f;
	float gate(int c, int ch) const {
		if (c == 0 && ch < 3) return fmodf(fg + ch * 0.3f, 1.f) < 0.15f ? 1.f : 0.f;
		if (c == 1 && ch == 2) return fmodf(fg, 1.f) < 0.1f ? 1.f : 0.f;      // Pluck, casi siempre apagado
		return 0.f;
	}
	void avanzar(float sr, float hz) { fg += hz / sr; if (fg >= 1.f) fg -= 1.f; }
};

// corre el núcleo emulando al adaptador
template <class F>
static void correr(Nucleo& n, Lazo& za, Lazo& ze, Patch& p, float seg, float hz, F falla, float motorBase = 0.3f) {
	const float sr = 48000.f;
	float ra = 0.f, re = 0.f;
	const int N = (int)(seg * sr);
	for (int i = 0; i < N; ++i) {
		n.motor = motorBase + (n.lastre() ? 0.35f : 0.f);
		const float s = n.process(ra, re, true);
		p.avanzar(sr, hz);
		bool gtAlto = false;
		for (int c = 0; c < 2; ++c) for (int ch = 0; ch < 8; ++ch) {
			float v = p.gate(c, ch);
			if (c == 1 && ch == CANAL_ANCLA && n.ancla()) v = 1.f;
			v = n.limitar(c, ch, v);
			n.carril(c, ch, v);
			if (c == 1 && v > 0.1f) gtAlto = true;
		}
		const float denso = n.tasa[0] > 20.f ? 1.f : 0.f;
		ra = za.pasar(s);
		re = ze.pasar(n.testigoExp(), 2e-4f);
		falla(i, gtAlto, denso, n, ra, re);
	}
}

int main() {
	// 1 · lazos limpios
	{
		Nucleo n; n.init(48000.f); Lazo za, ze(700); Patch p;
		correr(n, za, ze, p, 8.f, 6.f, [](int, bool, float, Nucleo&, float&, float&) {});
		comprobar(n.enganchado, "audio: engancha");
		comprobar(n.expEnganchado, "expansión: engancha (latencia y calibración)");
		printf("   latencia de expansión %d muestras (real 700) · ganancia %.3f\n", n.expLatencia, n.expGanancia);
		comprobar(abs(n.expLatencia - 700) < 30, "expansión: latencia medida");
		comprobar(n.nEventos == 0, "lazos limpios: ningún evento falso");
	}
	// 2 · un bloque perdido en el audio
	{
		Nucleo n; n.init(48000.f); Lazo za, ze(700); Patch p;
		correr(n, za, ze, p, 4.f, 6.f, [](int i, bool, float, Nucleo&, float& ra, float&) { if (i >= 96000 && i < 96256) ra = 0.f; });
		comprobar(n.total[EV_CORTE] >= 1, "bloque perdido: CORTE");
	}
	// 3 · una muestra repetida
	{
		Nucleo n; n.init(48000.f); Lazo za; float r = 0.f;
		for (int i = 0; i < 48000 * 4; ++i) { float s = n.process(r, 0.f, false); if (i == 96000) za.w--; r = za.pasar(s); }
		comprobar(n.total[EV_CLIC] + n.total[EV_SALTO] >= 1 && n.total[EV_CORTE] == 0, "muestra repetida: CLIC/SALTO, no CORTE");
	}
	// 4 · caída de nivel
	{
		Nucleo n; n.init(48000.f); Lazo za; float r = 0.f;
		for (int i = 0; i < 48000 * 4; ++i) { float s = n.process(r, 0.f, false); r = za.pasar(s); if (i > 96000) r *= 0.6f; }
		comprobar(n.total[EV_CAIDA] >= 1, "nivel al 60 %: CAÍDA");
	}
	// 5 · reloj distinto
	{
		Nucleo n; n.init(48000.f); float r = 0.f; double fase = 0.0;
		for (int i = 0; i < 48000 * 8; ++i) { n.process(r, 0.f, false); fase += 3001.0 * 1.0001 / 48000.0; r = n.nivel * (float)sin(2.0 * M_PI * fase); }
		comprobar(fabsf(n.derivaPpm - 100.f) < 15.f, "reloj +100 ppm: deriva medida");
		Evidencia E; n.evidencia(E);
		comprobar(mejor(E) == H_RELOJ, "reloj +100 ppm: gana H6 RELOJ");
	}
	// 6 · prueba combinada
	{
		Nucleo n; n.init(48000.f); n.duracion = 1.f; n.descanso = 0.5f; Lazo za; float r = 0.f;
		for (int i = 0; i < 48000 * 2; ++i) { float s = n.process(r, 0.f, false); r = za.pasar(s); }
		n.iniciarPrueba();
		int k = 0;
		while (n.enPrueba() && k < 48000 * 120) {
			float s = n.process(r, 0.f, false);
			bool gt = n.generador(1) > 0.f, cv = n.generador(2) > 0.f;
			for (int c = 0; c < NC; ++c) for (int ch = 0; ch < 8; ++ch) n.carril(c, ch, n.generador(c));
			r = za.pasar(s);
			if (gt && cv && (k % 4000) < 200) r = 0.f;
			k++;
		}
		bool ok = n.terminada;
		for (int q = 0; q < NPRUEBAS; ++q) {
			const uint8_t m = COMBOS[q / NVEL];
			if ((((m & 2) && (m & 4)) != 0) != (n.res[q].n[EV_CORTE] > 0)) ok = false;
		}
		comprobar(ok, "prueba combinada: solo fallan las combinaciones 8GT + 8CV");
	}
	// 7 · H2 DATOS: la expansión se corrompe cuando el byte del 8GT (GT3) está en cero; el ancla lo arregla
	{
		Nucleo n; n.init(48000.f); n.bloque = 15.f; Lazo za, ze(700); Patch p;
		correr(n, za, ze, p, 6.f, 6.f, [](int, bool, float, Nucleo&, float&, float&) {});
		n.iniciarExperimento();
		correr(n, za, ze, p, 240.f, 6.f, [](int i, bool gtAlto, float, Nucleo&, float&, float& re) {
			if (!gtAlto && (i % 14400) < 150) re += 0.25f;     // 3 ms de datos rotos cada 300 ms
		});
		Evidencia E; n.evidencia(E); mostrar(E);
		printf("   fallas de expansión %u · RR(byte GT3 en cero) %.1f · efecto ANCLA %.2f\n", n.total[EV_EXP], E.rrLsb, E.efectoExp[C_ANCLA]);
		comprobar(mejor(E) == H_DATOS && E.puntaje[H_DATOS] > 0.5f, "datos rotos con GT3 en cero: gana H2 DATOS");
		comprobar(E.efectoExp[C_ANCLA] < -1.f, "el ANCLA reduce las fallas de expansión");
	}
	// 8 · H1 MOTOR: cortes cuando el CPU pasa de 90 % (LASTRE lo empeora)
	{
		Nucleo n; n.init(48000.f); n.bloque = 15.f; Lazo za, ze(700); Patch p;
		correr(n, za, ze, p, 6.f, 6.f, [](int, bool, float, Nucleo&, float&, float&) {}, 0.6f);
		n.iniciarExperimento();
		correr(n, za, ze, p, 240.f, 6.f, [](int i, bool, float, Nucleo& nn, float& ra, float& re) {
			if (nn.motor > 0.9f && (i % 24000) < 300) { ra = 0.f; re = 0.f; }
		}, 0.6f);
		Evidencia E; n.evidencia(E); mostrar(E);
		comprobar(mejor(E) == H_MOTOR, "cortes con CPU alto: gana H1 MOTOR");
	}
	// 9 · H3 DENSIDAD: el audio falla con ráfagas (> 20 Hz); el LÍMITE lo arregla
	{
		Nucleo n; n.init(48000.f); n.bloque = 15.f; Lazo za, ze(700); Patch p;
		correr(n, za, ze, p, 6.f, 40.f, [](int, bool, float, Nucleo&, float&, float&) {});
		n.iniciarExperimento();
		correr(n, za, ze, p, 240.f, 40.f, [](int i, bool, float denso, Nucleo& nn, float& ra, float&) {
			if (denso > 0.f && !nn.limite() && (i % 9600) < 120) ra = 0.f;    // por canal, el límite lo baja de 40 a 20 Hz
		});
		Evidencia E; n.evidencia(E); mostrar(E);
		comprobar(mejor(E) == H_DENSIDAD, "cortes con ráfagas que el límite corrige: gana H3 DENSIDAD");
	}
	// 10 · H4 USB: cortes sin CPU ni carga
	{
		Nucleo n; n.init(48000.f); Lazo za; float r = 0.f;
		n.motor = 0.3f;
		for (int i = 0; i < 48000 * 60; ++i) { float s = n.process(r, 0.f, false); r = za.pasar(s); if (i > 96000 && (i % 48000) < 256) r = 0.f; }
		Evidencia E; n.evidencia(E); mostrar(E);
		comprobar(mejor(E) == H_USB, "cortes sin CPU ni carga: gana H4 USB");
	}
	printf(fallos ? "\n%d pruebas fallaron\n" : "\nVIGÍA 2: todas las pruebas pasan\n", fallos);
	return fallos ? 1 : 0;
}
