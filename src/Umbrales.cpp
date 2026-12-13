// UMBRALES — el ES-9 y sus expansiones tocados como un instrumento · ESPECTROS para VCV Rack
// Ph.D. Mauricio Vásquez Arias
// Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Cuatro secciones (ES-5, ESX-8GT, ESX-8CV y salidas DC del ES-9) con densidad, intensidad, velocidad
// y gesto; un organismo que escucha el RETORNO y propone según AGENCIA; y un eje BORDE que toca lejos
// de los límites del sistema, justo en ellos o más allá, con el error como material cuando se quiera.
// Adaptador delgado: voltajes → nucleos/umbrales/Nucleo.hpp. Perfiles en texto: res/perfiles/*.txt.
#include "plugin.hpp"
#include "Vecindad.hpp"
#include "umbrales/Nucleo.hpp"
#include "umbrales/LectorPerfil.hpp"
#include <osdialog.h>
#include <atomic>
#include <chrono>
#include <fstream>
#include <mutex>
#include <sstream>

using namespace umbrales;

static const char* const NOMBRE_COL[NSEC] = {"ES-5", "ESX-8GT", "ESX-8CV", "ES-9 DC"};
static const char* const DIVISIONES[9] = {"÷8", "÷4", "÷3", "÷2", "×1", "×2", "×3", "×4", "×8"};

struct VelocidadQuantity : ParamQuantity {
	std::string getDisplayValueString() override;
};
struct MapaQuantity : ParamQuantity {
	std::string getDisplayValueString() override;
};

struct Umbrales : Module {
	enum ParamId {
		AGENCIA_PARAM, BORDE_PARAM, MUTACION_PARAM, MAPA_PARAM,
		ENUMS(DENSIDAD_PARAM, NSEC), ENUMS(INTENSIDAD_PARAM, NSEC), ENUMS(VELOCIDAD_PARAM, NSEC), ENUMS(GESTO_PARAM, NSEC),
		ENUMS(ESCENA_PARAM, 4), TRANSICION_PARAM, TOMAR_PARAM, VISTA_PARAM,
		PARAMS_LEN
	};
	enum InputId { ENUMS(CARRIL_INPUTS, NSEC), RETORNO_INPUT, RELOJ_INPUT, AGENCIA_INPUT, BORDE_INPUT, MUTACION_INPUT, ESCENA_INPUT, INPUTS_LEN };
	enum OutputId { ENUMS(SECCION_OUTPUTS, NSEC), ACTIVIDAD_OUTPUT, ERROR_OUTPUT, OUTPUTS_LEN };
	enum LightId { ENUMS(ESCENA_LIGHTS, 4), TOMAR_LIGHT, ERROR_LIGHT, ENUMS(ZONA_LIGHTS, 3), VIGIA_LIGHT, LIGHTS_LEN };

	Nucleo nucleo;
	Entradas entradas;
	Salidas salidas;
	dsp::ClockDivider divControl;
	dsp::BooleanTrigger bTomar, bVista;
	float srActual = 0.f;
	int cuentaMedida = 0;
	int vista = 0;                          // 0 orquesta · 1 organismo · 2 umbrales
	std::atomic<float> motorUI{0.f};        // carga del motor (máximo), la escribe la interfaz como en VIGÍA
	std::atomic<float> motorMedioUI{0.f};

	// opciones del menú (el núcleo recibe una copia efectiva)
	bool optAncla = true, optTestigo = true, optPiloto = true;

	// vecindad con VIGÍA
	MensajeVigia mensajes[2];
	MensajeVigia vigia;
	bool hayVigia = false;

	// perfiles: la interfaz los lee y el hilo de audio los toma
	std::vector<std::string> rutas;
	std::string rutaPerfil, nombrePerfil = "Mantis · diciembre 2026", errorPerfil;
	int indiceCargado = -1;
	std::mutex mtxPerfil;
	Perfil perfilPendiente;
	std::atomic<bool> hayPerfil{false};

	// MIDI con aprendizaje (CC y notas, por canal)
	midi::InputQueue midiEntrada;
	int16_t ccParam[16][128];
	int16_t notaParam[16][128];
	std::atomic<int> aprendiendo{-1};

	Umbrales() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		ParamQuantity* p;
		p = configParam(AGENCIA_PARAM, 0.f, 1.f, 0.f, "AGENCIA", "%", 0.f, 100.f);
		p->description = "0: solo suena lo que se toca. Al medio, el organismo propone y quien toca corrige. 1: el organismo escucha el retorno y decide.";
		p = configParam(BORDE_PARAM, 0.f, 1.f, 0.f, "BORDE", "%", 0.f, 100.f);
		p->description = "Hasta 40 %: cuidado (baja su actividad si la CPU pasa de 60 %). 40–70 %: al límite (el lastre lleva la CPU hacia 85 %). Desde 70 %: error simulado; real solo si se arma en el menú.";
		p = configParam(MUTACION_PARAM, 0.f, 1.f, 0.2f, "MUTACIÓN", "%", 0.f, 100.f);
		p->description = "Del ritmo euclidiano al azar; saltos de altura, desorden de canales y frases más cortas del organismo.";
		configParam<MapaQuantity>(MAPA_PARAM, 0.f, 15.f, 0.f, "MAPA · perfil");
		getParamQuantity(MAPA_PARAM)->snapEnabled = true;
		for (int s = 0; s < NSEC; ++s) {
			const std::string n = NOMBRE_COL[s];
			configParam(DENSIDAD_PARAM + s, 0.f, DENSIDAD_MAX, 0.f, n + " · DENSIDAD", " eventos/s");
			configParam(INTENSIDAD_PARAM + s, 0.f, 1.f, 0.5f, n + " · INTENSIDAD (rango de voltaje o largo de compuerta)", "%", 0.f, 100.f);
			configParam<VelocidadQuantity>(VELOCIDAD_PARAM + s, 0.f, 1.f, 0.5f, n + " · VELOCIDAD");
			configSwitch(GESTO_PARAM + s, 0.f, 3.f, 0.f, n + " · GESTO", {"abierto", "sostener", "criba", "fricción"});
		}
		for (int i = 0; i < 4; ++i) configButton(ESCENA_PARAM + i, string::f("Escena %d (clic: recuperar · sostener: guardar)", i + 1));
		configParam(TRANSICION_PARAM, 0.f, 1.f, 0.4f, "Transición entre escenas", " s", 400.f, 0.05f, -0.05f);
		configButton(TOMAR_PARAM, "TOMAR / SOLTAR el control");
		configButton(VISTA_PARAM, "Vista: orquesta · organismo · umbrales");

