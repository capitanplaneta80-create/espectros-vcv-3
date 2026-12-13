// Nucleo.hpp — VIGÍA · monitor y diagnóstico de una interfaz DC con expansiones (ES-9, ES-5, ESX-8GT, ESX-8CV)
// Núcleo compartido (sin dependencias de plataforma).
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Tres trabajos al mismo tiempo:
//   · TESTIGO: genera un seno de 3001 Hz que sale por una salida libre de la interfaz y vuelve por una
//     entrada (cable de lazo). Lo demodula en cuadratura y vigila su amplitud (cortes y caídas de
//     nivel), su fase (saltos de muestras y deriva de reloj, en ppm) y su forma (clics: para un seno
//     puro x[n] − 2·cos(ω)·x[n−1] + x[n−2] = 0, así que todo lo que no es cero es una discontinuidad).
//   · CARGA: cuenta los flancos por segundo de cuatro carriles polifónicos (ES-5 propio, ESX-8GT,
//     ESX-8CV y salidas DC) que pasan a través del módulo, y cuántos canales se mueven.
//     Cada evento del testigo queda registrado con la carga que había en ese instante.
//   · PRUEBA COMBINADA: recorre las 15 combinaciones de carriles (de a uno, de a dos, de a tres y los
//     cuatro) a 4, 16 y 64 Hz, con descansos entre pruebas, y anota qué combinación hizo fallar al testigo.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace vigia {

static const float PI_F = 3.14159265358979f;
static const int NC = 4;           // carriles: 0 ES-5 · 1 ESX-8GT · 2 ESX-8CV · 3 salidas DC
static const int NCH = 16;         // canales por carril (polifonía de VCV)
static const int NCOMB = 15;       // combinaciones no vacías de 4 carriles
static const int NVEL = 3;
static const int NPRUEBAS = NCOMB * NVEL;
static const int NEV = 64;         // eventos recordados
static const int NHIST = 240;      // historia del testigo (50 ms por punto = 12 s)
static const float F_TESTIGO = 3001.f;
static const float VELOCIDADES[NVEL] = {4.f, 16.f, 64.f};
// combinaciones ordenadas: de a uno, de a dos, de a tres, todas
static const uint8_t COMBOS[NCOMB] = {1, 2, 4, 8, 3, 5, 9, 6, 10, 12, 7, 11, 13, 14, 15};
// altura de los pulsos de prueba por carril (fracción de 10 V): compuertas a 10 V, CV a 5 V
static const float ALTO[NC] = {1.f, 1.f, 0.5f, 0.5f};

enum Tipo { EV_NADA = 0, EV_CORTE, EV_CAIDA, EV_SALTO, EV_CLIC, EV_MOTOR, N_TIPOS };

struct Evento {
	double t;               // segundos desde el inicio
	uint8_t tipo;
	uint8_t prueba;         // 255 = vigilancia (fuera de la prueba)
	float dur;              // duración (s) de cortes y caídas
	float nivel;            // amplitud del testigo relativa a la nominal
	float motor;            // carga del motor de audio (1 = al límite)
	float tasa[NC];         // flancos por segundo en cada carril
	uint8_t canales[NC];    // canales que se movían
};

struct Resultado {
	uint16_t n[N_TIPOS];
	float nivelMin;
	uint8_t hecha;
};

class Nucleo {
 public:
	// ---- parámetros
	float nivel = 0.5f;          // amplitud del testigo (fracción de 10 V)
	float sensibilidad = 0.5f;   // 0–1
	float duracion = 6.f;        // s por prueba
	float descanso = 1.5f;       // s entre pruebas
	float motor = 0.f;           // carga del motor (la pasa el adaptador; 1 = al límite)

