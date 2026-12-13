// Nucleo.hpp — VIGÍA 2 · laboratorio de hipótesis para una interfaz DC con expansiones
// (ES-9 + ES-5 + ESX-8GT + ESX-8CV). Núcleo compartido, sin dependencias de plataforma.
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// VIGÍA no adivina: pone a prueba seis hipótesis sobre por qué el sistema falla y acumula evidencia
// a favor o en contra de cada una.
//
//   H1 MOTOR     el CPU no alcanza, se pierden bloques y con ellos los datos de las expansiones.
//   H2 DATOS     el flujo numérico del ES-5 se corrompe con ciertos patrones de bits. Los foros
//                describen expansiones que enloquecen cuando un 8GT vecino tiene todo apagado y que
//                se arreglan con un voltaje constante en otro conector. En el codificador, el ES-5
//                propio es el byte alto, GT2 el medio y GT3 el bajo: si el byte bajo es cero, un
//                redondeo de −1 en la conversión decimal→entero "toma prestado" del byte de GT2.
//   H3 DENSIDAD  muchas compuertas por segundo (ráfagas, osciladores lentos en compuertas).
//   H4 USB       cortes sin CPU alto ni carga: USB, driver, hub.
//   H5 FUENTE    fallas cuando muchas compuertas están altas a la vez (más módulos disparando).
//   H6 RELOJ     el motor y la interfaz no corren a la misma frecuencia (deriva en ppm).
//
// Instrumentos:
//   · TESTIGO de audio (3001 Hz, salida libre → entrada libre): cortes, caídas, saltos, clics, deriva.
//   · TESTIGO de expansión: una escalera de voltajes conocidos por el canal 8 del carril 8CV,
//     que vuelve por una entrada del ES-9 (cable ESX-8CV 8 → entrada libre). Mide directamente si
//     los datos que viajan por el ES-5 llegan intactos.
//   · CONTEXTO: estado de los cuatro carriles (ES-5, 8GT, 8CV, DC) en cada falla: flancos por
//     segundo, compuertas altas, byte de GT3 en cero, compuerta 8 del ES-5.
//   · EXPERIMENTO: alterna condiciones mientras suena el patch y compara tasas de falla:
//       BASE · ANCLA (canal 8 del carril 8GT siempre alto) · LÍMITE (compuertas a ≤ 20 Hz) ·
//       LASTRE (carga extra de CPU).
//   · PRUEBA COMBINADA: 15 combinaciones de carriles × 3 velocidades, sin el patch.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace vigia {

static const float PI_F = 3.14159265358979f;
static const int NC = 4;           // carriles: 0 ES-5 propio · 1 ESX-8GT · 2 ESX-8CV · 3 salidas DC
static const int NCH = 16;
static const int NCOMB = 15;
static const int NVEL = 3;
static const int NPRUEBAS = NCOMB * NVEL;
static const int NEV = 96;
static const int NHIST = 240;
static const float F_TESTIGO = 3001.f;
static const float VELOCIDADES[NVEL] = {4.f, 16.f, 64.f};
static const uint8_t COMBOS[NCOMB] = {1, 2, 4, 8, 3, 5, 9, 6, 10, 12, 7, 11, 13, 14, 15};
static const float ALTO[NC] = {1.f, 1.f, 0.5f, 0.5f};
static const int CANAL_EXP = 7;     // canal 8 del carril 8CV: testigo de expansión
static const int CANAL_ANCLA = 7;   // canal 8 del carril 8GT: ancla

enum Tipo { EV_NADA = 0, EV_CORTE, EV_CAIDA, EV_SALTO, EV_CLIC, EV_MOTOR, EV_EXP, N_TIPOS };
enum Cond { C_BASE = 0, C_ANCLA, C_LIMITE, C_LASTRE, N_COND };
enum Hip { H_MOTOR = 0, H_DATOS, H_DENSIDAD, H_USB, H_FUENTE, H_RELOJ, N_HIP };

