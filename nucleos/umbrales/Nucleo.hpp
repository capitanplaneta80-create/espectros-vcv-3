// Nucleo.hpp — UMBRALES · el ES-9 y sus expansiones tocados como un instrumento.
// Núcleo compartido, sin dependencias de plataforma (nucleos/CONTRATO.md).
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// VIGÍA alternaba ancla, límite y lastre cada 20 s y la infraestructura empezó a sonar. UMBRALES
// vuelve deliberada esa intuición, con las reglas que dejó lo que VIGÍA midió:
//   · el límite real es el procesador → el sentido principal es la carga del motor; buffer 512;
//   · 64 pulsos por segundo por sección no rompen nada → DENSIDAD llega a 64 eventos/s;
//   · las compuertas simultáneas no importan → sin tope de compuertas;
//   · deriva de 0,0 ppm → el lazo de audio sirve de reloj de referencia y mide la latencia;
//   · la hipótesis de los datos del ES-5 sigue sin probar → ancla en el canal 8 del 8GT.
//
// Cuatro capas en cadena y un lazo que vuelve:
//   SENTIDOS    carga del motor, lazo de latencia, testigo de expansión y oído del RETORNO
//   DECISIÓN    mezcla los gestos de quien toca con las propuestas del organismo según AGENCIA
//   GENERADORES eventos por sección (≤ 64/s) y los gestos sostener, criba y fricción
//   MAPA        el perfil: qué alimenta cada salida, cuantización y rangos (Perfil.hpp)
//
// Unidades: voltajes en fracción de 10 V (como VIGÍA); alturas en octavas; tiempos en segundos.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "Perfil.hpp"

namespace umbrales {

static const int NRET = 16;                 // canales del RETORNO (canal n = entrada n del ES-9)
static const float DENSIDAD_MAX = 64.f;     // eventos/s por sección: lo que VIGÍA probó sin fallas
static const float CPU_CUIDADO = 0.60f, CPU_LIMITE = 0.85f, CPU_ERROR = 0.95f;
static const float BORDE_LIMITE = 0.4f, BORDE_ERROR = 0.7f;
static const int CANAL_ANCLA = 7;           // canal 8 del 8GT (igual que VIGÍA)
static const int CANAL_EXP = 7;             // canal 8 del 8CV: testigo de expansión → entrada 7
static const int CANAL_LAZO = 7;            // salida 8 del ES-9: lazo de audio → entrada 2
static const int RET_LAZO = 1, RET_EXP = 6; // entradas 2 y 7 del ES-9
static const int NREG = 32;

enum Gesto { G_ABIERTO = 0, G_SOSTENER, G_CRIBA, G_FRICCION, N_GESTOS };
enum Zona { Z_CUIDADO = 0, Z_LIMITE, Z_ERROR };
enum Regla { R_NINGUNA = 0, R_LLENAR, R_RESPONDER, R_IMITAR, R_CONTRASTAR, N_REGLAS };
enum TipoError { E_CORTE_SIM = 0, E_BITS_SIM, E_LAZO, E_MOTOR, E_TOPE, E_VIGIA, N_ERRORES };
enum Estado { S_SIN_SENAL = 0, S_BUSCANDO, S_ENGANCHADO, S_DESORDENADO };

// generador propio y reproducible (regla 6 del contrato)
struct Azar {
	uint32_t s = 0x9e3779b9u;
	inline uint32_t sig() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
	inline float uni() { return (sig() >> 8) * (1.0f / 16777216.0f); }
};

// lo que se mueve durante una pieza (perillas + CV, ya sumados por el adaptador)
struct Controles {
	float agencia = 0.f;     // 0 instrumento … 1 organismo
	float borde = 0.f;       // 0 cuidado … 1 error
	float mutacion = 0.2f;
	float densidad[NSEC] = {0.f, 0.f, 0.f, 0.f};       // eventos/s
	float intensidad[NSEC] = {0.5f, 0.5f, 0.5f, 0.5f}; // 0–1
	float velocidad[NSEC] = {0.5f, 0.5f, 0.5f, 0.5f};  // 0–1: 15–480 ppm o división del RELOJ
	int gesto[NSEC] = {0, 0, 0, 0};
};

struct Opciones {
	bool errorReal = false;     // activación explícita del error real
	bool acoplarVoces = true;   // cada compuerta trae una altura nueva a su voz y dispara su VCA
	bool ancla = true;
	bool testigo = true;
	bool piloto = true;
	float topeError = 3.f;      // segundos seguidos sobre el umbral antes de enfriar
};

// una muestra de entrada (fracción de 10 V)
struct Entradas {
	float carril[NSEC][NCH];
	int nCarril[NSEC];          // canales conectados en cada CARRIL
	float retorno[NRET];
	int nRetorno;               // 1 = mono; ≥ 2: canal n = entrada n del ES-9
	float reloj;
	bool hayReloj;
	float escena;
};

struct Salidas {
	float v[NSEC][NCH];
	float actividad;            // 0–1 (×10 V)
	float error;                // 0 / 1
};

struct Escenas {
	Controles slot[4];
	bool guardada[4] = {false, false, false, false};
	int actual = -1;
	bool enTransicion = false;
	float t = 0.f, duracion = 2.f;
	Controles desde, hacia;
	float sostenido[4] = {0, 0, 0, 0};
	bool guardo[4] = {false, false, false, false};
	float destello[4] = {0, 0, 0, 0};