	// ---- lectura
	bool enganchado = false;     // el testigo vuelve y es estable
	float amp = 0.f;             // amplitud que vuelve, relativa a la nominal
	float ampNom = 0.f;          // amplitud de referencia (fracción de la enviada)
	float derivaPpm = 0.f;       // diferencia de reloj entre lo que sale y lo que vuelve
	float tasa[NC] = {};         // flancos por segundo por carril
	uint8_t canales[NC] = {};
	uint32_t total[N_TIPOS] = {};
	Evento ev[NEV];
	uint32_t nEventos = 0;       // eventos totales (el anillo guarda los últimos NEV)
	float hist[NHIST] = {};      // mínimo de amplitud por punto
	uint8_t histMarca[NHIST] = {};
	uint32_t histPos = 0;
	Resultado res[NPRUEBAS];
	int prueba = -1;             // prueba en curso (-1: ninguna)
	int fase = 0;                // 0 descanso · 1 activa
	float tFase = 0.f;
	bool terminada = false;
	double t = 0.0;

	void init(float sr_) {
		sr = sr_;
		dt = 1.f / sr;
		w = 2.f * PI_F * F_TESTIGO / sr;
		k2c = 2.f * cosf(w);
		inc = F_TESTIGO / sr;
		aLp = 1.f - expf(-1.f / (0.0007f * sr));
		borrar();
	}

	void borrar() {
		enganchado = false; tLock = 0.f; amp = 0.f; ampNom = 0.f; derivaPpm = 0.f;
		I1 = I2 = Q1 = Q2 = 0.f; x1 = x2 = 0.f; piso = 0.001f;
		enCorte = enCaida = false; tCorte = tCaida = 0.f;
		refrClic = refrSalto = 0; refrMotor = 0.f;
		memset(total, 0, sizeof(total));
		memset(ev, 0, sizeof(ev));
		nEventos = 0;
		memset(hist, 0, sizeof(hist)); memset(histMarca, 0, sizeof(histMarca)); histPos = 0;
		limpiarResultados();
	}

	void limpiarResultados() {
		for (int i = 0; i < NPRUEBAS; ++i) { memset(&res[i], 0, sizeof(Resultado)); res[i].nivelMin = 1.f; }
		terminada = false;
	}

	void iniciarPrueba() { limpiarResultados(); prueba = 0; fase = 0; tFase = 0.f; fg = 0.f; }
	void detenerPrueba() { prueba = -1; }
	bool enPrueba() const { return prueba >= 0; }

	// valor de prueba para un carril (fracción de 10 V); solo vale si enPrueba()
	float generador(int c) const {
		if (prueba < 0 || fase == 0) return 0.f;
		if (!(COMBOS[prueba / NVEL] & (1 << c))) return 0.f;
		return fg < 0.5f ? ALTO[c] : 0.f;
	}

	// un canal de un carril, en fracción de 10 V (1 V = 0,1). Cuenta los flancos de subida.
	void carril(int c, int ch, float v) {
		if (c < 0 || c >= NC || ch < 0 || ch >= NCH) return;
		bool& e = est[c][ch];
		if (!e && v >= 0.1f) { e = true; cuenta[c]++; mascara[c] |= 1u << ch; }
		else if (e && v < 0.05f) e = false;
	}

	// una muestra: devuelve el testigo (fracción de 10 V) y analiza lo que vuelve (fracción de 10 V)
	float process(float retorno) {
		// ---- testigo
		ph += inc;
		if (ph >= 1.f) ph -= 1.f;
		const float a = 2.f * PI_F * ph;
		const float c = cosf(a), s = sinf(a);
		const float salida = nivel * s;

		// ---- análisis
		const float x = nivel > 1e-4f ? retorno / nivel : 0.f;
		I1 += aLp * (x * c - I1); I2 += aLp * (I1 - I2);
		Q1 += aLp * (x * s - Q1); Q2 += aLp * (Q1 - Q2);
		// clic: residuo del predictor exacto del seno
		const float e = fabsf(x - k2c * x1 + x2);
		x2 = x1; x1 = x;
		const float umbral = fmaxf(0.006f + 0.25f * (1.f - sensibilidad) * (1.f - sensibilidad), 10.f * piso);
		if (refrClic > 0) refrClic--;
		if (enganchado && !enCorte && e > umbral * ampNom) {
			if (refrClic == 0) registrar(EV_CLIC, 0.f);
			refrClic = (int)(0.005f * sr);
		} else {
			piso += 0.0002f * (e / fmaxf(ampNom, 0.05f) - piso);
		}

		// ---- pulsos de prueba
		if (prueba >= 0) {
			fg += VELOCIDADES[prueba % NVEL] * dt;
			if (fg >= 1.f) fg -= 1.f;
			tFase += dt;
			if (fase == 0 && tFase >= descanso) { fase = 1; tFase = 0.f; fg = 0.f; }
			else if (fase == 1 && tFase >= duracion) {
				res[prueba].hecha = 1;
				prueba++; fase = 0; tFase = 0.f;
				if (prueba >= NPRUEBAS) { prueba = -1; terminada = true; }
			}
		}

		if (++div >= DIV) { div = 0; t += DIV * dt; control(DIV * dt); }
		return salida;
	}

