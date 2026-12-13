// Perfil.hpp — UMBRALES · el mapa: qué alimenta cada una de las 32 salidas del sistema.
// Parte del núcleo (sin dependencias de plataforma). Los voltajes van en fracción de 10 V,
// como en VIGÍA; las alturas, en octavas.
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
#pragma once
#include <stdint.h>
#include <string.h>

namespace umbrales {

static const int NSEC = 4;    // secciones: 0 ES-5 · 1 ESX-8GT · 2 ESX-8CV · 3 salidas DC del ES-9 (como los carriles de VIGÍA)
static const int NCH = 8;     // canales por sección
static const int NVOCES = 8;

enum Seccion { ES5 = 0, GT = 1, CV = 2, DC = 3 };
enum Tipo { T_LIBRE = 0, T_ALTURA, T_COMPUERTA, T_TIMBRE, T_VCA, T_RESERVADO };

struct Ranura {
	uint8_t tipo;
	int8_t voz;          // índice en Perfil::voces; -1 sin voz
	float vMin, vMax;    // fracción de 10 V (la altura: −0,1 … 0,2 = −1 … +2 V)
	char nombre[32];
};

struct Perfil {
	char nombre[48];
	Ranura r[NSEC][NCH];
	uint16_t escala;     // máscara de 12 bits (bit 0 = raíz); 0xFFF = cromática
	int8_t raiz;         // 0 = Do
	float alto;          // compuerta alta, fracción de 10 V
	int nVoces;
	char voces[NVOCES][16];
};

inline void copiarTexto(char* dst, int n, const char* src) {
	int i = 0;
	for (; i + 1 < n && src[i]; ++i) dst[i] = src[i];
	dst[i] = 0;
}

inline void ranuraPorDefecto(Ranura& r, int tipo) {
	r.tipo = (uint8_t)tipo; r.voz = -1; r.nombre[0] = 0;
	switch (tipo) {
		case T_ALTURA: r.vMin = -0.1f; r.vMax = 0.2f; break;
		case T_COMPUERTA: r.vMin = 0.f; r.vMax = 1.f; break;
		default: r.vMin = 0.f; r.vMax = 0.5f; break;
	}
}

inline void perfilVacio(Perfil& p) {
	memset(&p, 0, sizeof(p));
	copiarTexto(p.nombre, sizeof(p.nombre), "sin nombre");
	for (int s = 0; s < NSEC; ++s) for (int c = 0; c < NCH; ++c) ranuraPorDefecto(p.r[s][c], T_LIBRE);
	p.escala = 0xFFF; p.raiz = 0; p.alto = 1.f; p.nVoces = 0;
}

inline int vozDe(Perfil& p, const char* nombre) {
	for (int k = 0; k < p.nVoces; ++k) if (strcmp(p.voces[k], nombre) == 0) return k;
	if (p.nVoces >= NVOCES) return -1;
	copiarTexto(p.voces[p.nVoces], 16, nombre);
	return p.nVoces++;
}

inline void ponerRanura(Perfil& p, int s, int c, int tipo, float vMinV, float vMaxV, const char* voz, const char* nombre) {
	Ranura& r = p.r[s][c];
	ranuraPorDefecto(r, tipo);
	if (vMaxV > vMinV) { r.vMin = vMinV / 10.f; r.vMax = vMaxV / 10.f; }
	r.voz = voz ? (int8_t)vozDe(p, voz) : (int8_t)-1;
	copiarTexto(r.nombre, sizeof(r.nombre), nombre);
}

// Perfil base: Tiptop Mantis, cableado de diciembre de 2026. Es idéntico a res/perfiles/mantis.txt
// (la prueba lo verifica); está aquí para que el núcleo funcione sin leer archivos.
inline void perfilMantis(Perfil& p) {
	perfilVacio(p);
	copiarTexto(p.nombre, sizeof(p.nombre), "Mantis · diciembre 2026");
	p.escala = (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10);   // pentatónica menor
	ponerRanura(p, DC, 0, T_ALTURA, -1.f, 2.f, "victor", "Victor V/OCT");
	ponerRanura(p, DC, 1, T_VCA, 0.f, 5.f, "victor", "Behringer 110 VCA (volumen Victor)");
	ponerRanura(p, DC, 2, T_ALTURA, -1.f, 2.f, "rings", "Rings V/OCT");
	ponerRanura(p, DC, 3, T_ALTURA, -1.f, 2.f, "westpest", "West Pest OSC PITCH");
	ponerRanura(p, DC, 4, T_ALTURA, -1.f, 2.f, "brains", "Brains V/OCT");
	ponerRanura(p, DC, 5, T_ALTURA, -1.f, 2.f, "pluck", "Pluck V/OCT");
	ponerRanura(p, DC, 6, T_TIMBRE, 0.f, 5.f, 0, "Skies BLEND");
	ponerRanura(p, DC, 7, T_RESERVADO, 0.f, 0.f, 0, "Lazo de audio -> entrada 2");
	ponerRanura(p, ES5, 0, T_COMPUERTA, 0.f, 0.f, "victor", "Victor GATE");
	ponerRanura(p, ES5, 1, T_COMPUERTA, 0.f, 0.f, "rings", "Rings STRUM");
	ponerRanura(p, ES5, 2, T_COMPUERTA, 0.f, 0.f, "brains", "Brains TRIG");
	ponerRanura(p, ES5, 3, T_COMPUERTA, 0.f, 0.f, "westpest", "West Pest DYNAMICS GATE");
	ponerRanura(p, GT, 2, T_COMPUERTA, 0.f, 0.f, "pluck", "Pluck TRIG");
	ponerRanura(p, GT, 7, T_RESERVADO, 0.f, 0.f, 0, "Ancla");
	ponerRanura(p, CV, 0, T_TIMBRE, 0.f, 5.f, "victor", "Victor X");
	ponerRanura(p, CV, 1, T_TIMBRE, 0.f, 5.f, "victor", "Victor Y");
	ponerRanura(p, CV, 2, T_TIMBRE, 0.f, 5.f, "brains", "Brains TIMBRE");
	ponerRanura(p, CV, 3, T_TIMBRE, 0.f, 5.f, "brains", "Brains MORPH");
	ponerRanura(p, CV, 4, T_TIMBRE, 0.f, 5.f, "rings", "Rings BRIGHTNESS");
	ponerRanura(p, CV, 5, T_TIMBRE, 0.f, 5.f, "rings", "Rings STRUCTURE");
	ponerRanura(p, CV, 6, T_TIMBRE, 0.f, 5.f, "pluck", "Pluck DAMP");
	ponerRanura(p, CV, 7, T_RESERVADO, 0.f, 0.f, 0, "Testigo de expansion -> entrada 7");
}

}  // namespace umbrales