		const char* sec[NSEC] = {"ES-5", "8GT", "8CV", "DC"};
		for (int s = 0; s < NSEC; ++s) {
			configInput(CARRIL_INPUTS + s, string::f("Carril %s (polifónico, un Merge con lo que iba al codificador)", sec[s]));
			configOutput(SECCION_OUTPUTS + s, string::f("Carril %s (8 canales, a un Split hacia el codificador)", sec[s]));
			configBypass(CARRIL_INPUTS + s, SECCION_OUTPUTS + s);
		}
		configInput(RETORNO_INPUT, "Retorno (Merge de las entradas del ES-9: canal n = entrada n)");
		configInput(RELOJ_INPUT, "Reloj común");
		configInput(AGENCIA_INPUT, "AGENCIA · 10 V = +100 %");
		configInput(BORDE_INPUT, "BORDE · 10 V = +100 %");
		configInput(MUTACION_INPUT, "MUTACIÓN · 10 V = +100 %");
		configInput(ESCENA_INPUT, "Siguiente escena guardada");
		configOutput(ACTIVIDAD_OUTPUT, "Actividad (0–10 V)");
		configOutput(ERROR_OUTPUT, "Error (compuerta en cada error, simulado o real)");

		leftExpander.producerMessage = &mensajes[0];
		leftExpander.consumerMessage = &mensajes[1];
		divControl.setDivision(16);
		olvidarMidi();
		calibrarLastre();
		nucleo.init(48000.f);
		buscarPerfiles();
	}

	void calibrarLastre() {
		const int N = 200000;
		const auto t0 = std::chrono::steady_clock::now();
		Nucleo::quemar(N);
		const auto t1 = std::chrono::steady_clock::now();
		const float ns = std::chrono::duration<float, std::nano>(t1 - t0).count() / N;
		nucleo.nsPorIteracion = ns > 0.05f ? ns : 1.f;
	}

	// ---------------------------------------------------------------- perfiles
	static std::string carpetaUsuario() { return asset::user("Espectros/Umbrales"); }

	void buscarPerfiles() {
		rutas.clear();
		const std::string dirs[2] = {asset::plugin(pluginInstance, "res/perfiles"), carpetaUsuario()};
		for (int d = 0; d < 2; ++d) {
			if (!system::isDirectory(dirs[d])) continue;
			std::vector<std::string> a = system::getEntries(dirs[d]);
			std::sort(a.begin(), a.end());
			for (size_t i = 0; i < a.size(); ++i) if (string::endsWith(a[i], ".txt") && rutas.size() < 16) rutas.push_back(a[i]);
		}
		if (!rutaPerfil.empty() && std::find(rutas.begin(), rutas.end(), rutaPerfil) == rutas.end() && rutas.size() < 16) rutas.push_back(rutaPerfil);
	}

	bool cargarPerfil(const std::string& ruta) {
		std::ifstream f(ruta.c_str());
		if (!f) { errorPerfil = "no se pudo abrir " + system::getFilename(ruta); return false; }
		std::stringstream ss; ss << f.rdbuf();
		Perfil p;
		std::string err;
		if (!leerPerfil(ss.str(), p, err)) { errorPerfil = system::getFilename(ruta) + ", " + err; return false; }
		{
			std::lock_guard<std::mutex> l(mtxPerfil);
			perfilPendiente = p;
			hayPerfil = true;
		}
		rutaPerfil = ruta; nombrePerfil = p.nombre; errorPerfil.clear();
		return true;
	}

	// la llama la interfaz cuando cambia el selector MAPA
	void revisarMapa() {
		if (rutas.empty()) return;
		const int i = clamp((int)std::round(params[MAPA_PARAM].getValue()), 0, (int)rutas.size() - 1);
		if (i != indiceCargado) { indiceCargado = i; cargarPerfil(rutas[i]); }
	}
	void elegirRuta(const std::string& ruta) {
		if (std::find(rutas.begin(), rutas.end(), ruta) == rutas.end()) { if (rutas.size() >= 16) rutas.pop_back(); rutas.push_back(ruta); }
		const int i = (int)(std::find(rutas.begin(), rutas.end(), ruta) - rutas.begin());
		params[MAPA_PARAM].setValue((float)i);
		indiceCargado = -1;
		revisarMapa();
	}

	// ---------------------------------------------------------------- MIDI
	void olvidarMidi() { for (int c = 0; c < 16; ++c) for (int i = 0; i < 128; ++i) ccParam[c][i] = notaParam[c][i] = -1; }
	void olvidarMidi(int id) {
		for (int c = 0; c < 16; ++c) for (int i = 0; i < 128; ++i) {
			if (ccParam[c][i] == id) ccParam[c][i] = -1;
			if (notaParam[c][i] == id) notaParam[c][i] = -1;
		}
	}
	std::string etiquetaMidi(int id) const {
		for (int c = 0; c < 16; ++c) for (int i = 0; i < 128; ++i) {
			if (ccParam[c][i] == id) return string::f("CC %d · canal %d", i, c + 1);
			if (notaParam[c][i] == id) return string::f("nota %d · canal %d", i, c + 1);
		}
		return "";
	}
	static bool esBoton(int id) { return (id >= ESCENA_PARAM && id < ESCENA_PARAM + 4) || id == TOMAR_PARAM || id == VISTA_PARAM; }

	void procesarMidi(int64_t frame) {
		midi::Message m;
		while (midiEntrada.tryPop(&m, frame)) {
			const int st = m.getStatus(), ch = m.getChannel(), num = m.getNote(), val = m.getValue();
			const int learn = aprendiendo.load();
			if (st == 0xb) {
				if (learn >= 0) { olvidarMidi(learn); ccParam[ch][num] = (int16_t)learn; aprendiendo = -1; }
				const int id = ccParam[ch][num];
				if (id >= 0) {
					if (esBoton(id)) params[id].setValue(val >= 64 ? 1.f : 0.f);
					else if (ParamQuantity* pq = getParamQuantity(id)) pq->setScaledValue(val / 127.f);
				}
			} else if (st == 0x9 || st == 0x8) {
				const bool on = st == 0x9 && val > 0;
				if (on && learn >= 0) { olvidarMidi(learn); notaParam[ch][num] = (int16_t)learn; aprendiendo = -1; }
				const int id = notaParam[ch][num];
				if (id >= 0) {
					if (esBoton(id)) params[id].setValue(on ? 1.f : 0.f);       // pads: presionado mientras suena
					else if (on) if (ParamQuantity* pq = getParamQuantity(id)) pq->setScaledValue(val / 127.f);
				}
			}
		}
	}

	// ---------------------------------------------------------------- controles
	Controles perillas() {
		Controles k;
		k.agencia = params[AGENCIA_PARAM].getValue();
		k.borde = params[BORDE_PARAM].getValue();
		k.mutacion = params[MUTACION_PARAM].getValue();
		for (int s = 0; s < NSEC; ++s) {
			k.densidad[s] = params[DENSIDAD_PARAM + s].getValue();
			k.intensidad[s] = params[INTENSIDAD_PARAM + s].getValue();
			k.velocidad[s] = params[VELOCIDAD_PARAM + s].getValue();
			k.gesto[s] = (int)std::round(params[GESTO_PARAM + s].getValue());
		}
		return k;
	}
	void escribirPerillas(const Controles& k) {
		params[AGENCIA_PARAM].setValue(k.agencia);
		params[BORDE_PARAM].setValue(k.borde);
		params[MUTACION_PARAM].setValue(k.mutacion);
		for (int s = 0; s < NSEC; ++s) {
			params[DENSIDAD_PARAM + s].setValue(k.densidad[s]);
			params[INTENSIDAD_PARAM + s].setValue(k.intensidad[s]);
			params[VELOCIDAD_PARAM + s].setValue(k.velocidad[s]);
			params[GESTO_PARAM + s].setValue((float)k.gesto[s]);
		}
	}
	float segundosTransicion() { return 0.05f * std::pow(400.f, params[TRANSICION_PARAM].getValue()) - 0.05f; }
	float cv(int id) { return inputs[id].getVoltage() / 10.f; }

	void control(const ProcessArgs& args) {
		const float h = args.sampleTime * divControl.getDivision();
		procesarMidi(args.frame);
		nucleo.carga = motorUI.load();
		nucleo.cargaMedia = motorMedioUI.load();

		// vecindad: VIGÍA pegado a la izquierda
		hayVigia = leftExpander.module && leftExpander.module->model == modelVigia;
		if (hayVigia) { vigia = *(MensajeVigia*)leftExpander.consumerMessage; nucleo.vecinoVigia(vigia.eventos); }
		else nucleo.sinVecino();
		nucleo.opc.ancla = optAncla;
		nucleo.opc.piloto = optPiloto;
		nucleo.opc.testigo = optTestigo && !(hayVigia && vigia.expActivo);   // si VIGÍA lleva el testigo, no se duplica

		// escenas (mueven las perillas de verdad)
		Controles k = perillas();
		const float seg = segundosTransicion();
		nucleo.transicion = seg;
		for (int i = 0; i < 4; ++i) nucleo.escenas.boton(i, params[ESCENA_PARAM + i].getValue() > 0.f, h, k, seg);
		if (nucleo.escenas.paso(h, k)) escribirPerillas(k);

		Controles c = k;
		c.agencia = clamp(k.agencia + cv(AGENCIA_INPUT), 0.f, 1.f);
		c.borde = clamp(k.borde + cv(BORDE_INPUT), 0.f, 1.f);
		c.mutacion = clamp(k.mutacion + cv(MUTACION_INPUT), 0.f, 1.f);
		nucleo.ctl = c;

		if (bTomar.process(params[TOMAR_PARAM].getValue() > 0.f)) nucleo.tomar(!nucleo.estaTomado());
		if (bVista.process(params[VISTA_PARAM].getValue() > 0.f)) vista = (vista + 1) % 3;

		const Escenas& e = nucleo.escenas;
		for (int i = 0; i < 4; ++i) {
			float b = e.actual == i ? 1.f : (e.guardada[i] ? 0.15f : 0.f);
			if (e.destello[i] > 0.f) b = std::fmod(e.destello[i], 0.2f) > 0.1f ? 1.f : 0.f;
			lights[ESCENA_LIGHTS + i].setBrightnessSmooth(b, h);
		}
		lights[TOMAR_LIGHT].setBrightness(nucleo.estaTomado() ? 1.f : 0.f);
		lights[ERROR_LIGHT].setBrightnessSmooth(nucleo.errorActivo ? 1.f : 0.f, h * 0.25f);
		for (int z = 0; z < 3; ++z) lights[ZONA_LIGHTS + z].setBrightness(nucleo.zona == z ? 1.f : 0.f);
		lights[VIGIA_LIGHT].setBrightness(hayVigia ? 1.f : 0.f);
	}

	void process(const ProcessArgs& args) override {
		if (args.sampleRate != srActual) { nucleo.init(args.sampleRate); srActual = args.sampleRate; }
		if (hayPerfil && mtxPerfil.try_lock()) { nucleo.ponerPerfil(perfilPendiente); hayPerfil = false; mtxPerfil.unlock(); }
		if (divControl.process()) control(args);

		for (int s = 0; s < NSEC; ++s) {
			Input& in = inputs[CARRIL_INPUTS + s];
			const int n = std::min(in.getChannels(), NCH);
			entradas.nCarril[s] = n;
			for (int c = 0; c < n; ++c) entradas.carril[s][c] = in.getVoltage(c) / 10.f;
		}
		Input& ret = inputs[RETORNO_INPUT];
		entradas.nRetorno = std::min(ret.getChannels(), NRET);
		for (int i = 0; i < entradas.nRetorno; ++i) entradas.retorno[i] = ret.getVoltage(i) / 10.f;
		entradas.hayReloj = inputs[RELOJ_INPUT].isConnected();
		entradas.reloj = inputs[RELOJ_INPUT].getVoltage() / 10.f;
		entradas.escena = inputs[ESCENA_INPUT].getVoltage() / 10.f;

		nucleo.process(entradas, salidas);

		for (int s = 0; s < NSEC; ++s) {
			Output& o = outputs[SECCION_OUTPUTS + s];
			o.setChannels(NCH);
			for (int c = 0; c < NCH; ++c) o.setVoltage(salidas.v[s][c] * 10.f, c);
		}
		outputs[ACTIVIDAD_OUTPUT].setVoltage(salidas.actividad * 10.f);
		outputs[ERROR_OUTPUT].setVoltage(salidas.error * 10.f);

		const int lastre = nucleo.lastre();   // solo cuando BORDE lo pide
		if (lastre > 0) {
			// calibración en vivo: cada ~0,1 s se mide cuánto tarda de verdad el lastre en este computador
			if (lastre >= 200 && ++cuentaMedida >= 4096) {
				cuentaMedida = 0;
				const auto t0 = std::chrono::steady_clock::now();
				Nucleo::quemar(lastre);
				const float ns = std::chrono::duration<float, std::nano>(std::chrono::steady_clock::now() - t0).count() / lastre;
				if (ns > 0.05f && ns < 50.f) nucleo.nsPorIteracion += 0.2f * (ns - nucleo.nsPorIteracion);
			} else Nucleo::quemar(lastre);
		}
	}

	void onReset(const ResetEvent& e) override {
		Module::onReset(e);
		nucleo.escenas = Escenas();
		nucleo.opc = Opciones();
		optAncla = optTestigo = optPiloto = true;
		nucleo.tomar(false);
		olvidarMidi();
	}

	// ---------------------------------------------------------------- patch
	json_t* dataToJson() override {
		json_t* r = json_object();
		json_object_set_new(r, "perfil", json_string(rutaPerfil.c_str()));
		json_object_set_new(r, "perfilArchivo", json_string(system::getFilename(rutaPerfil).c_str()));   // para abrir el patch en otro computador
		json_object_set_new(r, "vista", json_integer(vista));
		json_object_set_new(r, "tomado", json_boolean(nucleo.estaTomado()));
		json_object_set_new(r, "acoplarVoces", json_boolean(nucleo.opc.acoplarVoces));
		json_object_set_new(r, "ancla", json_boolean(optAncla));
		json_object_set_new(r, "testigo", json_boolean(optTestigo));
		json_object_set_new(r, "piloto", json_boolean(optPiloto));
		json_object_set_new(r, "topeError", json_real(nucleo.opc.topeError));
		// el error real nunca se guarda armado: siempre exige activación explícita
		json_t* esc = json_array();
		for (int i = 0; i < 4; ++i) {
			const Escenas& e = nucleo.escenas;
			if (!e.guardada[i]) { json_array_append_new(esc, json_null()); continue; }
			const Controles& k = e.slot[i];
			json_t* j = json_object();
			json_object_set_new(j, "agencia", json_real(k.agencia));
			json_object_set_new(j, "borde", json_real(k.borde));
			json_object_set_new(j, "mutacion", json_real(k.mutacion));
			json_t* sec = json_array();
			for (int s = 0; s < NSEC; ++s) {
				json_t* js = json_object();
				json_object_set_new(js, "densidad", json_real(k.densidad[s]));
				json_object_set_new(js, "intensidad", json_real(k.intensidad[s]));
				json_object_set_new(js, "velocidad", json_real(k.velocidad[s]));
				json_object_set_new(js, "gesto", json_integer(k.gesto[s]));
				json_array_append_new(sec, js);
			}
			json_object_set_new(j, "secciones", sec);
			json_array_append_new(esc, j);
		}
		json_object_set_new(r, "escenas", esc);
		json_t* mm = json_array();
		for (int c = 0; c < 16; ++c) for (int i = 0; i < 128; ++i) {
			const int16_t ids[2] = {ccParam[c][i], notaParam[c][i]};
			for (int t = 0; t < 2; ++t) {
				if (ids[t] < 0) continue;
				json_t* m = json_object();
				json_object_set_new(m, "tipo", json_string(t ? "nota" : "cc"));
				json_object_set_new(m, "canal", json_integer(c));
				json_object_set_new(m, "numero", json_integer(i));
				json_object_set_new(m, "param", json_integer(ids[t]));
				json_array_append_new(mm, m);
			}
		}
		json_object_set_new(r, "midiMapa", mm);
		json_object_set_new(r, "midi", midiEntrada.toJson());
		return r;
	}

	static float num(json_t* o, const char* k, float d) { json_t* j = json_object_get(o, k); return j ? (float)json_number_value(j) : d; }
	static bool bol(json_t* o, const char* k, bool d) { json_t* j = json_object_get(o, k); return j ? json_boolean_value(j) : d; }

	void dataFromJson(json_t* r) override {
		nucleo.opc.acoplarVoces = bol(r, "acoplarVoces", true);
		optAncla = bol(r, "ancla", true);
		optTestigo = bol(r, "testigo", true);
		optPiloto = bol(r, "piloto", true);
		nucleo.opc.topeError = clamp(num(r, "topeError", 3.f), 1.f, 10.f);
		nucleo.opc.errorReal = false;
		nucleo.tomar(bol(r, "tomado", false));
		vista = clamp((int)num(r, "vista", 0.f), 0, 2);
		if (json_t* esc = json_object_get(r, "escenas")) {
			for (int i = 0; i < 4 && i < (int)json_array_size(esc); ++i) {
				json_t* j = json_array_get(esc, i);
				Escenas& e = nucleo.escenas;
				if (!json_is_object(j)) { e.guardada[i] = false; continue; }
				Controles k;
				k.agencia = num(j, "agencia", 0.f); k.borde = num(j, "borde", 0.f); k.mutacion = num(j, "mutacion", 0.2f);
				json_t* sec = json_object_get(j, "secciones");
				for (int s = 0; sec && s < NSEC && s < (int)json_array_size(sec); ++s) {
					json_t* js = json_array_get(sec, s);
					k.densidad[s] = num(js, "densidad", 0.f); k.intensidad[s] = num(js, "intensidad", 0.5f);
					k.velocidad[s] = num(js, "velocidad", 0.5f); k.gesto[s] = clamp((int)num(js, "gesto", 0.f), 0, 3);
				}
				e.slot[i] = k; e.guardada[i] = true;
			}
		}
		olvidarMidi();
		if (json_t* mm = json_object_get(r, "midiMapa")) {
			size_t i; json_t* m;
			json_array_foreach(mm, i, m) {
				const int c = (int)num(m, "canal", 0.f) & 15, n = (int)num(m, "numero", 0.f) & 127, p = (int)num(m, "param", -1.f);
				if (p < 0 || p >= PARAMS_LEN) continue;
				json_t* t = json_object_get(m, "tipo");
				if (t && std::string(json_string_value(t)) == "nota") notaParam[c][n] = (int16_t)p; else ccParam[c][n] = (int16_t)p;
			}
		}
		if (json_t* j = json_object_get(r, "midi")) midiEntrada.fromJson(j);
		// el perfil: primero la ruta guardada; si no existe en este computador, el mismo archivo entre los perfiles
		std::string ruta;
		if (json_t* j = json_object_get(r, "perfil")) ruta = json_string_value(j);
		std::string archivo;
		if (json_t* j = json_object_get(r, "perfilArchivo")) archivo = json_string_value(j);
		buscarPerfiles();
		if (!ruta.empty() && system::isFile(ruta)) { rutaPerfil = ruta; elegirRuta(ruta); }
		else if (!archivo.empty())
			for (size_t i = 0; i < rutas.size(); ++i)
				if (system::getFilename(rutas[i]) == archivo) { elegirRuta(rutas[i]); break; }
	}
};