struct Evento {
	double t;
	uint8_t tipo, prueba, cond, altas;
	uint8_t lsbCero, gate8;
	float dur, nivel, motor;
	float tasa[NC];
};

struct Resultado { uint16_t n[N_TIPOS]; float nivelMin; uint8_t hecha; };   // hecha: 0 no · 1 sí · 2 sin testigo

// lo que respalda o refuta cada hipótesis (para la pantalla y el informe)
struct Evidencia {
	float puntaje[N_HIP];       // −1 refutada … +1 respaldada
	int datos[N_HIP];           // cuántas observaciones la sostienen
	float fracMotor;            // fallas con CPU > 85 %
	float rrLsb;                // riesgo relativo de fallas de expansión con el byte de GT3 en cero
	float rrDenso, rrMuchas;    // riesgo relativo con ráfagas / con ≥ 4 compuertas altas
	float fracSinCausa;         // fallas de audio sin CPU ni carga
	float efecto[N_COND];       // log2(tasa de falla en la condición / tasa en BASE)
	float efectoExp[N_COND];    // ídem, solo fallas de expansión
};

class Nucleo {
 public:
	// ---- parámetros
	float nivel = 0.5f;
	float sensibilidad = 0.5f;
	float duracion = 6.f;        // s por prueba combinada
	float descanso = 1.5f;
	float bloque = 20.f;         // s por condición en el experimento
	float motor = 0.f;           // carga del motor (1 = al límite) — la escribe el adaptador
	bool anclaFija = false, limiteFijo = false;

	// ---- testigo de audio
	bool enganchado = false;
	float amp = 0.f, ampNom = 0.f, derivaPpm = 0.f;
	// ---- testigo de expansión
	bool expActivo = false;      // hay algo conectado al retorno de expansión
	bool expEnganchado = false;
	int expLatencia = 0;
	float expGanancia = 1.f, expError = 0.f;   // error medio reciente (fracción de 10 V)
	float llegaAudio = 0.f, llegaExp = 0.f;    // lo que entra por cada retorno (pico, fracción de 10 V)
	// ---- contexto
	float tasa[NC] = {};
	uint8_t canales[NC] = {};
	int altas = 0;               // compuertas altas ahora (ES-5 + 8GT)
	bool lsbCero = false, gate8 = false;
	// ---- registro
	uint32_t total[N_TIPOS] = {};
	Evento ev[NEV];
	uint32_t nEventos = 0;
	float hist[NHIST] = {};
	uint8_t histMarca[NHIST] = {};
	uint32_t histPos = 0;
	// ---- prueba combinada
	Resultado res[NPRUEBAS];
	int prueba = -1, fase = 0;
	float tFase = 0.f;
	bool terminada = false;
	// ---- experimento
	bool experimento = false;
	int cond = C_BASE, ronda = 0;
	float tBloque = 0.f;
	float segCond[N_COND] = {};
	uint32_t fallasCond[N_COND] = {}, fallasExpCond[N_COND] = {};
	double t = 0.0;

	void init(float sr_) {
		sr = sr_; dt = 1.f / sr;
		w = 2.f * PI_F * F_TESTIGO / sr; k2c = 2.f * cosf(w); inc = F_TESTIGO / sr;
		aLp = 1.f - expf(-1.f / (0.0007f * sr));
		pasoRapido = (int)(0.04f * sr); pasoLento = (int)(0.35f * sr); pasoExp = pasoLento;
		borrar();
	}