	void guardar(int i, const Controles& c) { slot[i] = c; guardada[i] = true; actual = i; destello[i] = 0.6f; }
	void recuperar(int i, const Controles& c, float seg) {
		if (i < 0 || i > 3 || !guardada[i]) return;
		desde = c; hacia = slot[i]; duracion = seg; t = 0.f; enTransicion = true; actual = i;
	}
	void siguiente(const Controles& c, float seg) {
		for (int k = 1; k <= 4; ++k) { const int i = (actual + k + 4) % 4; if (guardada[i]) { recuperar(i, c, seg); return; } }
	}
	// botón: un clic recupera; sostener 0,8 s guarda
	void boton(int i, bool pulsado, float dt, const Controles& c, float seg) {
		if (pulsado) {
			sostenido[i] += dt;
			if (sostenido[i] >= 0.8f && !guardo[i]) { guardar(i, c); guardo[i] = true; }
		} else {
			if (sostenido[i] > 0.f && !guardo[i]) recuperar(i, c, seg);
			sostenido[i] = 0.f; guardo[i] = false;
		}
	}
	// avanza la transición y escribe en c (las perillas se mueven de verdad)
	bool paso(float dt, Controles& c) {
		if (!enTransicion) return false;
		t += dt;
		float u = duracion > 1e-3f ? t / duracion : 1.f;
		if (u > 1.f) u = 1.f;
		c.agencia = desde.agencia + (hacia.agencia - desde.agencia) * u;
		c.borde = desde.borde + (hacia.borde - desde.borde) * u;
		c.mutacion = desde.mutacion + (hacia.mutacion - desde.mutacion) * u;
		for (int s = 0; s < NSEC; ++s) {
			c.densidad[s] = desde.densidad[s] + (hacia.densidad[s] - desde.densidad[s]) * u;
			c.intensidad[s] = desde.intensidad[s] + (hacia.intensidad[s] - desde.intensidad[s]) * u;
			c.velocidad[s] = desde.velocidad[s] + (hacia.velocidad[s] - desde.velocidad[s]) * u;
			c.gesto[s] = u < 0.5f ? desde.gesto[s] : hacia.gesto[s];
		}
		if (u >= 1.f) enTransicion = false;
		return true;
	}
};

struct RegistroError { float t; uint8_t tipo; float carga; };

class Nucleo {
 public:
	// ---- parámetros (los escribe el adaptador)
	Controles ctl;
	Opciones opc;
	Escenas escenas;
	float carga = 0.f;           // carga del motor: máximo reciente (1 = el bloque completo), como VIGÍA
	float cargaMedia = 0.f;
	float nsPorIteracion = 1.f;  // costo medido del lastre
	float transicion = 2.f;      // segundos de paso entre escenas (la entrada ESCENA también lo usa)

	// ---- lectura para la interfaz
	float luz[NSEC][NCH] = {};
	float densEf[NSEC] = {}, intEf[NSEC] = {};
	int gestoEf[NSEC] = {};
	float agenciaEf = 0.f;
	float amplitud = 0.f, brillo = 0.f, ataques = 0.f;
	int regla = R_NINGUNA, protagonista = 0;
	float densOrg[NSEC] = {};
	int zona = Z_CUIDADO;
	float objetivo = 0.f, lastreFrac = 0.f, techo = 1.f;
	bool parcheSobreObjetivo = false;   // el parche ya pasa el objetivo de BORDE sin lastre
	uint32_t frenos = 0;                // veces que el freno de 95 % soltó el lastre
	int estadoLazo = S_SIN_SENAL, estadoTestigo = S_SIN_SENAL;
	float latenciaMs = 0.f, testigoR = 0.f;
	int testigoRetraso = 0;      // en escalones de 50 ms
	bool errorActivo = false;
	uint32_t nErrores = 0;
	RegistroError registro[NREG];
	double t = 0.0;              // segundos (acumulador a tasa de control)
	float relojHz = 0.f;

	void init(float sr_) {
		sr = sr_ > 1000.f ? sr_ : 48000.f; dt = 1.f / sr;
		cR1 = coef(0.001f); cR30 = coef(0.030f); cL300 = coef(0.300f); cA5 = coef(0.005f);
		cB200 = coef(0.200f); cLazo = coef(0.0002f);
		cLp = 1.f - expf(-2.f * 3.14159265f * 2000.f / sr);
		cPico = expf(-1.f / (5.f * sr));
		if (!perfilListo) { perfilMantis(perfil); perfilListo = true; }
		borrar();
	}

	void borrar() {
		memset(canal, 0, sizeof(canal)); memset(gen, 0, sizeof(gen)); memset(previa, 0, sizeof(previa));
		for (int s = 0; s < NSEC; ++s) gen[s].n = 1, gen[s].paso = -1;
		ahora = 0; t = 0.0; nErrores = 0; errorGate = 0; err.activo = false;
		envR = envL = envA = 0.f; refAmp = 0.02f; lp = envAg = envTo = 0.f; tasaAtq = 0.f; armado = true; refrAtq = 0;
		regla = R_NINGUNA; tFrase = 0.f; lastreFrac = 0.f; tSobre = enfriar = tLastre = 0.f;
		cargaPrev = 0.f; techo = 1.f; agenciaEf = 0.f; actAcc = 0.f;
		relojAlto = false; ultFlanco = -1; periodo = 0.f; flancos = 0; escAlta = false;
		pFase = 0.f; marca = -1; marcaResto = 0; envLz = pico = 0.f; enHueco = false; ultSenal = -10000000; nLat = 0;
		latencia = 0.f; estadoLazo = S_SIN_SENAL;
		tPaso = 0; nivelExp = 0; nT = 0; iT = 0; estadoTestigo = S_SIN_SENAL; testigoR = 0.f;
		cvTrama = 0; ctrl = 0;
		recalcular();
	}

	void ponerPerfil(const Perfil& p) { perfil = p; perfilListo = true; recalcular(); }
	const Perfil& perfilActual() const { return perfil; }
	void tomar(bool v) { tomado = v; }
	bool estaTomado() const { return tomado; }

	// VIGÍA pegado a la izquierda: sus fallas cuentan como errores reales
	void vecinoVigia(uint32_t eventosVigia) {
		if (vigiaVisto && eventosVigia > eventosPrev) registrar(E_VIGIA);
		eventosPrev = eventosVigia; vigiaVisto = true;
	}
	void sinVecino() { vigiaVisto = false; }

	// iteraciones de lastre que el adaptador quema en esta muestra
	int lastre() const { return lastreIter; }