	// ---- veredicto: qué explica mejor los eventos registrados
	enum Veredicto { V_SIN_DATOS = 0, V_LIMPIO, V_SIN_RETORNO, V_RELOJ, V_MOTOR, V_CARGA, V_SISTEMA };
	int veredicto(int& carrilDominante, float& fraccion) const {
		carrilDominante = -1; fraccion = 0.f;
		if (!enganchado && nEventos == 0) return t > 2.0 ? V_SIN_RETORNO : V_SIN_DATOS;
		if (fabsf(derivaPpm) > 50.f) return V_RELOJ;
		const int n = (int)(nEventos < (uint32_t)NEV ? nEventos : NEV);
		int fallas = 0, conMotor = 0, conCarga = 0, porCarril[NC] = {};
		for (int i = 0; i < n; ++i) {
			const Evento& E = ev[i];
			if (E.tipo == EV_MOTOR) { conMotor++; fallas++; continue; }
			fallas++;
			if (E.motor > 0.85f) { conMotor++; continue; }
			bool carga = false;
			for (int c = 0; c < NC; ++c) if (E.tasa[c] > 8.f) { porCarril[c]++; carga = true; }
			if (carga) conCarga++;
		}
		if (fallas == 0) return enganchado ? V_LIMPIO : V_SIN_DATOS;
		if (conMotor * 2 >= fallas) { fraccion = (float)conMotor / fallas; return V_MOTOR; }
		if (conCarga * 2 >= fallas) {
			int m = 0;
			for (int c = 1; c < NC; ++c) if (porCarril[c] > porCarril[m]) m = c;
			carrilDominante = m; fraccion = (float)conCarga / fallas;
			return V_CARGA;
		}
		fraccion = (float)(fallas - conMotor - conCarga) / fallas;
		return V_SISTEMA;
	}

 private:
	static const int DIV = 16;
	float sr = 48000.f, dt = 1.f / 48000.f, w = 0.f, k2c = 2.f, aLp = 0.03f;
	float ph = 0.f, inc = 0.0625f;
	float I1 = 0, I2 = 0, Q1 = 0, Q2 = 0, x1 = 0, x2 = 0, piso = 0.001f;
	float tLock = 0.f, thRef = 0.f, thPrev = 0.f, thAcc = 0.f, tDeriva = 0.f;
	bool enCorte = false, enCaida = false;
	float tCorte = 0.f, tCaida = 0.f, refrMotor = 0.f;
	int refrClic = 0, refrSalto = 0, div = 0;
	float fg = 0.f;
	bool est[NC][NCH] = {};
	uint32_t cuenta[NC] = {}, mascara[NC] = {};
	float tTasa = 0.f, tHist = 0.f, histMin = 1.f;
	int iCorte = -1, iCaida = -1;

	static float envolver(float a) {
		while (a > PI_F) a -= 2.f * PI_F;
		while (a < -PI_F) a += 2.f * PI_F;
		return a;
	}
	static int bits(uint32_t m) { int n = 0; while (m) { n += m & 1u; m >>= 1; } return n; }

	int registrar(int tipo, float dur) {
		const int i = (int)(nEventos % NEV);
		Evento& E = ev[i];
		E.t = t; E.tipo = (uint8_t)tipo; E.dur = dur;
		E.prueba = (prueba >= 0 && fase == 1) ? (uint8_t)prueba : 255;
		E.nivel = amp; E.motor = motor;
		for (int c = 0; c < NC; ++c) { E.tasa[c] = tasa[c]; E.canales[c] = canales[c]; }
		nEventos++;
		total[tipo]++;
		if (E.prueba != 255) { Resultado& R = res[E.prueba]; if (R.n[tipo] < 65535) R.n[tipo]++; }
		histMarca[histPos % NHIST] |= (uint8_t)(1 << tipo);
		return i;
	}