	void borrar() {
		enganchado = false; tLock = 0.f; amp = ampNom = derivaPpm = 0.f;
		I1 = I2 = Q1 = Q2 = x1 = x2 = 0.f; piso = 0.001f;
		enCorte = enCaida = false; tCorte = tCaida = 0.f; refrClic = refrSalto = 0; refrMotor = 0.f;
		reiniciarExp();
		memset(total, 0, sizeof(total)); memset(ev, 0, sizeof(ev)); nEventos = 0;
		memset(hist, 0, sizeof(hist)); memset(histMarca, 0, sizeof(histMarca)); histPos = 0;
		memset(tCtx, 0, sizeof(tCtx)); memset(tCtxIn, 0, sizeof(tCtxIn)); memset(nCtx, 0, sizeof(nCtx));
		memset(segCond, 0, sizeof(segCond)); memset(fallasCond, 0, sizeof(fallasCond)); memset(fallasExpCond, 0, sizeof(fallasExpCond));
		limpiarResultados();
	}
	void limpiarResultados() {
		for (int i = 0; i < NPRUEBAS; ++i) { memset(&res[i], 0, sizeof(Resultado)); res[i].nivelMin = 1.f; }
		terminada = false;
	}

	// ---- prueba combinada
	void iniciarPrueba() { detenerExperimento(); limpiarResultados(); prueba = 0; fase = 0; tFase = 0.f; fg = 0.f; }
	void detenerPrueba() { prueba = -1; }
	bool enPrueba() const { return prueba >= 0; }
	float generador(int c) const {
		if (prueba < 0 || fase == 0) return 0.f;
		if (!(COMBOS[prueba / NVEL] & (1 << c))) return 0.f;
		return fg < 0.5f ? ALTO[c] : 0.f;
	}

	// ---- experimento
	void iniciarExperimento() {
		detenerPrueba(); experimento = true; ronda = 0; ordenIdx = 0; barajar(); cond = orden[0]; tBloque = 0.f;
		memset(segCond, 0, sizeof(segCond)); memset(fallasCond, 0, sizeof(fallasCond)); memset(fallasExpCond, 0, sizeof(fallasExpCond));
	}
	void detenerExperimento() { experimento = false; cond = C_BASE; }
	bool ancla() const { return anclaFija || (experimento && cond == C_ANCLA); }
	bool limite() const { return limiteFijo || (experimento && cond == C_LIMITE); }
	bool lastre() const { return experimento && cond == C_LASTRE; }

	// filtro de LÍMITE: compuertas con al menos 50 ms entre flancos de subida (carriles 0 y 1)
	float limitar(int c, int ch, float v) {
		if (c > 1 || ch < 0 || ch >= NCH) return v;
		if (limEspera[c][ch] > 0) limEspera[c][ch]--;
		if (!limite()) { limSal[c][ch] = v >= 0.1f; return v; }
		bool& s = limSal[c][ch];
		if (!s && v >= 0.1f) {
			if (limEspera[c][ch] == 0) { s = true; limEspera[c][ch] = (int)(0.05f * sr); }
			else return 0.f;
		} else if (s && v < 0.05f) s = false;
		return s ? v : 0.f;
	}

	// estado de un canal de un carril (fracción de 10 V), ya con lo que realmente sale
	void carril(int c, int ch, float v) {
		if (c < 0 || c >= NC || ch < 0 || ch >= NCH) return;
		bool& e = est[c][ch];
		if (!e && v >= 0.1f) { e = true; cuenta[c]++; mascara[c] |= 1u << ch; alto[c] |= 1u << ch; }
		else if (e && v < 0.05f) { e = false; alto[c] &= ~(1u << ch); }
	}

	// testigo de expansión: valor a escribir en el canal 8 del carril 8CV (fracción de 10 V)
	float testigoExp() const { return expNivel; }