	// ---------------------------------------------------------------- una muestra
	void process(const Entradas& in, Salidas& out) {
		reloj(in);
		const bool e = escAlta ? in.escena > 0.01f : in.escena >= 0.1f;
		if (e && !escAlta) escenas.siguiente(ctl, transicion);
		escAlta = e;

		oir(in);
		if (--ctrl <= 0) { ctrl = DIV; control(in); }
		for (int s = 0; s < NSEC; ++s) generador(s);

		for (int s = 0; s < NSEC; ++s) {
			const bool congelada = gestoEf[s] == G_SOSTENER;
			for (int c = 0; c < NCH; ++c) {
				const Ranura& r = perfil.r[s][c];
				Canal& k = canal[s][c];
				const bool hay = in.nCarril[s] > c;
				const float carril = hay ? in.carril[s][c] : 0.f;
				float v;
				if (congelada) v = previa[s][c];
				else switch (r.tipo) {
					case T_COMPUERTA: {
						const float g = (k.resto > 0 && k.hueco <= 0) ? perfil.alto : 0.f;
						v = (g > 0.f && g > carril) ? g : carril;   // la compuerta propia se suma; si no hay, pasa el carril
					} break;
					case T_ALTURA: {
						if (hay && k.semis == 0.f) { v = carril; break; }      // sin gesto propio, el carril pasa intacto
						const float lo = r.vMin * 10.f, hi = r.vMax * 10.f;   // octavas
						const float base = hay ? carril * 10.f : 0.5f * (lo + hi);
						const float x = base + k.semis / 12.f;
						if (x != k.qEntrada) {   // cuantizar solo cuando cambia algo
							float o = cuantizar(x);
							while (o > hi + 1e-4f) o -= 1.f;
							while (o < lo - 1e-4f) o += 1.f;
							k.qEntrada = x; k.qSalida = o * 0.1f;
						}
						v = k.qSalida;
					} break;
					case T_TIMBRE: {
						k.v += (k.obj - k.v) * k.coef;
						// con carril: se le suma el desvío propio sin recortarlo; sin carril: dentro del rango del perfil
						v = hay ? carril + (k.v - 0.5f * (r.vMin + r.vMax)) : acotar(k.v, r.vMin, r.vMax);
					} break;
					case T_VCA: {
						float x;
						if (vcaAcoplado(r)) { k.env -= k.env * k.envCoef; x = r.vMin + k.env * (r.vMax - r.vMin); }
						else { k.v += (k.obj - k.v) * k.coef; x = k.v; }
						v = hay ? carril + (x - r.vMin) : x;
					} break;
					default: v = carril; break;
				}
				out.v[s][c] = v;
				if (k.resto > 0) { if (k.hueco > 0) k.hueco--; else k.resto--; }
			}
		}

		reservados(in, out);
		errorSimulado(out);
		lazo(in);

		out.actividad = acotar(actAcc / 0.5f / 128.f, 0.f, 1.f);   // 128 eventos/s = 10 V
		if (errorGate > 0) errorGate--;
		errorActivo = errorGate > 0 || err.activo;
		out.error = errorActivo ? 1.f : 0.f;
		memcpy(previa, out.v, sizeof(previa));
		ahora++;
	}

	static void quemar(int n) {
		volatile float sumidero = 0.f;
		float x = 1.0001f;
		for (int i = 0; i < n; ++i) x = x * 1.0000001f + 1e-7f;
		sumidero = x;
		(void)sumidero;
	}

 private:
	static const int DIV = 32;   // muestras por tick de control
	struct Canal {
		float v, obj, coef, semis, env, envCoef, destello, qEntrada, qSalida;
		int32_t resto, hueco;
	};
	struct Gen {
		float fase, acc;
		int n, paso;
		int32_t refr;
		uint32_t rr, criba;
		int64_t cola[16];
		int nCola;
	};
	struct ErrorSim {
		bool activo; uint8_t tipo; int32_t resto, offset; int cvCanal; float cvValor; uint8_t es5, gt;
	};

	float sr = 48000.f, dt = 1.f / 48000.f;
	float cR1 = 0, cR30 = 0, cL300 = 0, cA5 = 0, cB200 = 0, cLazo = 0, cLp = 0, cPico = 0;
	int64_t ahora = 0;
	int ctrl = 0;
	Azar az;
	Perfil perfil;
	bool perfilListo = false;
	int8_t cand[NSEC][NCH] = {};
	int nCand[NSEC] = {};
	bool vozConCompuerta[NVOCES] = {};
	Canal canal[NSEC][NCH];
	Gen gen[NSEC];
	float previa[NSEC][NCH];
	float pulsoHz[NSEC] = {};
	float densU[NSEC] = {}, intOrg[NSEC] = {};
	int gestoOrg[NSEC] = {};
	float mut = 0.f;
	bool tomado = false;
	// reloj y escena
	bool relojAlto = false, escAlta = false;
	int64_t ultFlanco = -1;
	float periodo = 0.f;
	uint32_t flancos = 0;
	// oído
	float envR = 0, envL = 0, envA = 0, refAmp = 0.02f, lp = 0, envAg = 0, envTo = 0, tasaAtq = 0;
	int32_t refrAtq = 0;
	bool armado = true, ataque = false;
	// organismo
	float tFrase = 0.f, factor[NSEC] = {1, 1, 1, 1};
	// borde
	float cargaPrev = 0.f, tSobre = 0.f, enfriar = 0.f, tLastre = 0.f, actAcc = 0.f;
	int lastreIter = 0;
	int32_t errorGate = 0;
	ErrorSim err = ErrorSim();
	int cvTrama = 0;
	// lazo de audio
	float pFase = 0.f, envLz = 0.f, pico = 0.f, latencia = 0.f, latCand[3] = {};
	int64_t marca = -1, inicioHueco = 0, ultSenal = -10000000;
	int32_t marcaResto = 0;
	bool enHueco = false;
	int nLat = 0;
	// testigo de expansión: escalera de 9 niveles (−4 … +4 V) como la de VIGÍA, 50 ms por escalón
	int32_t tPaso = 0;
	int nivelExp = 0;
	int8_t tEnv[32] = {};
	float tRecA[32] = {}, tRecB[32] = {};
	int nT = 0, iT = 0;
	// vecindad con VIGÍA
	bool vigiaVisto = false;
	uint32_t eventosPrev = 0;