	void control(float h) {
		const float amplitud = 2.f * sqrtf(I2 * I2 + Q2 * Q2);
		const float th = atan2f(Q2, I2);

		// ---- carga de los carriles (cada 250 ms)
		tTasa += h;
		if (tTasa >= 0.25f) {
			for (int c = 0; c < NC; ++c) {
				const float r = cuenta[c] / tTasa;
				tasa[c] = r > tasa[c] ? r : tasa[c] + 0.5f * (r - tasa[c]);
				canales[c] = (uint8_t)bits(mascara[c]);
				cuenta[c] = 0; mascara[c] = 0;
			}
			tTasa = 0.f;
		}

		// ---- motor
		if (refrMotor > 0.f) refrMotor -= h;
		if (motor > 0.95f && refrMotor <= 0.f) { registrar(EV_MOTOR, 0.f); refrMotor = 1.f; }

		if (!enganchado) {
			amp = 0.f;
			if (amplitud > 0.3f) {
				tLock += h;
				if (tLock > 0.3f) {
					enganchado = true; ampNom = amplitud; thRef = th; thPrev = th; thAcc = 0.f; tDeriva = 0.f;
					refrSalto = 0;
				}
			} else tLock = 0.f;
		} else {
			amp = amplitud / ampNom;
			if (!enCorte && !enCaida && amp > 0.9f && amp < 1.1f) ampNom += 2e-5f * (amplitud - ampNom);

			// cortes
			if (amp < 0.3f) {
				if (!enCorte) { enCorte = true; tCorte = 0.f; iCorte = registrar(EV_CORTE, 0.f); }
				tCorte += h;
				if (iCorte >= 0) ev[iCorte].dur = tCorte;
				if (tCorte > 3.f) { enganchado = false; tLock = 0.f; enCorte = false; }   // sin retorno
			} else if (amp > 0.5f && enCorte) enCorte = false;

			// caídas de nivel sostenidas
			if (!enCorte && amp < 0.85f) {
				tCaida += h;
				if (tCaida > 0.1f && !enCaida) { enCaida = true; iCaida = registrar(EV_CAIDA, tCaida); }
				if (enCaida && iCaida >= 0) ev[iCaida].dur = tCaida;
			} else if (amp > 0.9f) { tCaida = 0.f; enCaida = false; }

			// saltos de fase (muestras perdidas o repetidas)
			if (refrSalto > 0) refrSalto--;
			const float d = envolver(th - thRef);
			if (!enCorte && amp > 0.6f && fabsf(d) > 0.25f) {
				if (refrSalto == 0) registrar(EV_SALTO, 0.f);
				refrSalto = (int)(0.02f / h);
				thRef = th;
			} else thRef = envolver(thRef + 0.004f * d);

			// deriva de reloj
			thAcc += envolver(th - thPrev); thPrev = th;
			tDeriva += h;
			if (tDeriva >= 2.f) {
				const float ppm = -thAcc / tDeriva / (2.f * PI_F * F_TESTIGO) * 1e6f;
				derivaPpm += 0.5f * (ppm - derivaPpm);
				thAcc = 0.f; tDeriva = 0.f;
			}
		}

		// ---- resultado de la prueba en curso
		if (prueba >= 0 && fase == 1 && enganchado) {
			Resultado& R = res[prueba];
			if (amp < R.nivelMin) R.nivelMin = amp;
		}

		// ---- historia para la pantalla
		const float vis = enganchado ? amp : 0.f;
		if (vis < histMin) histMin = vis;
		tHist += h;
		if (tHist >= 0.05f) {
			histPos++;
			hist[histPos % NHIST] = histMin;
			histMarca[histPos % NHIST] = 0;
			histMin = 2.f; tHist = 0.f;
		}
	}
};

}  // namespace vigia