	// una muestra: devuelve el testigo de audio; analiza ambos retornos (fracción de 10 V)
	float process(float retorno, float retornoExp, bool hayRetornoExp) {
		// ---------- testigo de audio
		ph += inc; if (ph >= 1.f) ph -= 1.f;
		const float a = 2.f * PI_F * ph;
		const float c = cosf(a), s = sinf(a);
		const float salida = nivel * s;
		llegaAudio = fmaxf(fabsf(retorno), llegaAudio * (1.f - 2.f * dt));
		llegaExp = fmaxf(fabsf(retornoExp), llegaExp * (1.f - 2.f * dt));
		const float x = nivel > 1e-4f ? retorno / nivel : 0.f;
		I1 += aLp * (x * c - I1); I2 += aLp * (I1 - I2);
		Q1 += aLp * (x * s - Q1); Q2 += aLp * (Q1 - Q2);
		const float e = fabsf(x - k2c * x1 + x2);
		x2 = x1; x1 = x;
		const float umbral = fmaxf(0.006f + 0.25f * (1.f - sensibilidad) * (1.f - sensibilidad), 10.f * piso);
		if (refrClic > 0) refrClic--;
		if (enganchado && !enCorte && e > umbral * ampNom) {
			if (refrClic == 0) registrar(EV_CLIC, 0.f);
			refrClic = (int)(0.005f * sr);
		} else piso += 0.0002f * (e / fmaxf(ampNom, 0.05f) - piso);

		// ---------- testigo de expansión
		expActivo = hayRetornoExp;
		procesarExp(retornoExp);

		// ---------- prueba combinada
		if (prueba >= 0) {
			fg += VELOCIDADES[prueba % NVEL] * dt; if (fg >= 1.f) fg -= 1.f;
			tFase += dt;
			if (fase == 0 && tFase >= descanso) { fase = 1; tFase = 0.f; fg = 0.f; }
			else if (fase == 1 && tFase >= duracion) {
				res[prueba].hecha = (enganchado || expEnganchado) ? 1 : 2;   // 2: sin testigo, no vale
				prueba++; fase = 0; tFase = 0.f;
				if (prueba >= NPRUEBAS) { prueba = -1; terminada = true; }
			}
		}
		if (++div >= DIV) { div = 0; t += DIV * dt; control(DIV * dt); }
		return salida;
	}