std::string VelocidadQuantity::getDisplayValueString() {
	Umbrales* m = dynamic_cast<Umbrales*>(module);
	const float v = clamp(getValue(), 0.f, 1.f);
	if (m && m->inputs[Umbrales::RELOJ_INPUT].isConnected()) return std::string("RELOJ ") + DIVISIONES[(int)std::round(v * 8.f)];
	return string::f("%.0f ppm", 15.f * std::pow(32.f, v));
}
std::string MapaQuantity::getDisplayValueString() {
	Umbrales* m = dynamic_cast<Umbrales*>(module);
	if (!m || m->rutas.empty()) return "Mantis (incorporado)";
	return system::getStem(m->rutas[clamp((int)std::round(getValue()), 0, (int)m->rutas.size() - 1)]);
}

// ================================================================ estética (la de VIGÍA)
static const NVGcolor U_C = nvgRGB(0x2e, 0xe6, 0xff);
static const NVGcolor U_M = nvgRGB(0xff, 0x3d, 0xc8);
static const NVGcolor U_H = nvgRGB(0xff, 0xb4, 0x2e);
static const NVGcolor U_V = nvgRGB(0x7c, 0xff, 0x4a);
static const NVGcolor U_R = nvgRGB(0xff, 0x40, 0x40);
static const NVGcolor U_TXT = nvgRGB(0xd8, 0xe2, 0xea);
static const NVGcolor U_DIM = nvgRGB(0x7d, 0x8a, 0x96);
static const NVGcolor COLOR_SEC[NSEC] = {U_V, U_C, U_H, U_M};   // los mismos colores de carril que VIGÍA

