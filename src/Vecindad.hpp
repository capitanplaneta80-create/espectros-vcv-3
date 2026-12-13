// Vecindad.hpp — lo que VIGÍA le cuenta a UMBRALES cuando están pegados (VIGÍA a la izquierda),
// por el mecanismo de expansores de Rack: sin cables.
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
#pragma once
#include <stdint.h>

struct MensajeVigia {
	uint32_t eventos = 0;        // fallas registradas por VIGÍA (cortes, caídas, saltos, clics, motor, expansión)
	uint8_t ultimoTipo = 0;      // vigia::Tipo de la última
	bool audio = false;          // testigo de audio enganchado
	bool expActivo = false;      // hay algo en RET. EXP: VIGÍA lleva el testigo de expansión
	bool expEnganchado = false;
	float amp = 0.f, derivaPpm = 0.f, expError = 0.f;
};