	// ---------- hipótesis
	void evidencia(Evidencia& E) const {
		memset(&E, 0, sizeof(E));
		const float fa = (float)(total[EV_CORTE] + total[EV_CAIDA] + total[EV_SALTO] + total[EV_CLIC]);
		const float fe = (float)total[EV_EXP];
		const float ft = fa + fe;
		int conMotor = 0, sinCausa = 0, audio = 0, nf = 0;
		const int nr = (int)(nEventos < (uint32_t)NEV ? nEventos : NEV);
		for (int i = 0; i < nr; ++i) {
			const Evento& V = ev[i];
			if (V.tipo == EV_MOTOR) continue;
			nf++;
			if (V.motor > 0.85f) conMotor++;
			if (V.tipo != EV_EXP) {
				audio++;
				bool carga = false;
				for (int k = 0; k < NC; ++k) if (V.tasa[k] > 1.f) carga = true;
				if (V.motor < 0.7f && !carga && V.altas == 0) sinCausa++;
			}
		}
		E.fracMotor = nf > 0 ? (float)conMotor / nf : 0.f;
		E.fracSinCausa = audio > 0 ? (float)sinCausa / audio : 0.f;
		E.rrLsb = riesgo(1, X_LSB);
		E.rrDenso = riesgo(2, X_DENSO);
		E.rrMuchas = riesgo(2, X_MUCHAS);
		for (int k = 0; k < N_COND; ++k) { E.efecto[k] = efecto(k, false); E.efectoExp[k] = efecto(k, true); }
		const bool expBase = segCond[C_BASE] >= 10.f;

		// H1 MOTOR
		float s = nf > 0 ? 1.6f * (E.fracMotor - 0.25f) : 0.f;
		if (expBase && segCond[C_LASTRE] >= 10.f) s += 0.6f * lim1(E.efecto[C_LASTRE]);
		if (total[EV_MOTOR] > 0) s += 0.2f;
		E.puntaje[H_MOTOR] = s; E.datos[H_MOTOR] = nf + (int)total[EV_MOTOR];
		// H2 DATOS DEL ES-5
		s = 0.f;
		if (expActivo && (expEnganchado || fe > 0.f)) {
			s += 0.6f * lim1(log2f(E.rrLsb));
			if (expBase && segCond[C_ANCLA] >= 10.f) s += 0.6f * lim1(-E.efectoExp[C_ANCLA]);
			if (fe >= 3.f && fe > 2.f * fa) s += 0.3f;
			if (fe == 0.f && tCtx[X_TODO] > 60.f) s -= 0.6f;
		}
		E.puntaje[H_DATOS] = s; E.datos[H_DATOS] = (int)fe + (expEnganchado && tCtx[X_TODO] > 60.f ? 3 : 0);
		// H3 DENSIDAD
		s = 0.6f * lim1(log2f(E.rrDenso));
		if (expBase && segCond[C_LIMITE] >= 10.f) s += 0.6f * lim1(-E.efecto[C_LIMITE]);
		E.puntaje[H_DENSIDAD] = s; E.datos[H_DENSIDAD] = (int)ft;
		// H4 USB / HOST
		E.puntaje[H_USB] = audio > 0 ? 1.6f * (E.fracSinCausa - 0.25f) : 0.f; E.datos[H_USB] = audio;
		// H5 FUENTE: muchas compuertas altas, y el ancla no lo explica
		s = 0.6f * lim1(log2f(E.rrMuchas));
		if (expBase && segCond[C_ANCLA] >= 10.f && -E.efecto[C_ANCLA] > 0.5f) s -= 0.4f;
		E.puntaje[H_FUENTE] = s; E.datos[H_FUENTE] = (int)ft;
		// H6 RELOJ
		E.puntaje[H_RELOJ] = enganchado ? lim1((fabsf(derivaPpm) - 20.f) / 60.f) : 0.f;
		E.datos[H_RELOJ] = enganchado ? 3 : 0;
		for (int k = 0; k < N_HIP; ++k) E.puntaje[k] = lim1(E.puntaje[k]);
	}

 private:
	static const int DIV = 16;
	static const int NB = 16384;     // hasta ~340 ms de latencia a 48 kHz
	enum Ctx { X_TODO = 0, X_LSB, X_DENSO, X_MUCHAS, N_CTX };
	float sr = 48000.f, dt = 1.f / 48000.f, w = 0.f, k2c = 2.f, aLp = 0.03f, inc = 0.0625f;
	float ph = 0.f;
	float I1 = 0, I2 = 0, Q1 = 0, Q2 = 0, x1 = 0, x2 = 0, piso = 0.001f;
	float tLock = 0.f, thRef = 0.f, thPrev = 0.f, thAcc = 0.f, tDeriva = 0.f;
	bool enCorte = false, enCaida = false;
	float tCorte = 0.f, tCaida = 0.f, refrMotor = 0.f;
	int refrClic = 0, refrSalto = 0, div = 0, iCorte = -1, iCaida = -1;
	float fg = 0.f;
	bool est[NC][NCH] = {}, limSal[2][NCH] = {};
	int limEspera[2][NCH] = {};
	uint32_t cuenta[NC] = {}, mascara[NC] = {}, alto[NC] = {};
	float tTasa = 0.f, tHist = 0.f, histMin = 1.f;
	// contexto: segundos totales / dentro, y fallas [k: 0 audio · 1 exp · 2 todas][contexto][fuera, dentro]
	float tCtx[N_CTX] = {};
	float tCtxIn[N_CTX] = {};
	uint32_t nCtx[3][N_CTX][2] = {};
	// experimento
	int orden[N_COND] = {0, 1, 2, 3}, ordenIdx = 0;
	uint32_t semilla = 0x9e3779b9u;
	// testigo de expansión
	float expNivel = 0.f;
	int8_t expEnviado[NB] = {};      // escalón enviado (−4 … +4), 16 KB
	int8_t expPaso = 0;
	uint32_t n = 0;
	int pasoExp = 1920, pasoRapido = 1920, pasoLento = 16800, cuentaPaso = 0;
	int expLat[5] = {}, nLat = 0, esperaBorde = -1;
	float bordeViejo = 0.f, bordeNuevo = 0.f;
	double sx = 0, sy = 0, sxx = 0, sxy = 0;
	int nCal = 0;
	float expOffset = 0.f;
	int malas = 0, refrExp = 0, malasLargo = 0, iExp = -1;