static std::shared_ptr<window::Font> fuenteUmbrales() { return APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf")); }

// "Aprender MIDI" en el clic derecho de cualquier perilla o botón
template <class TBase>
struct Aprendible : TBase {
	void appendContextMenu(ui::Menu* menu) override {
		Umbrales* m = dynamic_cast<Umbrales*>(this->module);
		if (!m) return;
		const int id = this->paramId;
		const std::string actual = m->etiquetaMidi(id);
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem(m->aprendiendo == id ? "Esperando un control MIDI…" : "Aprender MIDI", actual, [=]() { m->aprendiendo = id; }));
		if (!actual.empty()) menu->addChild(createMenuItem("Olvidar MIDI", "", [=]() { m->olvidarMidi(id); }));
	}
};

struct PantallaUmbrales : TransparentWidget {
	Umbrales* module = nullptr;

	void draw(const DrawArgs& args) override {
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 3.f);
		nvgFillColor(args.vg, nvgRGB(0x04, 0x05, 0x07));
		nvgFill(args.vg);
		if (!module) dibujar(args);
	}
	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1 && module) dibujar(args);
		Widget::drawLayer(args, layer);
	}
	void texto(NVGcontext* vg, float x, float y, float tam, NVGcolor c, int alin, const std::string& t) {
		nvgFontSize(vg, tam); nvgFillColor(vg, c);
		nvgTextAlign(vg, (alin < 0 ? NVG_ALIGN_LEFT : alin > 0 ? NVG_ALIGN_RIGHT : NVG_ALIGN_CENTER) | NVG_ALIGN_MIDDLE);
		nvgText(vg, x, y, t.c_str(), nullptr);
	}
	void rect(NVGcontext* vg, float x, float y, float w, float h, NVGcolor c) { nvgBeginPath(vg); nvgRect(vg, x, y, w, h); nvgFillColor(vg, c); nvgFill(vg); }
	void barra(NVGcontext* vg, float x, float y, float w, float h, float v, NVGcolor c) {
		rect(vg, x, y, w, h, nvgRGBA(0x16, 0x1a, 0x20, 255));
		rect(vg, x, y, w * clamp(v, 0.f, 1.f), h, c);
	}

	void dibujar(const DrawArgs& args) {
		NVGcontext* vg = args.vg;
		const float W = box.size.x, H = box.size.y;
		nvgSave(vg);
		nvgScissor(vg, 0, 0, W, H);
		std::shared_ptr<window::Font> f = fuenteUmbrales();
		if (f && f->handle >= 0) nvgFontFaceId(vg, f->handle);
		const int v = module ? module->vista : 0;
		static const char* TIT[3] = {"ORQUESTA", "ORGANISMO", "UMBRALES"};
		texto(vg, 5.f, 6.f, 8.f, U_H, -1, TIT[v]);
		if (module) {
			const Nucleo& n = module->nucleo;
			const bool err = !module->errorPerfil.empty();
			texto(vg, W - 5.f, 6.f, 6.5f, err ? U_R : U_DIM, 1, err ? "! " + module->errorPerfil : module->nombrePerfil);
			texto(vg, 5.f, H - 5.f, 6.5f, n.estaTomado() ? U_H : U_DIM, -1, n.estaTomado() ? "TOMADO" : string::f("agencia %d%%", (int)std::round(n.agenciaEf * 100.f)));
			texto(vg, W - 5.f, H - 5.f, 6.5f, n.zona == Z_ERROR ? U_R : n.zona == Z_LIMITE ? U_H : U_DIM, 1,
				string::f("%s · CPU %d%%%s", NOMBRE_ZONA[n.zona], (int)std::round(n.carga * 100.f), module->hayVigia ? " · VIGÍA" : ""));
			if (v == 0) orquesta(vg, n, W);
			else if (v == 1) organismo(vg, n, W);
			else umbrales(vg, n, W);
		} else {
			texto(vg, W / 2, H / 2, 12.f, U_H, 0, "UMBRALES");
		}
		nvgResetScissor(vg);
		nvgRestore(vg);
	}

	// las 32 salidas como luces agrupadas por sección
	void orquesta(NVGcontext* vg, const Nucleo& n, float W) {
		const Perfil& p = n.perfilActual();
		const float g = (W - 10.f) / NSEC;
		for (int s = 0; s < NSEC; ++s) {
			const float x0 = 5.f + s * g;
			texto(vg, x0 + g / 2, 17.f, 7.f, COLOR_SEC[s], 0, NOMBRE_COL[s]);
			for (int c = 0; c < NCH; ++c) {
				const float cx = x0 + 8.f + (c % 4) * ((g - 16.f) / 3.f), cy = 29.f + (c / 4) * 11.f;
				nvgBeginPath(vg); nvgCircle(vg, cx, cy, 4.2f);
				const int t = p.r[s][c].tipo;
				if (t == T_RESERVADO) { nvgStrokeColor(vg, nvgTransRGBAf(U_TXT, 0.35f + 0.65f * n.luz[s][c])); nvgStrokeWidth(vg, 1.1f); nvgStroke(vg); }
				else if (t == T_LIBRE) { nvgFillColor(vg, nvgRGBA(0x16, 0x1a, 0x20, 255)); nvgFill(vg); }
				else { nvgFillColor(vg, nvgTransRGBAf(COLOR_SEC[s], 0.12f + 0.88f * n.luz[s][c])); nvgFill(vg); }
			}
			texto(vg, x0 + g / 2, 52.f, 6.5f, U_DIM, 0, string::f("%.1f ev/s", n.densEf[s]));
			if (n.gestoEf[s] != G_ABIERTO) texto(vg, x0 + g / 2, 60.f, 6.5f, U_H, 0, NOMBRE_GESTO[n.gestoEf[s]]);
		}
	}

	// qué escucha y qué decide
	void organismo(NVGcontext* vg, const Nucleo& n, float W) {
		const float x = 5.f, w = W * 0.44f;
		texto(vg, x, 17.f, 6.5f, U_DIM, -1, "amplitud"); barra(vg, x + 44.f, 15.f, w - 44.f, 4.f, n.amplitud, U_C);
		texto(vg, x, 26.f, 6.5f, U_DIM, -1, "brillo"); barra(vg, x + 44.f, 24.f, w - 44.f, 4.f, n.brillo, U_C);
		texto(vg, x, 35.f, 6.5f, U_DIM, -1, string::f("ataques %.1f/s", n.ataques)); barra(vg, x + 58.f, 33.f, w - 58.f, 4.f, n.ataques / 8.f, U_C);
		texto(vg, x, 46.f, 6.5f, U_DIM, -1, "regla"); texto(vg, x + 28.f, 46.f, 8.f, U_TXT, -1, NOMBRE_REGLA[n.regla]);
		texto(vg, x, 55.f, 6.5f, U_DIM, -1, std::string("protagonista ") + NOMBRE_COL[n.protagonista]);
		const float x2 = W * 0.52f, w2 = W * 0.48f - 6.f;
		texto(vg, x2, 17.f, 6.5f, U_DIM, -1, "propone (eventos/s)");
		for (int s = 0; s < NSEC; ++s) {
			const float y = 26.f + s * 9.f;
			texto(vg, x2, y, 6.5f, COLOR_SEC[s], -1, NOMBRE_COL[s]);
			barra(vg, x2 + 34.f, y - 2.f, w2 - 34.f, 4.f, n.densOrg[s] / 32.f, nvgTransRGBAf(COLOR_SEC[s], 0.35f + 0.65f * n.agenciaEf));
		}
	}

	// CPU frente a las franjas de cuidado (60 %), límite (85 %) y error; lazo, testigo y registro
	void umbrales(NVGcontext* vg, const Nucleo& n, float W) {
		const float x = 5.f, w = W - 10.f, y = 13.f, h = 8.f;
		auto px = [&](float c) { return x + w * clamp(c / 1.1f, 0.f, 1.f); };
		rect(vg, x, y, px(CPU_CUIDADO) - x, h, nvgTransRGBAf(U_V, 0.18f));
		rect(vg, px(CPU_CUIDADO), y, px(CPU_LIMITE) - px(CPU_CUIDADO), h, nvgTransRGBAf(U_H, 0.2f));
		rect(vg, px(CPU_LIMITE), y, px(1.1f) - px(CPU_LIMITE), h, nvgTransRGBAf(U_R, 0.22f));
		rect(vg, x, y + 2.f, px(n.cargaMedia) - x, h - 4.f, U_DIM);
		rect(vg, px(n.carga) - 1.f, y, 2.f, h, U_TXT);
		if (n.objetivo > 0.f) rect(vg, px(n.objetivo) - 0.5f, y - 2.f, 1.f, h + 4.f, U_H);
		const float ms[3] = {CPU_CUIDADO, CPU_LIMITE, 1.f};
		for (int i = 0; i < 3; ++i) texto(vg, px(ms[i]), y + h + 4.f, 5.5f, U_DIM, 0, string::f("%d", (int)std::round(ms[i] * 100.f)));
		texto(vg, x, 31.f, 6.5f, U_TXT, -1, string::f("CPU %d%% · lastre %d%% · techo %d%%", (int)std::round(n.carga * 100.f), (int)std::round(n.lastreFrac * 100.f), (int)std::round(n.techo * 100.f)));
		if (n.opc.errorReal) texto(vg, x + w, 31.f, 6.5f, U_R, 1, "ERROR REAL ARMADO");
		else if (n.parcheSobreObjetivo) texto(vg, x + w, 31.f, 6.5f, U_H, 1, "el parche ya pasa el objetivo");
		else if (n.frenos) texto(vg, x + w, 31.f, 6.5f, U_DIM, 1, string::f("freno a 95 %%: %u", n.frenos));
		static const char* EST[4] = {"sin señal", "buscando", "enganchado", "desordenado"};
		const std::string lz = n.estadoLazo == S_ENGANCHADO ? string::f("lazo %.1f ms", n.latenciaMs) : std::string("lazo ") + EST[n.estadoLazo];
		texto(vg, x, 40.f, 6.5f, n.estadoLazo == S_ENGANCHADO ? U_V : U_DIM, -1, lz);
		std::string ts;
		if (module->hayVigia && module->vigia.expActivo) ts = module->vigia.expEnganchado ? string::f("testigo (VIGÍA) ok · %.2f V", module->vigia.expError * 10.f) : "testigo (VIGÍA) enganchando";
		else ts = std::string("testigo 8CV ") + EST[n.estadoTestigo];
		const bool tok = (module->hayVigia && module->vigia.expEnganchado) || n.estadoTestigo == S_ENGANCHADO;
		texto(vg, x + w * 0.4f, 40.f, 6.5f, tok ? U_V : n.estadoTestigo == S_DESORDENADO ? U_R : U_DIM, -1, ts);
		const int k = (int)std::min<uint32_t>(n.nErrores, 3);
		for (int i = 0; i < k; ++i) {
			const RegistroError& r = n.registro[(n.nErrores - 1 - i) % NREG];
			texto(vg, x, 49.f + i * 7.f, 6.f, i == 0 && n.errorActivo ? U_R : U_DIM, -1,
				string::f("%7.1f s  %-15s CPU %d%%", r.t, NOMBRE_ERROR[r.tipo], (int)std::round(r.carga * 100.f)));
		}
		if (n.nErrores > 3) texto(vg, x + w, 49.f, 6.f, U_DIM, 1, string::f("%u errores", n.nErrores));
	}
};

