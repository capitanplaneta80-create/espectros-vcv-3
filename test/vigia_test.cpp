// Pruebas del núcleo de VIGÍA (sin Rack): un lazo simulado con fallas conocidas.
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT
#include "vigia/Nucleo.hpp"
#include <stdio.h>
#include <stdlib.h>
using namespace vigia;

static int fallos = 0;
static void comprobar(bool ok, const char* que) { printf("%s %s\n", ok ? "✓" : "✗", que); if (!ok) fallos++; }

// lazo con latencia fija, ruido pequeño y una falla programable
struct Lazo {
	static const int L = 300;
	float buf[4096] = {};
	int w = 0;
	uint32_t semilla = 12345;
	float ruido() { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return ((semilla & 0xffff) / 65535.f - 0.5f) * 2e-5f; }
	float pasar(float x) { buf[w & 4095] = x; float r = buf[(w - L) & 4095]; w++; return r + ruido(); }
};

int main() {
	// 1 · lazo limpio: engancha y no registra nada
	{
		Nucleo n; n.init(48000.f); Lazo z;
		float r = 0.f;
		for (int i = 0; i < 48000 * 5; ++i) { float s = n.process(r); r = z.pasar(s); }
		comprobar(n.enganchado, "lazo limpio: engancha");
		comprobar(n.nEventos == 0, "lazo limpio: ningún evento falso en 5 s");
		comprobar(fabsf(n.amp - 1.f) < 0.05f, "lazo limpio: amplitud nominal");
		comprobar(fabsf(n.derivaPpm) < 5.f, "lazo limpio: deriva ≈ 0 ppm");
	}
	// 2 · un corte de 256 muestras (un bloque perdido)
	{
		Nucleo n; n.init(48000.f); Lazo z; float r = 0.f;
		for (int i = 0; i < 48000 * 4; ++i) { float s = n.process(r); r = z.pasar(s); if (i >= 48000 * 2 && i < 48000 * 2 + 256) r = 0.f; }
		comprobar(n.total[EV_CORTE] >= 1, "bloque perdido: CORTE detectado");
	}
	// 3 · una muestra perdida (salto de fase y clic)
	{
		Nucleo n; n.init(48000.f); Lazo z; float r = 0.f; bool saltado = false;
		for (int i = 0; i < 48000 * 4; ++i) {
			float s = n.process(r);
			if (i == 48000 * 2 && !saltado) { z.w--; saltado = true; }   // repite una muestra en el lazo
			r = z.pasar(s);
		}
		comprobar(n.total[EV_CLIC] + n.total[EV_SALTO] >= 1, "muestra repetida: CLIC o SALTO detectado");
		comprobar(n.total[EV_CORTE] == 0, "muestra repetida: no se confunde con un corte");
	}
	// 4 · caída de nivel sostenida
	{
		Nucleo n; n.init(48000.f); Lazo z; float r = 0.f;
		for (int i = 0; i < 48000 * 4; ++i) { float s = n.process(r); r = z.pasar(s); if (i > 48000 * 2) r *= 0.6f; }
		comprobar(n.total[EV_CAIDA] >= 1, "nivel al 60 %: CAÍDA detectada");
	}
	// 5 · reloj distinto (remuestreo de +100 ppm) → deriva
	{
		Nucleo n; n.init(48000.f); float r = 0.f; double fase = 0.0;
		for (int i = 0; i < 48000 * 8; ++i) { n.process(r); fase += 3001.0 * 1.0001 / 48000.0; r = n.nivel * (float)sin(2.0 * M_PI * fase); }
		printf("   deriva medida %.1f ppm\n", n.derivaPpm); comprobar(fabsf(n.derivaPpm - 100.f) < 15.f, "reloj +100 ppm: deriva medida");
		int c; float f;
		comprobar(n.veredicto(c, f) == Nucleo::V_RELOJ, "reloj +100 ppm: veredicto RELOJ");
	}
	// 6 · prueba combinada: la falla solo aparece cuando GT y CV están activos a la vez
	{
		Nucleo n; n.init(48000.f); n.duracion = 1.f; n.descanso = 0.5f; Lazo z; float r = 0.f;
		for (int i = 0; i < 48000 * 2; ++i) { float s = n.process(r); r = z.pasar(s); }
		n.iniciarPrueba();
		int k = 0;
		while (n.enPrueba() && k < 48000 * 120) {
			float s = n.process(r);
			bool gt = n.generador(1) > 0.f, cv = n.generador(2) > 0.f;
			for (int c = 0; c < NC; ++c) for (int ch = 0; ch < 8; ++ch) n.carril(c, ch, n.generador(c));
			r = z.pasar(s);
			if (gt && cv && (k % 4000) < 200) r = 0.f;   // cortes cuando coinciden
			k++;
		}
		comprobar(n.terminada, "prueba combinada: recorre las 45 pruebas");
		bool ok = true;
		for (int p = 0; p < NPRUEBAS; ++p) {
			const uint8_t m = COMBOS[p / NVEL];
			const bool ambos = (m & 2) && (m & 4);
			const bool fallo = n.res[p].n[EV_CORTE] > 0;
			if (ambos != fallo) { ok = false; printf("   prueba %d (comb %d, %g Hz): esperado %d, visto %d\n", p, m, VELOCIDADES[p % NVEL], ambos, fallo); }
		}
		comprobar(ok, "prueba combinada: solo fallan las combinaciones con ESX-8GT + ESX-8CV");
		int c; float f; int v = n.veredicto(c, f);
		comprobar(v == Nucleo::V_CARGA, "prueba combinada: veredicto CARGA");
	}
	// 7 · motor al límite
	{
		Nucleo n; n.init(48000.f); Lazo z; float r = 0.f;
		for (int i = 0; i < 48000 * 3; ++i) { float s = n.process(r); r = z.pasar(s); }
		n.motor = 1.2f;
		for (int i = 0; i < 48000 * 3; ++i) { float s = n.process(r); r = z.pasar(s); if (i % 12000 < 256) r = 0.f; }
		int c; float f;
		comprobar(n.veredicto(c, f) == Nucleo::V_MOTOR, "motor al 120 %: veredicto MOTOR");
	}
	printf(fallos ? "\n%d pruebas fallaron\n" : "\nVIGÍA: todas las pruebas pasan\n", fallos);
	return fallos ? 1 : 0;
}