	static float lim1(float x) { return x > 1.f ? 1.f : (x < -1.f ? -1.f : x); }
	static float envolver(float a) {
		while (a > PI_F) a -= 2.f * PI_F;
		while (a < -PI_F) a += 2.f * PI_F;
		return a;
	}
	static int bits(uint32_t m) { int k = 0; while (m) { k += m & 1u; m >>= 1; } return k; }
	uint32_t azar() { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return semilla; }
	void barajar() {
		for (int i = 0; i < N_COND; ++i) orden[i] = i;
		for (int i = N_COND - 1; i > 0; --i) { int j = (int)(azar() % (uint32_t)(i + 1)); int x = orden[i]; orden[i] = orden[j]; orden[j] = x; }
	}

	float riesgo(int k, int x) const {
		const float tin = tCtxIn[x], tout = tCtx[x] - tCtxIn[x];
		if (tin < 2.f || tout < 2.f) return 1.f;
		const float rin = (nCtx[k][x][1] + 0.5f) / tin, rout = (nCtx[k][x][0] + 0.5f) / tout;
		return rin / rout;
	}
	float efecto(int cnd, bool soloExp) const {
		const float sb = segCond[C_BASE], sc = segCond[cnd];
		if (sb < 1.f || sc < 1.f) return 0.f;
		const float fb = (float)(soloExp ? fallasExpCond[C_BASE] : fallasCond[C_BASE]);
		const float fc = (float)(soloExp ? fallasExpCond[cnd] : fallasCond[cnd]);
		return log2f(((fc + 0.5f) / sc) / ((fb + 0.5f) / sb));
	}

	void reiniciarExp() {
		expEnganchado = false; pasoExp = pasoLento; nLat = 0; esperaBorde = -1; nCal = 0; sx = sy = sxx = sxy = 0;
		malas = malasLargo = refrExp = 0; expError = 0.f; expGanancia = 1.f; expOffset = 0.f;
	}