struct RotuloU { float x, y, tam; std::string txt; int alin, color; };
struct RotulosUmbrales : TransparentWidget {
	std::vector<RotuloU> lista;
	void draw(const DrawArgs& args) override {
		std::shared_ptr<window::Font> f = fuenteUmbrales();
		if (!f || f->handle < 0) return;
		nvgFontFaceId(args.vg, f->handle);
		const NVGcolor cs[] = {U_TXT, U_DIM, U_C, U_M, U_H, U_V, U_R};
		for (size_t i = 0; i < lista.size(); ++i) {
			const RotuloU& r = lista[i];
			nvgFontSize(args.vg, r.tam);
			nvgTextAlign(args.vg, (r.alin < 0 ? NVG_ALIGN_LEFT : r.alin > 0 ? NVG_ALIGN_RIGHT : NVG_ALIGN_CENTER) | NVG_ALIGN_MIDDLE);
			nvgFillColor(args.vg, cs[r.color]);
			const Vec p = mm2px(Vec(r.x, r.y));
			nvgText(args.vg, p.x, p.y, r.txt.c_str(), nullptr);
		}
	}
};

// ================================================================ panel (34 HP)
namespace pos {
static const float EJE_Y = 55.f, EJE_X[3] = {16.f, 50.f, 84.f}, CV_DX = 14.f, MAPA_X = 112.f;
static const float COL_X[NSEC] = {17.f, 46.f, 75.f, 104.f}, SEC_Y1 = 82.f, SEC_Y2 = 96.f, SEC_DX = 6.5f;
static const float ESC_Y = 115.f, ESC_X[4] = {12.f, 24.f, 36.f, 48.f}, TRANS_X = 63.f, TOMAR_X = 82.f, VISTA_X = 104.f;
static const float J_X[3] = {134.f, 149.f, 164.f}, J_Y_IN[3] = {21.f, 36.f, 51.f}, J_Y_OUT[2] = {80.f, 96.f};
}  // namespace pos

