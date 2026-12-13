// Pruebas del núcleo de UMBRALES (sin Rack): lazos simulados, errores fabricados y el presupuesto.
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT
#include "umbrales/Nucleo.hpp"
#include "umbrales/LectorPerfil.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <fstream>
#include <sstream>
using namespace umbrales;

static int fallos = 0;
static void comprobar(bool ok, const char* que) { printf("%s %s\n", ok ? "✓" : "✗", que); if (!ok) fallos++; }
static const float SR = 48000.f;

struct Banco {
	Nucleo n;
	Entradas in;
	Salidas out;
	explicit Banco(uint32_t semilla = 1234) {
		n.init(SR);
		memset(&in, 0, sizeof(in));
		memset(&out, 0, sizeof(out));
		for (uint32_t i = 0; i < semilla % 97; ++i) n.process(in, out);   // otra semilla efectiva: otro punto del azar
	}
	void correr(float seg) { const int N = (int)(seg * SR); for (int i = 0; i < N; ++i) n.process(in, out); }
	// flancos de subida en una sección (canales 1–7)
	int flancos(float seg, int s = ES5) {
		int f = 0; float prev[NCH];
		for (int c = 0; c < NCH; ++c) prev[c] = out.v[s][c];   // una compuerta que ya estaba alta no es un evento nuevo
		const int N = (int)(seg * SR);
		for (int i = 0; i < N; ++i) {
			n.process(in, out);
			for (int c = 0; c < 7; ++c) { if (out.v[s][c] > 0.1f && prev[c] <= 0.1f) f++; prev[c] = out.v[s][c]; }
		}
		return f;
	}
};