	void procesarExp(float r) {
		// escalera de 9 niveles (−4 … +4 V), un paso cada 40 ms, siempre distinto del anterior
		pasoExp = expEnganchado ? pasoRapido : pasoLento;
		if (++cuentaPaso >= pasoExp) {
			cuentaPaso = 0;
			int8_t nuevo = expPaso;
			while (nuevo == expPaso) nuevo = (int8_t)((int)(azar() % 9u) - 4);
			bordeViejo = expNivel; expPaso = nuevo; expNivel = nuevo * 0.1f; bordeNuevo = expNivel;
			if (!expEnganchado && expActivo && nLat < 5) esperaBorde = 0;
		}
		expEnviado[n % NB] = expPaso;
		n++;
		if (!expActivo) { if (expEnganchado || nLat) reiniciarExp(); return; }

		if (!expEnganchado) {
			if (nLat < 5) {
				// latencia: cuánto tarda en cruzar el punto medio del último escalón
				if (esperaBorde >= 0) {
					esperaBorde++;
					const float mid = 0.5f * (bordeViejo + bordeNuevo);
					const bool cruzo = (bordeNuevo > bordeViejo) ? (r > mid) : (r < mid);
					if (cruzo) {
						expLat[nLat++] = esperaBorde; esperaBorde = -1;
						if (nLat == 5) {
							for (int i = 0; i < 5; ++i) for (int j = i + 1; j < 5; ++j) if (expLat[j] < expLat[i]) { int x = expLat[i]; expLat[i] = expLat[j]; expLat[j] = x; }
							expLatencia = expLat[2];
						}
					} else if (esperaBorde > pasoExp - 2) esperaBorde = -1;
				}
				return;
			}
			// calibración: ganancia y desvío entre lo enviado y lo que vuelve
			if (!cercaDeBorde()) {
				const float xv = expEnviado[(n - 1 - expLatencia) % NB] * 0.1f;
				sx += xv; sy += r; sxx += xv * xv; sxy += xv * r; nCal++;
			}
			if (nCal >= (int)(1.0f * sr)) {
				const double den = nCal * sxx - sx * sx;
				const double g = den > 1e-9 ? (nCal * sxy - sx * sy) / den : 0.0;
				const double o = (sy - g * sx) / nCal;
				if (g > 0.8 && g < 1.25) { expGanancia = (float)g; expOffset = (float)o; expEnganchado = true; }
				else reiniciarExp();
			}
			return;
		}
		if (refrExp > 0) refrExp--;
		if (cercaDeBorde()) { malas = 0; return; }
		const float esperado = expGanancia * (expEnviado[(n - 1 - expLatencia) % NB] * 0.1f) + expOffset;
		const float err = fabsf(r - esperado);
		expError += 0.001f * (err - expError);
		if (err > 0.02f) {                 // 0,2 V
			malas++; malasLargo++;
			if (malas == 24 && refrExp == 0) { iExp = registrar(EV_EXP, 0.f); refrExp = (int)(0.02f * sr); }
			if (iExp >= 0 && malas >= 24) ev[iExp].dur = malas * dt;
			if (malasLargo > (int)(2.f * sr)) reiniciarExp();     // se perdió el lazo
		} else { malas = 0; if (malasLargo > 0) malasLargo--; }
	}
	bool cercaDeBorde() const {
		// ±1,5 ms alrededor de un cambio de escalón, ya retrasado por la latencia
		const uint32_t m = (uint32_t)(0.0015f * sr);
		const uint32_t i0 = n - 1 - (uint32_t)expLatencia;
		const int8_t v = expEnviado[i0 % NB];
		if (expEnviado[(i0 - m) % NB] != v) return true;
		if ((uint32_t)expLatencia >= m && expEnviado[(i0 + m) % NB] != v) return true;
		return false;
	}

	int registrar(int tipo, float dur) {
		const int i = (int)(nEventos % NEV);
		Evento& E = ev[i];
		E.t = t; E.tipo = (uint8_t)tipo; E.dur = dur;
		E.prueba = (prueba >= 0 && fase == 1) ? (uint8_t)prueba : 255;
		E.cond = (uint8_t)(experimento ? cond : 255);
		E.nivel = amp; E.motor = motor; E.altas = (uint8_t)altas;
		E.lsbCero = lsbCero; E.gate8 = gate8;
		for (int c = 0; c < NC; ++c) E.tasa[c] = tasa[c];
		nEventos++;
		total[tipo]++;
		if (E.prueba != 255) { Resultado& R = res[E.prueba]; if (R.n[tipo] < 65535) R.n[tipo]++; }
		histMarca[histPos % NHIST] |= (uint8_t)(1 << tipo);
		if (tipo != EV_MOTOR) {
			const int k = tipo == EV_EXP ? 1 : 0;
			const bool dentro[N_CTX] = {true, lsbCero, denso(), altas >= 4};
			for (int x = 0; x < N_CTX; ++x) { nCtx[k][x][dentro[x]]++; nCtx[2][x][dentro[x]]++; }
			if (experimento) { fallasCond[cond]++; if (k == 1) fallasExpCond[cond]++; }
		}
		return i;
	}
	bool denso() const { return tasa[0] > 20.f || tasa[1] > 20.f; }