	static float acotar(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
	float coef(float seg) const { return seg <= 0.f ? 1.f : 1.f - expf(-1.f / (seg * sr)); }
	bool vcaAcoplado(const Ranura& r) const { return r.voz >= 0 && vozConCompuerta[(int)r.voz] && opc.acoplarVoces; }

	void recalcular() {
		memset(vozConCompuerta, 0, sizeof(vozConCompuerta));
		for (int s = 0; s < NSEC; ++s) for (int c = 0; c < NCH; ++c) {
			const Ranura& r = perfil.r[s][c];
			if (r.tipo == T_COMPUERTA && r.voz >= 0) vozConCompuerta[(int)r.voz] = true;
		}
		for (int s = 0; s < NSEC; ++s) {
			nCand[s] = 0;
			for (int c = 0; c < NCH; ++c) {
				const Ranura& r = perfil.r[s][c];
				bool vale = r.tipo == T_ALTURA || r.tipo == T_COMPUERTA || r.tipo == T_TIMBRE || r.tipo == T_VCA;
				if (r.tipo == T_VCA && vcaAcoplado(r)) vale = false;   // lo mueve la envolvente de su voz
				if (vale) cand[s][nCand[s]++] = (int8_t)c;
				Canal& k = canal[s][c];
				k.v = k.obj = r.tipo == T_TIMBRE ? 0.5f * (r.vMin + r.vMax) : (r.tipo == T_VCA ? r.vMin : 0.f);
				k.semis = 0.f; k.coef = 1.f; k.qEntrada = 1e9f;
			}
		}
	}

	void registrar(int tipo) {
		RegistroError& r = registro[nErrores % NREG];
		r.t = (float)t; r.tipo = (uint8_t)tipo; r.carga = carga;
		nErrores++;
		const int32_t pulso = (int32_t)(0.010f * sr);
		if (errorGate < pulso) errorGate = pulso;
	}

	// nota de la escala más cercana (en octavas)
	float cuantizar(float o) const {
		if (perfil.escala == 0xFFF) return floorf(o * 12.f + 0.5f) / 12.f;
		const float semi = o * 12.f;
		const int centro = (int)floorf(semi + 0.5f);
		int mejor = centro;
		float dist = 1e9f;
		for (int d = -6; d <= 6; ++d) {
			const int nota = centro + d;
			const int pc = ((nota - perfil.raiz) % 12 + 12) % 12;
			if (!(perfil.escala & (1u << pc))) continue;
			const float dd = fabsf(nota - semi);
			if (dd < dist) { dist = dd; mejor = nota; }
		}
		return mejor / 12.f;
	}

	// ---------------------------------------------------------------- RELOJ común
	void reloj(const Entradas& in) {
		if (!in.hayReloj) { periodo = 0.f; ultFlanco = -1; return; }
		const bool alto = relojAlto ? in.reloj > 0.01f : in.reloj >= 0.1f;
		if (alto && !relojAlto) {
			if (ultFlanco >= 0) {
				const float p = (float)(ahora - ultFlanco);
				if (p > sr * 0.005f && p < sr * 8.f) periodo = periodo > 0.f ? 0.5f * (periodo + p) : p;
			}
			ultFlanco = ahora; flancos++;
			static const int DIVS[9] = {8, 4, 3, 2, 1, 1, 1, 1, 1};
			for (int s = 0; s < NSEC; ++s) {
				const int d = DIVS[indiceVel(ctl.velocidad[s])];
				if (d == 1 || flancos % d == 0) { gen[s].fase = 0.f; gen[s].paso = -1; nuevoPulso(s); }
			}
		}
		relojAlto = alto;
	}
	static int indiceVel(float v) { return (int)floorf(acotar(v, 0.f, 1.f) * 8.f + 0.5f); }

	// ---------------------------------------------------------------- SENTIDOS: el oído
	void oir(const Entradas& in) {
		float m = 0.f;
		int n = 0;
		for (int i = 0; i < in.nRetorno && i < NRET; ++i) {
			if (in.nRetorno >= 2 && i == RET_LAZO && opc.piloto) continue;   // los lazos no son música
			if (in.nRetorno >= 7 && i == RET_EXP && opc.testigo) continue;
			m += in.retorno[i]; n++;
		}
		if (n > 1) m /= sqrtf((float)n);
		const float a = fabsf(m);
		envR += (a - envR) * (a > envR ? cR1 : cR30);
		envL += (a - envL) * cL300;
		envA += (a - envA) * (a > envA ? cA5 : cL300);
		lp += (m - lp) * cLp;
		const float agudo = fabsf(m - lp);
		envAg += (agudo - envAg) * cB200;
		envTo += (a - envTo) * cB200;
		if (refrAtq > 0) refrAtq--;
		const float piso = 0.02f * refAmp + 0.001f;
		if (!armado && envR < envL * 1.2f + piso) armado = true;     // histéresis: un ataque por golpe
		if (armado && refrAtq <= 0 && envR > envL * 1.6f + piso) {
			armado = false; ataque = true; tasaAtq += 1.f; refrAtq = (int32_t)(0.06f * sr);
		}
	}

	// ---------------------------------------------------------------- DECISIÓN (tasa de control)
	void control(const Entradas& in) {
		const float h = DIV * dt;
		t += h;
		mut = acotar(ctl.mutacion, 0.f, 1.f);
		refAmp = fmaxf(envA, refAmp * expf(-h / 10.f));
		if (refAmp < 0.02f) refAmp = 0.02f;
		tasaAtq *= expf(-h / 2.f);
		amplitud = acotar(envA / refAmp, 0.f, 1.f);
		brillo = envTo > 1e-5f ? acotar(envAg / envTo * 1.5f, 0.f, 1.f) : 0.f;
		ataques = tasaAtq / 2.f;

		const float objA = tomado ? 0.f : acotar(ctl.agencia, 0.f, 1.f);   // TOMAR / SOLTAR
		agenciaEf += (objA - agenciaEf) * (1.f - expf(-h / 0.3f));

		organismo(h);
		borde(h);

		const float a = agenciaEf;
		for (int s = 0; s < NSEC; ++s) {
			float d = acotar(ctl.densidad[s], 0.f, DENSIDAD_MAX);
			d += (densOrg[s] - d) * a;
			if (zona == Z_CUIDADO) d *= techo;
			densEf[s] = acotar(d, 0.f, DENSIDAD_MAX);
			intEf[s] = acotar(ctl.intensidad[s] + (intOrg[s] - ctl.intensidad[s]) * a, 0.f, 1.f);
			const int gu = ctl.gesto[s];
			gestoEf[s] = a > 0.66f ? gestoOrg[s] : ((a > 0.33f && gu == G_ABIERTO) ? gestoOrg[s] : gu);
			if (in.hayReloj && periodo > 0.f) {
				static const float MULT[9] = {1.f / 8, 1.f / 4, 1.f / 3, 1.f / 2, 1.f, 2.f, 3.f, 4.f, 8.f};
				pulsoHz[s] = sr / periodo * MULT[indiceVel(ctl.velocidad[s])];
			} else pulsoHz[s] = 0.25f * powf(32.f, acotar(ctl.velocidad[s], 0.f, 1.f));
		}
		relojHz = periodo > 0.f ? sr / periodo : 0.f;

		actAcc *= expf(-h / 0.5f);
		const float caida = expf(-h / 0.08f);
		for (int s = 0; s < NSEC; ++s) for (int c = 0; c < NCH; ++c) {
			Canal& k = canal[s][c];
			const Ranura& r = perfil.r[s][c];
			k.destello *= caida;
			const float o = previa[s][c];
			float nivel;
			if (r.tipo == T_COMPUERTA || r.tipo == T_RESERVADO) nivel = fabsf(o) > 0.1f ? 1.f : 0.f;
			else {
				const float rango = fmaxf(fabsf(r.vMin), fabsf(r.vMax));
				nivel = rango > 0.f ? 0.6f * acotar(fabsf(o) / rango, 0.f, 1.f) : 0.f;
			}
			luz[s][c] = fmaxf(nivel, k.destello);
		}
		for (int i = 0; i < 4; ++i) escenas.destello[i] = fmaxf(0.f, escenas.destello[i] - h);
	}

	// el organismo: reglas de nicho, como en CORO
	void organismo(float h) {
		tFrase -= h;
		if (tFrase <= 0.f || regla == R_NINGUNA) {
			float w[N_REGLAS] = {0.f, 2.f * (1.f - amplitud) * (1.f - amplitud), acotar(ataques / 3.f, 0.f, 1.f),
			                     acotar(ataques / 4.f, 0.f, 1.f) * amplitud + 0.2f, brillo * amplitud};
			float total = 0.f;
			for (int i = 1; i < N_REGLAS; ++i) { w[i] += 0.3f * mut; total += w[i]; }
			float x = az.uni() * total;
			regla = R_LLENAR;
			for (int i = 1; i < N_REGLAS; ++i) { if (x < w[i]) { regla = i; break; } x -= w[i]; }
			protagonista = (int)(az.sig() % NSEC);
			for (int s = 0; s < NSEC; ++s) factor[s] = 0.5f + az.uni();
			tFrase = (8.f + (2.f - 8.f) * mut) * (0.75f + 0.5f * az.uni());
		}
		for (int s = 0; s < NSEC; ++s) {
			float obj;
			gestoOrg[s] = G_ABIERTO;
			switch (regla) {
				case R_LLENAR: obj = 4.f + 20.f * (1.f - amplitud); intOrg[s] = 0.4f + 0.4f * (1.f - amplitud); break;
				case R_RESPONDER: obj = 1.f; intOrg[s] = 0.3f + 0.6f * amplitud; break;
				case R_IMITAR: obj = ataques; intOrg[s] = s == CV ? brillo : amplitud; break;
				case R_CONTRASTAR:
					obj = fmaxf(0.5f, 12.f - 3.f * ataques); intOrg[s] = 1.f - amplitud;
					if (s == protagonista) gestoOrg[s] = brillo > 0.5f ? G_SOSTENER : G_FRICCION;
					break;
				default: obj = 0.f; intOrg[s] = 0.5f;
			}
			obj = acotar(obj * factor[s], 0.f, DENSIDAD_MAX);
			densOrg[s] += (obj - densOrg[s]) * (1.f - expf(-h / 0.5f));
		}
		// responder a los ataques: ráfagas cortas en la sección protagonista
		if (ataque) {
			ataque = false;
			if (regla == R_RESPONDER && az.uni() < agenciaEf) {
				const int cuantos = 1 + (int)(az.uni() * 3.f * (0.5f + mut));
				int64_t tt = ahora + (int64_t)((0.08f + 0.32f * az.uni()) * sr);
				for (int i = 0; i < cuantos; ++i) { encolar(protagonista, tt); tt += (int64_t)((0.06f + 0.09f * az.uni()) * sr); }
			}
		}
	}

	// BORDE: cuidado, al límite y error (simulado o real)
	void borde(float h) {
		const float b = acotar(ctl.borde, 0.f, 1.f);
		zona = b < BORDE_LIMITE ? Z_CUIDADO : (b < BORDE_ERROR ? Z_LIMITE : Z_ERROR);

		// cuidado: bajar la actividad propia cuando la CPU pasa de 60 %
		float techoObj = 1.f;
		if (zona == Z_CUIDADO && carga > CPU_CUIDADO) techoObj = acotar(1.f - (carga - CPU_CUIDADO) / 0.25f, 0.15f, 1.f);
		techo += (techoObj - techo) * (1.f - expf(-h / 0.5f));

		float obj = 0.f;
		if (zona == Z_LIMITE) obj = CPU_CUIDADO + (CPU_LIMITE - CPU_CUIDADO) * (b - BORDE_LIMITE) / (BORDE_ERROR - BORDE_LIMITE);
		else if (zona == Z_ERROR) obj = opc.errorReal ? CPU_LIMITE + (1.10f - CPU_LIMITE) * (b - BORDE_ERROR) / (1.f - BORDE_ERROR) : CPU_LIMITE;
		// tope de tiempo del error real: tras N s sobre el umbral, 2 s de enfriamiento
		if (enfriar > 0.f) { enfriar -= h; if (obj > 0.8f) obj = 0.8f; }
		else if (obj > CPU_ERROR) {
			tSobre += h;
			if (tSobre > opc.topeError) { tSobre = 0.f; enfriar = 2.f; registrar(E_TOPE); }
		} else tSobre = 0.f;
		objetivo = obj;

		// freno: sin el error real armado, el lastre nunca deja la CPU sobre 95 %. Si pasa (por el lastre o
		// porque el parche mismo sube), el lastre se suelta de inmediato y espera 2 s antes de volver.
		if (!opc.errorReal && carga > CPU_ERROR) {
			if (lastreFrac > 0.f) frenos++;
			lastreFrac = 0.f;
			if (enfriar < 2.f) enfriar = 2.f;
		}
		// controlador integral, lento: el medidor de Rack mira uno o dos segundos hacia atrás, así que
		// subir rápido lo pasaría de largo. Sube como máximo 10 % de la CPU por segundo y baja más rápido.
		tLastre += h;
		if (obj <= 0.f || (enfriar > 0.f && !opc.errorReal)) lastreFrac = 0.f;   // al volver la perilla, el sistema se recupera solo
		else if (tLastre >= 0.05f) {
			tLastre = 0.f;
			const float e = obj - carga;
			if (e < -0.03f) lastreFrac *= 0.8f;
			else lastreFrac += e > 0.f ? fminf(0.005f, 0.02f * e) : 0.02f * e;
			lastreFrac = acotar(lastreFrac, 0.f, 1.2f);
		}
		parcheSobreObjetivo = obj > 0.f && lastreFrac <= 0.001f && carga > obj;   // el parche solo ya llega
		lastreIter = (int)(lastreFrac * (1e9f / sr) / nsPorIteracion);

		// error real visto por el motor (VIGÍA registra MOTOR por encima de 95 %)
		if (carga > CPU_ERROR && cargaPrev <= CPU_ERROR) registrar(E_MOTOR);
		cargaPrev = carga;

		// error simulado: más frecuente cuanto más se gira BORDE dentro de la zona de error
		if (zona == Z_ERROR && !err.activo) {
			const float u = (b - BORDE_ERROR) / (1.f - BORDE_ERROR);
			if (az.uni() < (0.2f + 1.8f * u) * h) {
				err.activo = true;
				if (az.uni() < 0.5f) { err.tipo = E_CORTE_SIM; err.resto = (int32_t)(0.010f * sr); }
				else {
					err.tipo = E_BITS_SIM;
					err.resto = (int32_t)(0.010f * (1.f + 3.f * mut) * sr);
					err.offset = -1 - (az.uni() < mut ? (int32_t)(az.uni() * 3.f) : 0);
				}
				err.cvCanal = (int)(az.sig() % 7u);
				err.cvValor = err.tipo == E_CORTE_SIM ? az.uni() : -1.f;
				err.es5 = (uint8_t)az.sig(); err.gt = (uint8_t)az.sig();
				registrar(err.tipo);
			}
		}
	}

	// ---------------------------------------------------------------- GENERADORES
	static int potencia2(int k) { int n = 1; while (n < k && n < 256) n <<= 1; return n; }
	void nuevoPulso(int s) {
		const float hz = pulsoHz[s] > 1e-3f ? pulsoHz[s] : 1.f;
		gen[s].n = potencia2((int)ceilf(densEf[s] / hz));
	}

	void generador(int s) {
		Gen& g = gen[s];
		if (g.refr > 0) g.refr--;
		for (int i = 0; i < g.nCola;) {   // eventos retrasados: fricción y respuestas del organismo
			if (g.cola[i] <= ahora) { if (gestoEf[s] != G_SOSTENER) emitir(s); g.cola[i] = g.cola[--g.nCola]; }
			else i++;
		}
		if (gestoEf[s] == G_SOSTENER || pulsoHz[s] <= 0.f) return;
		g.fase += pulsoHz[s] * dt;
		if (g.fase >= 1.f) { g.fase -= floorf(g.fase); nuevoPulso(s); g.paso = -1; }
		const float k = densEf[s] / pulsoHz[s];
		if (k > g.n && g.n < 256) { g.n = potencia2((int)ceilf(k)); g.paso = (int)(g.fase * g.n); }   // la rejilla se afina sin esperar
		const int p = (int)(g.fase * g.n);
		if (p != g.paso) { g.paso = p; pasoSeccion(s); }
	}

	void pasoSeccion(int s) {
		Gen& g = gen[s];
		if (densEf[s] <= 1e-3f) return;
		const float razon = acotar(densEf[s] / (pulsoHz[s] * g.n), 0.f, 1.f);
		bool dispara;
		// MUTACIÓN: del ritmo euclidiano (Bresenham) al azar con la misma densidad
		if (az.uni() < mut * 0.7f) dispara = az.uni() < razon;
		else { g.acc += razon; dispara = g.acc >= 1.f; if (dispara) g.acc -= 1.f; }
		if (!dispara) return;
		if (gestoEf[s] == G_CRIBA) {
			// deja pasar 3 de cada 8, como la condición LÍMITE de VIGÍA dejaba pasar parte de los pulsos
			const uint32_t i = g.criba++;
			if (mut > 0.5f ? az.uni() < 0.375f : ((i * 3u) % 8u) < 3u) emitir(s);
		} else if (gestoEf[s] == G_FRICCION) {
			// retraso irregular de hasta medio paso, más con MUTACIÓN: el lastre hecho gesto
			const float pasoS = 1.f / (pulsoHz[s] * g.n);
			encolar(s, ahora + (int64_t)((az.uni() * 0.5f * pasoS * (0.5f + mut) + 0.004f) * sr));
		} else emitir(s);
	}

	void encolar(int s, int64_t tt) { Gen& g = gen[s]; if (g.nCola < 16) g.cola[g.nCola++] = tt; }

	void emitir(int s) {
		Gen& g = gen[s];
		if (g.refr > 0) return;                 // tope duro: 64 eventos por segundo por sección
		g.refr = (int32_t)(sr / DENSIDAD_MAX);
		evento(s);
		actAcc += 1.f;
	}

	void evento(int s) {
		if (nCand[s] == 0) return;
		Gen& g = gen[s];
		const int idx = az.uni() < 0.3f + 0.7f * mut ? (int)(az.sig() % (uint32_t)nCand[s]) : (int)(g.rr++ % (uint32_t)nCand[s]);
		const int c = cand[s][idx];
		const Ranura& r = perfil.r[s][c];
		Canal& k = canal[s][c];
		const float in = intEf[s];
		const float d = densEf[s] > 0.5f ? densEf[s] : 0.5f;
		k.destello = 1.f;
		switch (r.tipo) {
			case T_COMPUERTA: {
				const float largo = acotar(in * 0.9f / d, 0.002f, 2.f);   // INTENSIDAD = duración
				if (k.resto > 0) k.hueco = (int32_t)(0.001f * sr);       // redisparo: un flanco nuevo
				k.resto = (int32_t)(largo * sr);
				if (opc.acoplarVoces && r.voz >= 0)
					for (int s2 = 0; s2 < NSEC; ++s2) for (int c2 = 0; c2 < NCH; ++c2) {
						const Ranura& r2 = perfil.r[s2][c2];
						if (r2.voz != r.voz) continue;
						if (r2.tipo == T_ALTURA) nuevaAltura(s2, c2);
						if (r2.tipo == T_VCA) {
							Canal& k2 = canal[s2][c2];
							k2.env = 0.3f + 0.7f * intEf[s2];
							k2.envCoef = coef(fmaxf(0.02f, 2.f * largo));
							k2.destello = 1.f;
						}
					}
			} break;
			case T_ALTURA: nuevaAltura(s, c); break;
			case T_TIMBRE:
				k.obj = 0.5f * (r.vMin + r.vMax) + (az.uni() - 0.5f) * (r.vMax - r.vMin) * in;
				k.coef = coef(0.5f / d);
				break;
			case T_VCA:
				k.obj = r.vMin + az.uni() * (r.vMax - r.vMin) * in;
				k.coef = coef(0.3f / d);
				break;
			default: break;
		}
	}

	void nuevaAltura(int s, int c) {
		const Ranura& r = perfil.r[s][c];
		Canal& k = canal[s][c];
		const float span = fmaxf(1.f, intEf[s] * (r.vMax - r.vMin) * 10.f * 12.f * 0.5f);   // semitonos
		if (az.uni() < 0.1f + 0.6f * mut) k.semis = (az.uni() * 2.f - 1.f) * span;
		else {
			k.semis += (float)(1 + (int)(az.uni() * 3.f)) * (az.uni() < 0.5f ? -1.5f : 1.5f);
			if (k.semis > span) k.semis = 2.f * span - k.semis;
			if (k.semis < -span) k.semis = -2.f * span - k.semis;
		}
		k.destello = 1.f;
	}

	// ---------------------------------------------------------------- canales reservados
	void reservados(const Entradas& in, Salidas& out) {
		// ancla: canal 8 del 8GT siempre alto, como la condición ANCLA de VIGÍA
		if (opc.ancla && perfil.r[GT][CANAL_ANCLA].tipo == T_RESERVADO) out.v[GT][CANAL_ANCLA] = 1.f;
		// testigo de expansión: escalera de 9 niveles, siempre distinta del escalón anterior
		if (opc.testigo && perfil.r[CV][CANAL_EXP].tipo == T_RESERVADO) {
			if (--tPaso <= 0) {
				tPaso = (int32_t)(0.05f * sr);
				int nuevo = nivelExp;
				while (nuevo == nivelExp) nuevo = (int)(az.sig() % 9u) - 4;
				nivelExp = nuevo;
				tEnv[iT] = (int8_t)nivelExp;
			}
			out.v[CV][CANAL_EXP] = nivelExp * 0.1f;
		}
		// piloto del lazo: cuadrada de 750 Hz a 2 V, con una marca de silencio de 2 ms cada segundo
		if (opc.piloto && perfil.r[DC][CANAL_LAZO].tipo == T_RESERVADO) {
			pFase += 750.f * dt; if (pFase >= 1.f) pFase -= 1.f;
			if (ahora % (int64_t)sr == 0) { marca = ahora; marcaResto = (int32_t)(0.002f * sr); }
			float v = pFase < 0.5f ? 0.2f : -0.2f;
			if (marcaResto > 0) { marcaResto--; v = 0.f; }
			out.v[DC][CANAL_LAZO] = v;
		}
		(void)in;
	}

	// ---------------------------------------------------------------- error simulado
	// Los canales reservados no se tocan, para que los testigos sigan midiendo durante el error.
	void errorSimulado(Salidas& out) {
		if (!err.activo) return;
		const float A = perfil.alto;
		if (err.tipo == E_CORTE_SIM) {
			// un bloque de 10 ms perdido: el audio calla y los datos del ES-5 se desordenan a la vez
			if (err.resto % 64 == 0) { err.es5 = (uint8_t)az.sig(); err.gt = (uint8_t)az.sig(); }
			for (int c = 0; c < NCH; ++c) {
				if (!reservado(DC, c)) out.v[DC][c] = 0.f;
				if (!reservado(ES5, c)) out.v[ES5][c] = (err.es5 >> c) & 1 ? A : 0.f;
				if (!reservado(GT, c)) out.v[GT][c] = (err.gt >> c) & 1 ? A : 0.f;
			}
		} else {
			// Palabra de 24 bits del codificador: ES-5 arriba, GT2 (8CV) en medio, GT3 (8GT) abajo.
			uint32_t es5 = 0, gt = 0;
			for (int c = 0; c < NCH; ++c) {
				if (out.v[ES5][c] > 0.1f) es5 |= 1u << c;
				if (out.v[GT][c] > 0.1f) gt |= 1u << c;
			}
			// byte medio: aproximación del flujo del ESX-8CV (3 bits de canal y 5 de dato)
			const int ct = cvTrama; cvTrama = (cvTrama + 1) & 7;
			const Ranura& rc = perfil.r[CV][ct];
			const float rango = rc.vMax - rc.vMin;
			const uint32_t dato = rango > 0.f ? (uint32_t)acotar((out.v[CV][ct] - rc.vMin) / rango * 31.f, 0.f, 31.f) : 0u;
			const uint32_t medio = ((uint32_t)ct << 5) | dato;
			const uint32_t palabra = (es5 << 16) | (medio << 8) | gt;
			const uint32_t errada = (palabra + (uint32_t)err.offset) & 0xFFFFFFu;
			const uint32_t gt2 = errada & 0xFF, medio2 = (errada >> 8) & 0xFF, es52 = (errada >> 16) & 0xFF;
			for (int c = 0; c < NCH; ++c) {
				if (!reservado(GT, c)) out.v[GT][c] = (gt2 >> c) & 1 ? A : 0.f;
				if (!reservado(ES5, c)) out.v[ES5][c] = (es52 >> c) & 1 ? A : 0.f;
			}
			if (medio2 != medio && !reservado(CV, (int)(medio2 >> 5))) {
				err.cvCanal = (int)(medio2 >> 5);   // el dato decodificado cae en el canal decodificado: el 8CV salta
				err.cvValor = (medio2 & 31) / 31.f;
			}
		}
		if (err.cvValor >= 0.f && !reservado(CV, err.cvCanal)) {
			const Ranura& r = perfil.r[CV][err.cvCanal];
			out.v[CV][err.cvCanal] = r.vMin + (r.vMax - r.vMin) * err.cvValor;
		}
		if (--err.resto <= 0) err.activo = false;
	}
	bool reservado(int s, int c) const { return perfil.r[s][c].tipo == T_RESERVADO; }

	// ---------------------------------------------------------------- SENTIDOS: lazo y testigo
	void lazo(const Entradas& in) {
		if (opc.piloto && in.nRetorno > RET_LAZO) {
			const float x = fabsf(in.retorno[RET_LAZO]);
			envLz += (x - envLz) * cLazo;
			pico = fmaxf(envLz, pico * cPico);   // umbrales relativos: no dependen de la ganancia
			if (pico > 0.02f && envLz > 0.6f * pico) ultSenal = ahora;
			if (ahora - ultSenal > (int64_t)(1.2f * sr)) { estadoLazo = S_SIN_SENAL; nLat = 0; enHueco = false; }
			else {
				if (estadoLazo == S_SIN_SENAL) estadoLazo = S_BUSCANDO;
				const bool hueco = envLz < 0.25f * pico;
				if (hueco && !enHueco) { enHueco = true; inicioHueco = ahora; }
				if (!hueco && enHueco) {
					enHueco = false;
					const float largo = (float)(ahora - inicioHueco) * dt;
					const float lat = marca >= 0 ? (float)(inicioHueco - marca) : -1.f;
					if (largo > 0.005f) { if (estadoLazo == S_ENGANCHADO) registrar(E_LAZO); }   // un bloque perdido de verdad
					else if (lat >= 0.f && lat < 0.25f * sr) {
						if (estadoLazo == S_ENGANCHADO) {
							if (fabsf(lat - latencia) < 0.003f * sr) latencia += 0.2f * (lat - latencia);
							else registrar(E_LAZO);                                                 // hueco fuera de lugar
						} else {
							latCand[nLat++ % 3] = lat;
							if (nLat >= 3) {
								const float a = latCand[0], b = latCand[1], c = latCand[2];
								if (fmaxf(a, fmaxf(b, c)) - fminf(a, fminf(b, c)) < 0.001f * sr) { latencia = (a + b + c) / 3.f; estadoLazo = S_ENGANCHADO; }
							}
						}
					}
				}
			}
		} else estadoLazo = S_SIN_SENAL;
		latenciaMs = estadoLazo == S_ENGANCHADO ? latencia * dt * 1000.f : 0.f;

		// testigo: lo recibido en dos fases de cada escalón contra lo enviado, con retrasos de 0 a 300 ms
		if (opc.testigo && in.nRetorno > RET_EXP) {
			const int32_t largo = (int32_t)(0.05f * sr);
			if (tPaso == largo / 4) tRecA[iT] = in.retorno[RET_EXP];
			if (tPaso == (3 * largo) / 4) tRecB[iT] = in.retorno[RET_EXP];
			if (tPaso == 1) {
				iT = (iT + 1) & 31;
				if (nT < 32) nT++;
				if (nT >= 22) evaluarTestigo();
			}
		} else { estadoTestigo = S_SIN_SENAL; nT = 0; }
	}

	void evaluarTestigo() {
		const int N = 16;
		float mejor = -1.f, desv = 0.f;
		int lag = 0;
		for (int fase = 0; fase < 2; ++fase) {
			const float* rec = fase ? tRecB : tRecA;
			float mr = 0.f, vr = 0.f;
			for (int j = 1; j <= N; ++j) mr += rec[(iT - j + 64) & 31];
			mr /= N;
			for (int j = 1; j <= N; ++j) { const float d = rec[(iT - j + 64) & 31] - mr; vr += d * d; }
			desv = fmaxf(desv, sqrtf(vr / N));
			for (int L = 0; L <= 6; ++L) {
				float me = 0.f, se = 0.f, sxy = 0.f;
				for (int j = 1; j <= N; ++j) me += tEnv[(iT - j - L + 64) & 31];
				me /= N;
				for (int j = 1; j <= N; ++j) {
					const float de = tEnv[(iT - j - L + 64) & 31] - me, dr = rec[(iT - j + 64) & 31] - mr;
					se += de * de; sxy += de * dr;
				}
				const float r = (se > 0.f && vr > 0.f) ? sxy / sqrtf(se * vr) : 0.f;
				if (r > mejor) { mejor = r; lag = L; }
			}
		}
		testigoR = mejor; testigoRetraso = lag;
		if (desv < 0.002f) estadoTestigo = S_SIN_SENAL;   // menos de 20 mV de variación: no llega nada
		else estadoTestigo = mejor > 0.95f ? S_ENGANCHADO : S_DESORDENADO;
	}
};

static const char* const NOMBRE_SECCION[NSEC] = {"ES-5", "8GT", "8CV", "DC"};
static const char* const NOMBRE_GESTO[N_GESTOS] = {"abierto", "sostener", "criba", "fricción"};
static const char* const NOMBRE_REGLA[N_REGLAS] = {"—", "llenar silencios", "responder", "imitar", "contrastar"};
static const char* const NOMBRE_ZONA[3] = {"cuidado", "al límite", "error"};
static const char* const NOMBRE_ERROR[N_ERRORES] = {"corte simulado", "bits simulado", "real · lazo", "real · motor", "tope de tiempo", "real · VIGÍA"};

}  // namespace umbrales