int main() {
	// 1 · el perfil Mantis del núcleo y el de res/perfiles/mantis.txt son el mismo
	{
		Perfil a, b; perfilMantis(a);
		std::ifstream f("res/perfiles/mantis.txt");
		std::stringstream ss; ss << f.rdbuf();
		std::string err;
		const bool ok = leerPerfil(ss.str(), b, err);
		if (!ok) printf("   %s\n", err.c_str());
		comprobar(ok && memcmp(&a, &b, sizeof(Perfil)) == 0, "res/perfiles/mantis.txt = perfil Mantis incorporado");
		comprobar(a.nVoces == 4 && a.r[ES5][0].voz == a.r[DC][0].voz && a.r[DC][3].tipo == T_LIBRE, "cuatro voces (West Pest desconectado); Victor une V/OCT, GATE, VCA y X/Y");
		comprobar(a.r[GT][7].tipo == T_RESERVADO && a.r[CV][7].tipo == T_RESERVADO && a.r[DC][7].tipo == T_RESERVADO, "canales 8 reservados: ancla, testigo y lazo");
		bool todos = true;
		const char* otros[3] = {"res/perfiles/mantis_abismo.txt", "res/perfiles/mantis_ambiental.txt", "res/perfiles/mantis_espacios.txt"};
		for (int i = 0; i < 3; ++i) {
			std::ifstream g(otros[i]); std::stringstream t; t << g.rdbuf();
			Perfil v;
			if (!leerPerfil(t.str(), v, err) || v.escala == a.escala || memcmp(v.r, a.r, sizeof(a.r)) != 0) todos = false;
		}
		comprobar(todos, "los perfiles de escala de los parches tienen el cableado del Mantis y otra escala");
		Perfil q;
		comprobar(!leerPerfil("DC 9 altura\n", q, err) && !leerPerfil("XX 1 altura\n", q, err) && !leerPerfil("DC 1 altura 3 1\n", q, err),
			"el lector rechaza canal 9, sección desconocida y rango invertido");
	}
	// 1b · transparencia: con AGENCIA 0 y DENSIDAD 0 el parche pasa intacto (salvo los canales reservados)
	{
		Banco b; uint32_t z = 3; bool igual = true;
		for (int s = 0; s < NSEC; ++s) b.in.nCarril[s] = 8;
		for (int i = 0; i < (int)(3 * SR); ++i) {
			for (int s = 0; s < NSEC; ++s) for (int c = 0; c < NCH; ++c) { z ^= z << 13; z ^= z >> 17; z ^= z << 5; b.in.carril[s][c] = ((z % 2001) / 1000.f - 1.f); }
			b.n.process(b.in, b.out);
			for (int s = 0; s < NSEC; ++s) for (int c = 0; c < 7; ++c) if (b.out.v[s][c] != b.in.carril[s][c]) igual = false;
		}
		comprobar(igual, "AGENCIA 0 y DENSIDAD 0: las alturas, timbres y compuertas del parche pasan sin cambios");
	}
	// 2 · DENSIDAD: eventos por segundo y el tope de 64
	{
		bool ok = true;
		const float ds[3] = {2.f, 8.f, 20.f};
		for (int i = 0; i < 3; ++i) {
			Banco b; b.n.ctl.mutacion = 0.f; b.n.ctl.densidad[ES5] = ds[i]; b.n.ctl.intensidad[ES5] = 0.1f;
			const float tasa = b.flancos(20.f) / 20.f;
			printf("   densidad %.0f → %.2f eventos/s\n", ds[i], tasa);
			if (fabsf(tasa - ds[i]) > ds[i] * 0.1f + 0.3f) ok = false;
		}
		comprobar(ok, "DENSIDAD se cumple (euclidiano)");
		Banco b; b.n.ctl.mutacion = 1.f; b.n.ctl.densidad[ES5] = 64.f; b.n.ctl.intensidad[ES5] = 0.f; b.n.ctl.velocidad[ES5] = 1.f;
		const float tasa = b.flancos(10.f) / 10.f;
		printf("   64 eventos/s con MUTACIÓN 1 → %.1f\n", tasa);
		comprobar(tasa <= 64.5f && tasa > 30.f, "nunca más de 64 eventos/s por sección");
	}
	// 3 · alturas cuantizadas a la escala y dentro de −1 … +2 V
	{
		Banco b; b.n.ctl.densidad[ES5] = 12.f; b.n.ctl.densidad[DC] = 12.f; b.n.ctl.intensidad[DC] = 1.f; b.n.ctl.mutacion = 0.6f;
		bool fuera = false, noEscala = false;
		int distintas = 0; float vistas[64]; int nv = 0;
		for (int i = 0; i < (int)(10 * SR); ++i) {
			b.n.process(b.in, b.out);
			const int cs[5] = {0, 2, 3, 4, 5};
			for (int j = 0; j < 5; ++j) {
				const float o = b.out.v[DC][cs[j]] * 10.f;
				if (o < -1.0001f || o > 2.0001f) fuera = true;
				const int semi = (int)floorf(o * 12.f + 0.5f);
				if (fabsf(o * 12.f - semi) > 1e-3f || !(b.n.perfilActual().escala & (1 << (((semi % 12) + 12) % 12)))) noEscala = true;
				if (i % 4800 == 0 && nv < 64) {
					bool nueva = true;
					for (int k = 0; k < nv; ++k) if (vistas[k] == o) nueva = false;
					if (nueva) { vistas[nv++] = o; distintas++; }
				}
			}
		}
		printf("   %d alturas distintas\n", distintas);
		comprobar(!fuera && !noEscala && distintas >= 5, "alturas en la pentatónica y dentro del rango del perfil");
	}
	// 4 · canales reservados
	{
		Banco b; float mn = 9, mx = -9; int altos = 0; bool piloto = false; int niveles[9] = {};
		for (int i = 0; i < (int)SR; ++i) {
			b.n.process(b.in, b.out);
			if (b.out.v[GT][7] > 0.9f) altos++;
			const float e = b.out.v[CV][7];
			mn = fminf(mn, e); mx = fmaxf(mx, e); niveles[(int)floorf(e * 10.f + 0.5f) + 4] = 1;
			if (fabsf(b.out.v[DC][7]) == 0.2f) piloto = true;
		}
		int nn = 0; for (int k = 0; k < 9; ++k) nn += niveles[k];
		comprobar(altos == (int)SR, "ancla: canal 8 del 8GT siempre alto, como en VIGÍA");
		comprobar(mn >= -0.4001f && mx <= 0.4001f && nn >= 7, "testigo: escalera de 9 niveles entre −4 y +4 V");
		comprobar(piloto, "piloto del lazo en la salida 8 del ES-9");
	}
	// 5 · lazo: latencia, corte real y testigo (con retardo y ganancia distintos de 1)
	{
		const int Ls[2] = {1234, 9000};   // 26 ms y 188 ms
		for (int q = 0; q < 2; ++q) {
			Banco b; b.in.nRetorno = 9;
			const int L = Ls[q];
			float* dc = new float[L + 1](); float* cv = new float[L + 1]();
			int w = 0;
			uint32_t z = 99;
			auto paso = [&](bool cortar, bool ruido) {
				b.n.process(b.in, b.out);
				dc[w] = b.out.v[DC][7]; cv[w] = b.out.v[CV][7]; w = (w + 1) % (L + 1);
				z ^= z << 13; z ^= z >> 17; z ^= z << 5;
				b.in.retorno[1] = cortar ? 0.f : dc[w] * 0.9f;
				b.in.retorno[6] = ruido ? (z % 1000) / 2500.f : cv[w] * 0.97f + 0.003f;
			};
			for (int i = 0; i < (int)(8 * SR); ++i) paso(false, false);
			const float esperada = L / SR * 1000.f;
			printf("   lazo %.1f ms → medido %.2f ms · testigo r = %.3f, retraso %d escalones\n", esperada, b.n.latenciaMs, b.n.testigoR, b.n.testigoRetraso);
			comprobar(b.n.estadoLazo == S_ENGANCHADO && fabsf(b.n.latenciaMs - esperada) < 0.5f, q ? "lazo de 188 ms: engancha y mide la latencia" : "lazo de 26 ms: engancha y mide la latencia");
			comprobar(b.n.estadoTestigo == S_ENGANCHADO, q ? "testigo enganchado con 188 ms de retraso" : "testigo enganchado con 26 ms de retraso");
			comprobar(b.n.nErrores == 0, "sin errores falsos");
			if (q == 0) {
				for (int i = 0; i < 480; ++i) paso(true, false);   // un bloque perdido de 10 ms
				for (int i = 0; i < (int)(0.05f * SR); ++i) paso(false, false);
				comprobar(b.n.nErrores == 1 && b.n.registro[0].tipo == E_LAZO, "un bloque perdido de 10 ms se registra como error real");
				for (int i = 0; i < (int)(3 * SR); ++i) paso(false, true);
				comprobar(b.n.estadoTestigo == S_DESORDENADO, "si llega otra cosa, el testigo dice desordenado");
			}
			delete[] dc; delete[] cv;
		}
		Banco b; b.in.nRetorno = 9; b.correr(3.f);
		comprobar(b.n.estadoTestigo == S_SIN_SENAL && b.n.estadoLazo == S_SIN_SENAL, "sin cables de lazo: sin señal");
	}
	// 6 · error simulado: el modelo de bits del ES-5 y el corte de bloque
	{
		Banco b(77); b.n.ctl.borde = 1.f; b.n.ctl.mutacion = 0.f;   // desfase exacto de −1
		bool bits = false, corte = false, modelo = true, sube = false;
		uint32_t prev = 0;
		for (int i = 0; i < (int)(20 * SR); ++i) {
			b.n.process(b.in, b.out);
			if (b.out.error > 0.f) sube = true;
			if (b.n.nErrores > prev) {
				prev = b.n.nErrores;
				const int t = b.n.registro[(prev - 1) % NREG].tipo;
				// sin compuertas encendidas el byte de GT3 vale 0 (o solo el ancla): −1 enciende el resto del 8GT
				if (t == E_BITS_SIM) { bits = true; for (int c = 0; c < 7; ++c) if (b.out.v[GT][c] < 0.9f) modelo = false; }
				if (t == E_CORTE_SIM) { corte = true; for (int c = 0; c < 7; ++c) if (b.out.v[DC][c] != 0.f) modelo = false; }
			}
		}
		printf("   %u errores simulados en 20 s\n", b.n.nErrores);
		comprobar(bits && corte, "en la zona de error aparecen los dos gestos del fallo");
		comprobar(modelo, "desfase de −1 con GT3 en cero: el 8GT se enciende; el corte calla el ES-9");
		comprobar(sube, "la salida ERROR marca cada error");
		comprobar(b.out.v[GT][7] > 0.9f, "el ancla sigue alta durante el error simulado");
		Banco q; q.n.ctl.borde = 0.65f; q.correr(5.f);
		comprobar(q.n.nErrores == 0, "al límite no hay errores simulados");
	}
	// 7 · BORDE: cuidado, lastre y tope de tiempo del error real
	{
		Banco b; b.n.ctl.densidad[ES5] = 20.f; b.n.carga = 0.9f; b.correr(3.f);
		comprobar(b.n.techo < 0.3f && b.n.lastre() == 0, "cuidado: con CPU al 90 % baja su actividad y no pone lastre");
		Banco l; l.n.ctl.borde = 0.6999f; l.n.carga = 0.5f; l.correr(3.f);
		comprobar(fabsf(l.n.objetivo - 0.85f) < 0.01f && l.n.lastre() > 0, "al límite: el lastre empuja la CPU hacia 85 %");
		l.n.ctl.borde = 0.f; l.correr(0.01f);
		comprobar(l.n.lastre() == 0, "al volver la perilla el lastre se suelta");
		Banco r; r.n.opc.errorReal = true; r.n.ctl.borde = 1.f; r.n.carga = 0.97f; r.correr(4.f);
		bool tope = false, motor = false;
		for (uint32_t i = 0; i < r.n.nErrores && i < (uint32_t)NREG; ++i) { tope |= r.n.registro[i].tipo == E_TOPE; motor |= r.n.registro[i].tipo == E_MOTOR; }
		comprobar(tope && r.n.objetivo <= 0.8f, "error real: tras 3 s sobre el umbral, enfría");
		comprobar(motor, "CPU sobre 95 % se registra como error real del motor");
	}
	// 7b · el lastre contra un medidor lento como el de Rack: no se pasa de 95 % y suelta si el parche sube
	{
		Banco b; b.n.nsPorIteracion = 1.f; b.n.ctl.borde = 0.6999f;   // objetivo 85 %
		const float base = 0.5f, porMuestra = 1e9f / SR;   // ns disponibles por muestra
		float real = base, medido = base, maximo = 0.f;
		for (int i = 0; i < (int)(40 * SR); i += 32) {
			for (int k = 0; k < 32; ++k) b.n.process(b.in, b.out);
			const float objetivo = base + b.n.lastre() * b.n.nsPorIteracion / porMuestra;   // CPU que pide el lastre
			real += (objetivo - real) * (32.f / SR / 0.3f);
			medido += (real - medido) * (32.f / SR / 1.0f);   // el medidor mira ~1 s hacia atrás
			b.n.carga = medido;
			if (i > (int)(5 * SR)) maximo = fmaxf(maximo, medido);
		}
		printf("   lastre con medidor lento: CPU final %.0f %%, máximo %.0f %%\n", medido * 100.f, maximo * 100.f);
		comprobar(fabsf(medido - 0.85f) < 0.04f && maximo < 0.95f, "al límite: llega a 85 % sin pasarse de 95 %");
		b.n.carga = 1.2f; b.correr(0.01f);
		comprobar(b.n.lastre() == 0 && b.n.frenos > 0, "si la CPU pasa de 95 % sin el error real armado, el lastre se suelta al instante");
		b.n.carga = 0.9f; b.correr(1.5f);
		comprobar(b.n.lastre() == 0, "y espera 2 s antes de volver a empujar");
		Banco q; q.n.ctl.borde = 0.6f; q.n.carga = 0.9f; q.correr(2.f);
		comprobar(q.n.lastre() == 0 && q.n.parcheSobreObjetivo, "si el parche solo ya pasa el objetivo, no hay lastre y la pantalla lo dice");
	}
	// 8 · gestos
	{
		Banco b; b.n.ctl.densidad[DC] = 30.f; b.n.ctl.intensidad[DC] = 1.f; b.correr(1.f);
		b.n.ctl.gesto[DC] = G_SOSTENER; b.correr(0.01f);
		const float congelado = b.out.v[DC][0];
		b.correr(2.f);
		comprobar(b.out.v[DC][0] == congelado, "sostener congela la sección");
		Banco a, c, f;
		a.n.ctl.densidad[ES5] = 16.f; a.n.ctl.mutacion = 0.f; a.n.ctl.intensidad[ES5] = 0.1f;
		c.n.ctl = a.n.ctl; c.n.ctl.gesto[ES5] = G_CRIBA;
		f.n.ctl = a.n.ctl; f.n.ctl.gesto[ES5] = G_FRICCION;
		const int fa = a.flancos(10.f), fc = c.flancos(10.f), ff = f.flancos(10.f);
		printf("   abierto %d · criba %d · fricción %d\n", fa, fc, ff);
		comprobar(fabsf((float)fc / fa - 0.375f) < 0.06f, "criba deja pasar 3 de cada 8");
		comprobar(fabsf((float)ff / fa - 1.f) < 0.15f, "fricción retrasa sin quitar");
	}
	// 9 · RELOJ
	{
		Banco b; b.in.hayReloj = true; b.n.ctl.velocidad[ES5] = 0.5f; b.n.ctl.densidad[ES5] = 2.f; b.n.ctl.mutacion = 0.f;
		const int per = (int)(SR / 2.f); int f = 0; float prev = 0.f;
		for (int i = 0; i < (int)(10 * SR); ++i) {
			b.in.reloj = (i % per) < 100 ? 1.f : 0.f;
			b.n.process(b.in, b.out);
			const float g = b.out.v[ES5][0] + b.out.v[ES5][1] + b.out.v[ES5][2] + b.out.v[ES5][3];
			if (g > 0.1f && prev <= 0.1f) f++;
			prev = g;
		}
		comprobar(fabsf(b.n.relojHz - 2.f) < 0.01f && abs(f - 20) <= 2, "RELOJ de 2 Hz y ×1: dos eventos por segundo");
	}
	// 10 · escenas
	{
		Escenas e; Controles c; c.densidad[0] = 1.f;
		e.boton(0, true, 1.f, c, 1.f); e.boton(0, false, 0.01f, c, 1.f);
		Controles d = c; d.borde = 1.f; d.densidad[0] = 33.f; d.gesto[0] = G_CRIBA;
		e.guardar(1, d);
		e.boton(0, true, 0.1f, d, 1.f); e.boton(0, false, 0.01f, d, 1.f);
		Controles cur = d; e.paso(0.5f, cur);
		const bool mitad = fabsf(cur.borde - 0.5f) < 1e-4f && fabsf(cur.densidad[0] - 17.f) < 1e-3f;
		e.paso(0.6f, cur);
		comprobar(e.guardada[0] && mitad && cur.borde == 0.f && cur.gesto[0] == G_ABIERTO && !e.enTransicion, "escenas: sostener guarda, clic recupera con transición");
	}
	// 11 · organismo: oye los ataques y propone; TOMAR le quita el control
	{
		Banco b(9); b.n.ctl.agencia = 1.f; b.in.nRetorno = 1;
		uint32_t z = 7; int f = 0; float prev = 0.f;
		for (int i = 0; i < (int)(20 * SR); ++i) {
			const int fase = i % (int)(0.3f * SR);
			z ^= z << 13; z ^= z >> 17; z ^= z << 5;
			b.in.retorno[0] = fase < 2000 ? ((z % 2000) / 1000.f - 1.f) * 0.4f * (1.f - fase / 2000.f) : 0.f;
			b.n.process(b.in, b.out);
			const float g = b.out.v[ES5][0] + b.out.v[ES5][1] + b.out.v[ES5][2] + b.out.v[ES5][3];
			if (g > 0.1f && prev <= 0.1f) f++;
			prev = g;
		}
		printf("   ataques oídos %.2f/s (golpes cada 300 ms) · regla %s\n", b.n.ataques, NOMBRE_REGLA[b.n.regla]);
		comprobar(b.n.ataques > 2.5f && b.n.ataques < 4.2f, "el oído cuenta los ataques del retorno");
		comprobar(f > 10, "con AGENCIA 1 el organismo toca aunque DENSIDAD esté en 0");
		b.n.tomar(true); b.correr(2.f);
		const int fl = b.flancos(3.f);
		if (fl) printf("   tras TOMAR: %d flancos, agencia %.3f, densidad ES-5 %.3f\n", fl, b.n.agenciaEf, b.n.densEf[ES5]);
		comprobar(b.n.agenciaEf < 0.01f && fl == 0, "TOMAR devuelve el control a quien toca");
	}
	// 12 · VIGÍA al lado: sus fallas cuentan como errores reales
	{
		Banco b; b.n.vecinoVigia(5); b.correr(0.01f); b.n.vecinoVigia(7);
		comprobar(b.n.nErrores == 1 && b.n.registro[0].tipo == E_VIGIA, "una falla nueva de VIGÍA se registra");
	}
	// 13 · presupuesto: memoria y CPU, todo al máximo
	{
		static Nucleo n;
		printf("   estado: %u bytes\n", (unsigned)sizeof(n));
		comprobar(sizeof(n) <= 32768, "el estado cabe en 32 KB");
		Banco b; b.in.nRetorno = 9; b.in.hayReloj = true;
		for (int s = 0; s < NSEC; ++s) { b.in.nCarril[s] = 8; b.n.ctl.densidad[s] = 64.f; b.n.ctl.intensidad[s] = 1.f; b.n.ctl.gesto[s] = G_FRICCION; }
		b.n.ctl.agencia = 0.5f; b.n.ctl.mutacion = 0.5f; b.n.ctl.borde = 0.9f;
		const int N = (int)(30 * SR);
		const clock_t t0 = clock();
		for (int i = 0; i < N; ++i) {
			b.in.reloj = (i % 12000) < 50 ? 1.f : 0.f;
			for (int k = 0; k < 9; ++k) b.in.retorno[k] = b.out.v[DC][k % 8] * 0.3f;
			b.n.process(b.in, b.out);
		}
		const double seg = (double)(clock() - t0) / CLOCKS_PER_SEC;
		const double cpu = seg / 30.0 * 100.0;
		printf("   %.0f ns por muestra = %.2f %% de un núcleo a 48 kHz (sin contar el lastre)\n", seg / N * 1e9, cpu);
		comprobar(cpu < 2.0, "menos de 2 % de CPU, para no ser la causa del umbral que explora");
	}
	printf(fallos ? "\n%d pruebas fallaron\n" : "\nUMBRALES: todas las pruebas pasan\n", fallos);
	return fallos ? 1 : 0;
}