	void control(float h) {
		// ---- contexto de los carriles
		altas = bits(alto[0]) + bits(alto[1]);
		lsbCero = (alto[1] & 0xffu) == 0u;
		gate8 = (alto[0] & 0x80u) != 0u;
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
		if (enganchado || expEnganchado) {
			const bool dentro[N_CTX] = {true, lsbCero, denso(), altas >= 4};
			for (int x = 0; x < N_CTX; ++x) { tCtx[x] += h; if (dentro[x]) tCtxIn[x] += h; }
			if (experimento) segCond[cond] += h;
		}
		// ---- experimento
		if (experimento) {
			tBloque += h;
			if (tBloque >= bloque) {
				tBloque = 0.f;
				if (++ordenIdx >= N_COND) { ordenIdx = 0; ronda++; barajar(); }
				cond = orden[ordenIdx];
			}
		}
		// ---- motor
		if (refrMotor > 0.f) refrMotor -= h;
		if (motor > 0.95f && refrMotor <= 0.f) { registrar(EV_MOTOR, 0.f); refrMotor = 1.f; }

		// ---- testigo de audio
		const float amplitud = 2.f * sqrtf(I2 * I2 + Q2 * Q2);
		const float th = atan2f(Q2, I2);
		if (!enganchado) {
			amp = 0.f;
			if (amplitud > 0.3f) {
				tLock += h;
				if (tLock > 0.3f) { enganchado = true; ampNom = amplitud; thRef = thPrev = th; thAcc = 0.f; tDeriva = 0.f; refrSalto = 0; }
			} else tLock = 0.f;
		} else {
			amp = amplitud / ampNom;
			if (!enCorte && !enCaida && amp > 0.9f && amp < 1.1f) ampNom += 2e-5f * (amplitud - ampNom);
			if (amp < 0.3f) {
				if (!enCorte) { enCorte = true; tCorte = 0.f; iCorte = registrar(EV_CORTE, 0.f); }
				tCorte += h;
				if (iCorte >= 0) ev[iCorte].dur = tCorte;
				if (tCorte > 3.f) { enganchado = false; tLock = 0.f; enCorte = false; }
			} else if (amp > 0.5f && enCorte) enCorte = false;
			if (!enCorte && amp < 0.85f) {
				tCaida += h;
				if (tCaida > 0.1f && !enCaida) { enCaida = true; iCaida = registrar(EV_CAIDA, tCaida); }
				if (enCaida && iCaida >= 0) ev[iCaida].dur = tCaida;
			} else if (amp > 0.9f) { tCaida = 0.f; enCaida = false; }
			if (refrSalto > 0) refrSalto--;
			const float d = envolver(th - thRef);
			if (!enCorte && amp > 0.6f && fabsf(d) > 0.25f) {
				if (refrSalto == 0) registrar(EV_SALTO, 0.f);
				refrSalto = (int)(0.02f / h); thRef = th;
			} else thRef = envolver(thRef + 0.004f * d);
			thAcc += envolver(th - thPrev); thPrev = th; tDeriva += h;
			if (tDeriva >= 2.f) {
				const float ppm = -thAcc / tDeriva / (2.f * PI_F * F_TESTIGO) * 1e6f;
				derivaPpm += 0.5f * (ppm - derivaPpm); thAcc = 0.f; tDeriva = 0.f;
			}
		}
		if (prueba >= 0 && fase == 1 && enganchado) { Resultado& R = res[prueba]; if (amp < R.nivelMin) R.nivelMin = amp; }
		// ---- historia
		const float vis = enganchado ? amp : 0.f;
		if (vis < histMin) histMin = vis;
		tHist += h;
		if (tHist >= 0.05f) { histPos++; hist[histPos % NHIST] = histMin; histMarca[histPos % NHIST] = 0; histMin = 2.f; tHist = 0.f; }
	}
};

}  // namespace vigia
