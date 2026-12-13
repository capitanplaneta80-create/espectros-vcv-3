// LectorPerfil.hpp — UMBRALES · lee perfiles en texto (res/perfiles/*.txt).
// Como comun/Scala.hpp, es la excepción a la regla 3 del contrato: usa la STL y corre fuera del hilo
// de audio. Solo lo incluyen los adaptadores, que le pasan al núcleo el Perfil ya armado.
//
// Formato, una salida por línea (los voltajes se escriben en voltios):
//
//   SECCION CANAL TIPO [MIN MAX] [@voz] Nombre libre del destino
//     SECCION  ES5 | GT | CV | DC        (DC = salidas del ES-9)
//     CANAL    1..8
//     TIPO     altura | compuerta | timbre | vca | libre | reservado
//     MIN MAX  rango en voltios (altura, timbre, vca); opcional
//     @voz     agrupa las salidas de un mismo instrumento (@victor)
//
//   Cabecera opcional:  nombre = …   escala = 0 3 5 7 10   raiz = 0   compuerta = 10
//   Las líneas que empiezan con # son comentarios.
//
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
#pragma once
#include "Perfil.hpp"
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace umbrales {

inline std::string minusculas(std::string s) {
	for (size_t i = 0; i < s.size(); ++i) s[i] = (char)std::tolower((unsigned char)s[i]);
	return s;
}

inline std::string recortar(const std::string& s) {
	size_t a = 0, b = s.size();
	while (a < b && std::isspace((unsigned char)s[a])) a++;
	while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
	return s.substr(a, b - a);
}

inline bool numero(const std::string& t, float& v) {
	char* fin = 0;
	v = std::strtof(t.c_str(), &fin);
	return fin != t.c_str() && *fin == 0;
}

// Devuelve false y explica el problema en `error` (con el número de línea).
inline bool leerPerfil(const std::string& texto, Perfil& p, std::string& error) {
	perfilVacio(p);
	std::istringstream in(texto);
	std::string linea;
	int num = 0;
	while (std::getline(in, linea)) {
		num++;
		const size_t hash = linea.find('#');
		if (hash != std::string::npos) linea = linea.substr(0, hash);
		linea = recortar(linea);
		if (linea.empty()) continue;
		std::ostringstream donde;
		donde << "línea " << num << ": ";

		const size_t igual = linea.find('=');
		if (igual != std::string::npos) {
			const std::string clave = minusculas(recortar(linea.substr(0, igual)));
			const std::string valor = recortar(linea.substr(igual + 1));
			if (clave == "nombre") copiarTexto(p.nombre, sizeof(p.nombre), valor.c_str());
			else if (clave == "raiz") p.raiz = (int8_t)(((std::atoi(valor.c_str()) % 12) + 12) % 12);
			else if (clave == "compuerta") {
				float v;
				if (!numero(valor, v) || v <= 0.f || v > 10.f) { error = donde.str() + "la compuerta va de 0 a 10 V"; return false; }
				p.alto = v / 10.f;
			} else if (clave == "escala") {
				p.escala = 0;
				std::istringstream g(valor);
				std::string t;
				while (g >> t) {
					float v;
					if (!numero(t, v)) { error = donde.str() + "la escala son semitonos separados por espacios"; return false; }
					const int s = (((int)v % 12) + 12) % 12;
					p.escala |= (uint16_t)(1u << s);
				}
				if (!p.escala) p.escala = 0xFFF;
			} else { error = donde.str() + "clave desconocida (nombre, escala, raiz o compuerta)"; return false; }
			continue;
		}

		std::istringstream g(linea);
		std::vector<std::string> tk;
		std::string t;
		while (g >> t) tk.push_back(t);
		if (tk.size() < 3) { error = donde.str() + "se esperaba SECCION CANAL TIPO"; return false; }
		const std::string sec = minusculas(tk[0]);
		int s = -1;
		if (sec == "es5" || sec == "es-5") s = ES5;
		else if (sec == "gt" || sec == "8gt" || sec == "esx-8gt") s = GT;
		else if (sec == "cv" || sec == "8cv" || sec == "esx-8cv") s = CV;
		else if (sec == "dc" || sec == "es9" || sec == "es-9") s = DC;
		if (s < 0) { error = donde.str() + "sección desconocida (ES5, GT, CV o DC)"; return false; }
		const int c = std::atoi(tk[1].c_str()) - 1;
		if (c < 0 || c >= NCH) { error = donde.str() + "el canal va de 1 a 8"; return false; }
		const std::string tipoTxt = minusculas(tk[2]);
		int tipo = -1;
		if (tipoTxt == "altura") tipo = T_ALTURA;
		else if (tipoTxt == "compuerta") tipo = T_COMPUERTA;
		else if (tipoTxt == "timbre") tipo = T_TIMBRE;
		else if (tipoTxt == "vca") tipo = T_VCA;
		else if (tipoTxt == "libre") tipo = T_LIBRE;
		else if (tipoTxt == "reservado") tipo = T_RESERVADO;
		if (tipo < 0) { error = donde.str() + "tipo desconocido (altura, compuerta, timbre, vca, libre, reservado)"; return false; }
		size_t i = 3;
		float a = 0.f, b = 0.f;
		if (i + 1 < tk.size() && numero(tk[i], a) && numero(tk[i + 1], b)) {
			if (b <= a) { error = donde.str() + "el rango va de menor a mayor"; return false; }
			if (a < -10.f || b > 10.f) { error = donde.str() + "el rango queda entre -10 y 10 V"; return false; }
			i += 2;
		}
		std::string voz;
		if (i < tk.size() && tk[i][0] == '@') { voz = minusculas(tk[i].substr(1)); i++; }
		if (!voz.empty() && p.nVoces >= NVOCES) {
			bool existe = false;
			for (int k = 0; k < p.nVoces; ++k) if (voz == p.voces[k]) existe = true;
			if (!existe) { error = donde.str() + "máximo 8 voces por perfil"; return false; }
		}
		std::string nombre;
		for (; i < tk.size(); ++i) nombre += (nombre.empty() ? "" : " ") + tk[i];
		ponerRanura(p, s, c, tipo, a, b, voz.empty() ? 0 : voz.c_str(), nombre.c_str());
	}
	return true;
}

}  // namespace umbrales