struct UmbralesWidget : ModuleWidget {
	UmbralesWidget(Umbrales* module) {
		using namespace pos;
		typedef Umbrales U;
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Umbrales.svg")));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		PantallaUmbrales* p = new PantallaUmbrales;
		p->module = module;
		p->box.pos = mm2px(Vec(4.5f, 9.5f));
		p->box.size = mm2px(Vec(115.f, 32.5f));
		addChild(p);

		RotulosUmbrales* r = new RotulosUmbrales;
		r->box.size = box.size;
		r->lista.push_back({4.f, 4.6f, 13.f, "UMBRALES", -1, 0});
		r->lista.push_back({169.f, 2.6f, 5.6f, "ESPECTROS · el ES-9 como instrumento", 1, 5});
		r->lista.push_back({169.f, 5.0f, 4.4f, "Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado", 1, 1});
		r->lista.push_back({169.f, 7.2f, 4.4f, "Escuela de Artes y Humanidades · Universidad EAFIT", 1, 1});

		// ejes de carácter
		const int ejes[3] = {U::AGENCIA_PARAM, U::BORDE_PARAM, U::MUTACION_PARAM};
		const int cvs[3] = {U::AGENCIA_INPUT, U::BORDE_INPUT, U::MUTACION_INPUT};
		const char* nombres[3] = {"AGENCIA", "BORDE", "MUTACIÓN"};
		const int colores[3] = {2, 4, 3};
		for (int i = 0; i < 3; ++i) {
			addParam(createParamCentered<Aprendible<RoundBigBlackKnob> >(mm2px(Vec(EJE_X[i], EJE_Y)), module, ejes[i]));
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(EJE_X[i] + CV_DX, EJE_Y + 3.f)), module, cvs[i]));
			r->lista.push_back({EJE_X[i] + 4.f, EJE_Y - 9.5f, 7.f, nombres[i], 0, colores[i]});
			r->lista.push_back({EJE_X[i] + CV_DX, EJE_Y - 3.5f, 5.f, "CV", 0, 1});
		}
		r->lista.push_back({EJE_X[0] - 8.f, EJE_Y + 9.f, 4.8f, "instrumento", 0, 1});
		r->lista.push_back({EJE_X[0] + 7.f, EJE_Y + 9.f, 4.8f, "organismo", 0, 1});
		r->lista.push_back({EJE_X[1] - 8.f, EJE_Y + 9.f, 4.8f, "cuidado", 0, 1});
		r->lista.push_back({EJE_X[1] + 7.f, EJE_Y + 9.f, 4.8f, "error", 0, 1});
		addChild(createLightCentered<SmallLight<GreenLight> >(mm2px(Vec(EJE_X[1] - 9.f, EJE_Y - 6.f)), module, U::ZONA_LIGHTS + 0));
		addChild(createLightCentered<SmallLight<YellowLight> >(mm2px(Vec(EJE_X[1] - 10.5f, EJE_Y - 2.5f)), module, U::ZONA_LIGHTS + 1));
		addChild(createLightCentered<SmallLight<RedLight> >(mm2px(Vec(EJE_X[1] - 11.f, EJE_Y + 1.5f)), module, U::ZONA_LIGHTS + 2));
		addParam(createParamCentered<Aprendible<RoundSmallBlackKnob> >(mm2px(Vec(MAPA_X, EJE_Y)), module, U::MAPA_PARAM));
		r->lista.push_back({MAPA_X, EJE_Y - 7.f, 6.f, "MAPA", 0, 0});
		addChild(createLightCentered<SmallLight<BlueLight> >(mm2px(Vec(MAPA_X, EJE_Y + 7.f)), module, U::VIGIA_LIGHT));
		r->lista.push_back({MAPA_X, EJE_Y + 9.6f, 4.3f, "VIGÍA", 0, 1});

		// secciones
		const int colSec[NSEC] = {5, 2, 4, 3};
		for (int s = 0; s < NSEC; ++s) {
			const float x = COL_X[s];
			r->lista.push_back({x, 70.5f, 7.f, NOMBRE_COL[s], 0, colSec[s]});
			addParam(createParamCentered<Aprendible<RoundSmallBlackKnob> >(mm2px(Vec(x - SEC_DX, SEC_Y1)), module, U::DENSIDAD_PARAM + s));
			addParam(createParamCentered<Aprendible<RoundSmallBlackKnob> >(mm2px(Vec(x + SEC_DX, SEC_Y1)), module, U::INTENSIDAD_PARAM + s));
			addParam(createParamCentered<Aprendible<RoundSmallBlackKnob> >(mm2px(Vec(x - SEC_DX, SEC_Y2)), module, U::VELOCIDAD_PARAM + s));
			addParam(createParamCentered<Aprendible<RoundSmallBlackKnob> >(mm2px(Vec(x + SEC_DX, SEC_Y2)), module, U::GESTO_PARAM + s));
			r->lista.push_back({x - SEC_DX, SEC_Y1 - 6.2f, 5.f, "DENS.", 0, 1});
			r->lista.push_back({x + SEC_DX, SEC_Y1 - 6.2f, 5.f, "INTENS.", 0, 1});
			r->lista.push_back({x - SEC_DX, SEC_Y2 - 6.2f, 5.f, "VELOC.", 0, 1});
			r->lista.push_back({x + SEC_DX, SEC_Y2 - 6.2f, 5.f, "GESTO", 0, 1});
		}

		// escenas, transición, TOMAR / SOLTAR y vista
		r->lista.push_back({30.f, ESC_Y - 7.f, 6.f, "ESCENAS", 0, 0});
		for (int i = 0; i < 4; ++i) {
			addParam(createLightParamCentered<Aprendible<VCVLightBezel<WhiteLight> > >(mm2px(Vec(ESC_X[i], ESC_Y)), module, U::ESCENA_PARAM + i, U::ESCENA_LIGHTS + i));
			r->lista.push_back({ESC_X[i], ESC_Y + 6.3f, 5.f, string::f("%d", i + 1), 0, 1});
		}
		addParam(createParamCentered<Aprendible<RoundSmallBlackKnob> >(mm2px(Vec(TRANS_X, ESC_Y)), module, U::TRANSICION_PARAM));
		r->lista.push_back({TRANS_X, ESC_Y - 7.f, 5.f, "TRANSICIÓN", 0, 1});
		addParam(createLightParamCentered<Aprendible<VCVLightBezel<YellowLight> > >(mm2px(Vec(TOMAR_X, ESC_Y)), module, U::TOMAR_PARAM, U::TOMAR_LIGHT));
		r->lista.push_back({TOMAR_X, ESC_Y - 7.f, 6.f, "TOMAR / SOLTAR", 0, 4});
		addParam(createParamCentered<Aprendible<VCVButton> >(mm2px(Vec(VISTA_X, ESC_Y)), module, U::VISTA_PARAM));
		r->lista.push_back({VISTA_X, ESC_Y - 7.f, 5.f, "VISTA", 0, 2});

		// entradas
		const char* car[NSEC] = {"ES-5", "8GT", "8CV", "DC"};
		r->lista.push_back({149.f, 11.f, 5.2f, "CARRILES · lo que el patch ya enviaba", 0, 1});
		for (int s = 0; s < NSEC; ++s) {
			const float x = J_X[s % 3], y = J_Y_IN[s / 3];
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(x, y)), module, U::CARRIL_INPUTS + s));
			r->lista.push_back({x, y - 6.f, 5.5f, car[s], 0, colSec[s]});
		}
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(J_X[1], J_Y_IN[1])), module, U::RETORNO_INPUT));
		r->lista.push_back({J_X[1], J_Y_IN[1] - 6.f, 5.5f, "RETORNO", 0, 2});
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(J_X[2], J_Y_IN[1])), module, U::RELOJ_INPUT));
		r->lista.push_back({J_X[2], J_Y_IN[1] - 6.f, 5.5f, "RELOJ", 0, 0});
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(J_X[0], J_Y_IN[2])), module, U::ESCENA_INPUT));
		r->lista.push_back({J_X[0], J_Y_IN[2] - 6.f, 5.5f, "ESCENA", 0, 0});
		r->lista.push_back({156.5f, J_Y_IN[2] - 4.f, 4.3f, "retorno: Merge de las", 0, 1});
		r->lista.push_back({156.5f, J_Y_IN[2] - 1.5f, 4.3f, "entradas del ES-9;", 0, 1});
		r->lista.push_back({156.5f, J_Y_IN[2] + 1.f, 4.3f, "2 y 7 son los lazos", 0, 1});

		// salidas
		r->lista.push_back({149.f, 69.f, 5.2f, "SALIDAS · Split hacia el codificador", 0, 1});
		for (int s = 0; s < NSEC; ++s) {
			const float x = J_X[s % 3], y = J_Y_OUT[s / 3];
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(x, y)), module, U::SECCION_OUTPUTS + s));
			r->lista.push_back({x, y - 6.f, 5.5f, car[s], 0, colSec[s]});
		}
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(J_X[1], J_Y_OUT[1])), module, U::ACTIVIDAD_OUTPUT));
		r->lista.push_back({J_X[1], J_Y_OUT[1] - 6.f, 5.5f, "ACTIVIDAD", 0, 0});
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(J_X[2], J_Y_OUT[1])), module, U::ERROR_OUTPUT));
		r->lista.push_back({J_X[2], J_Y_OUT[1] - 6.f, 5.5f, "ERROR", 0, 6});
		addChild(createLightCentered<MediumLight<RedLight> >(mm2px(Vec(J_X[2] + 5.6f, J_Y_OUT[1] - 6.f)), module, U::ERROR_LIGHT));

		r->lista.push_back({149.f, 110.f, 4.6f, "ancla ESX-8GT 8 · testigo ESX-8CV 8 → entrada 7", 0, 1});
		r->lista.push_back({149.f, 113.f, 4.6f, "lazo ES-9 salida 8 → entrada 2 · buffer 512", 0, 1});
		r->lista.push_back({149.f, 117.5f, 4.6f, "VIGÍA a la izquierda: comparte sus testigos", 0, 1});
		addChild(r);
	}

	void step() override {
		if (Umbrales* m = getModule<Umbrales>()) {
			m->motorUI.store((float)APP->engine->getMeterMax());
			m->motorMedioUI.store((float)APP->engine->getMeterAverage());
			m->revisarMapa();
		}
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		Umbrales* m = getModule<Umbrales>();
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createSubmenuItem("Perfil (MAPA)", m->nombrePerfil, [=](Menu* sub) {
			for (size_t i = 0; i < m->rutas.size(); ++i) {
				const std::string ruta = m->rutas[i];
				sub->addChild(createCheckMenuItem(system::getStem(ruta), "", [=]() { return m->rutaPerfil == ruta; }, [=]() { m->elegirRuta(ruta); }));
			}
		}));
		menu->addChild(createMenuItem("Cargar perfil (.txt)…", "", [=]() {
			osdialog_filters* filtros = osdialog_filters_parse("Perfil:txt");
			char* ruta = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, filtros);
			osdialog_filters_free(filtros);
			if (!ruta) return;
			const std::string r = ruta;
			std::free(ruta);
			std::ifstream f(r.c_str()); std::stringstream ss; ss << f.rdbuf();
			Perfil p; std::string err;
			if (!leerPerfil(ss.str(), p, err)) { osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, ("No se pudo leer el perfil: " + err).c_str()); return; }
			m->elegirRuta(r);
		}));
		menu->addChild(createMenuItem("Abrir la carpeta de perfiles propios", "", [=]() {
			const std::string dir = Umbrales::carpetaUsuario();
			system::createDirectories(dir);
			const std::string copia = system::join(dir, "mantis-propio.txt");
			if (!system::exists(copia)) system::copy(asset::plugin(pluginInstance, "res/perfiles/mantis.txt"), copia);
			system::openDirectory(dir);
		}));
		menu->addChild(createMenuItem("Volver a buscar perfiles", "", [=]() { m->buscarPerfiles(); m->indiceCargado = -1; m->revisarMapa(); }));
		if (!m->errorPerfil.empty()) menu->addChild(createMenuLabel("Error: " + m->errorPerfil));

		menu->addChild(new MenuSeparator);
		menu->addChild(createBoolPtrMenuItem("Armar el error real (BORDE sobre 70 % empuja la CPU de verdad)", "", &m->nucleo.opc.errorReal));
		menu->addChild(createIndexSubmenuItem("Tope por error real", {"1 s", "3 s", "5 s", "10 s"},
			[=]() { const float t = m->nucleo.opc.topeError; return (size_t)(t <= 1.f ? 0 : t <= 3.f ? 1 : t <= 5.f ? 2 : 3); },
			[=](size_t i) { const float v[4] = {1.f, 3.f, 5.f, 10.f}; m->nucleo.opc.topeError = v[i]; }));
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Canales reservados"));
		menu->addChild(createBoolPtrMenuItem("Ancla (ESX-8GT 8 siempre alto)", "", &m->optAncla));
		menu->addChild(createBoolPtrMenuItem("Testigo de expansión (ESX-8CV 8 → entrada 7)", "", &m->optTestigo));
		menu->addChild(createBoolPtrMenuItem("Lazo de audio (ES-9 salida 8 → entrada 2)", "", &m->optPiloto));
		menu->addChild(new MenuSeparator);
		menu->addChild(createBoolMenuItem("Acoplar voces (cada compuerta trae altura nueva)", "",
			[=]() { return m->nucleo.opc.acoplarVoces; },
			[=](bool v) { m->nucleo.opc.acoplarVoces = v; m->indiceCargado = -1; m->revisarMapa(); }));
		menu->addChild(createSubmenuItem("Entrada MIDI (MPK Mini o TMB del ES-9)", "", [=](Menu* sub) { appendMidiMenu(sub, &m->midiEntrada); }));
		menu->addChild(createMenuItem("Olvidar todo el MIDI aprendido", "", [=]() { m->olvidarMidi(); }));
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Clic derecho en una perilla: Aprender MIDI"));
		menu->addChild(createMenuLabel("Escenas: clic recupera · sostener 0,8 s guarda"));
	}
};

Model* modelUmbrales = createModel<Umbrales, UmbralesWidget>("Umbrales");
