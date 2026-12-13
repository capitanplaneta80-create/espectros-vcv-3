// VIGÍA 2 — laboratorio de hipótesis para la interfaz DC y sus expansiones · ESPECTROS para VCV Rack
// Ph.D. Mauricio Vásquez Arias
// Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Seis hipótesis sobre por qué falla el sistema (MOTOR, DATOS del ES-5, DENSIDAD de compuertas, USB,
// FUENTE, RELOJ), dos testigos que vuelven por cables de lazo (audio por una salida libre; una escalera
// de voltajes por el canal 8 del ESX-8CV) y un EXPERIMENTO que alterna condiciones mientras suena el
// patch: BASE · ANCLA (canal 8 del 8GT alto) · LÍMITE (compuertas a ≤ 20 Hz) · LASTRE (CPU extra).
// Adaptador delgado: voltajes → nucleos/vigia/Nucleo.hpp.
#include "plugin.hpp"
#include "vigia/Nucleo.hpp"
#include "Vecindad.hpp"
#include <osdialog.h>
#include <atomic>
#include <fstream>
#include <ctime>

using namespace vigia;

static const char* NOMBRE_CARRIL[NC] = {"ES-5", "8GT", "8CV", "DC"};
static const char* NOMBRE_TIPO[N_TIPOS] = {"", "CORTE", "CAÍDA", "SALTO", "CLIC", "MOTOR", "EXPANSIÓN"};
static const char* NOMBRE_COND[N_COND] = {"BASE", "ANCLA", "LÍMITE", "LASTRE"};
static const char* NOMBRE_HIP[N_HIP] = {"H1 MOTOR", "H2 DATOS ES-5", "H3 DENSIDAD", "H4 USB/HOST", "H5 FUENTE", "H6 RELOJ"};
static const char* DESC_HIP[N_HIP] = {
	"el CPU no alcanza y se pierden bloques",
	"patrones de bits corrompen el flujo del ES-5",
	"demasiadas compuertas por segundo",
	"cortes sin CPU ni carga: USB, driver, hub",
	"muchas compuertas altas a la vez",
	"motor e interfaz a frecuencias distintas",
};
enum Vista { V_HIPOTESIS = 0, V_EXPERIMENTO, V_PRUEBA, N_VISTAS };

struct Vigia : Module {
	enum ParamId { DURACION_PARAM, BLOQUE_PARAM, SENSIBILIDAD_PARAM, NIVEL_PARAM, PRUEBA_PARAM, EXPERIMENTO_PARAM, BORRAR_PARAM, VISTA_PARAM, PARAMS_LEN };
	enum InputId { ENUMS(CARRIL_INPUTS, NC), RETORNO_INPUT, RETORNO_EXP_INPUT, INPUTS_LEN };
	enum OutputId { ENUMS(CARRIL_OUTPUTS, NC), TESTIGO_OUTPUT, FALLA_OUTPUT, OUTPUTS_LEN };
	enum LightId { PRUEBA_LIGHT, EXPERIMENTO_LIGHT, BORRAR_LIGHT, VISTA_LIGHT, ENGANCHE_LIGHT, EXP_LIGHT, FALLA_LIGHT, LIGHTS_LEN };

	Nucleo nucleo;
	dsp::BooleanTrigger bPrueba, bExperimento, bBorrar, bVista;
	dsp::PulseGenerator pulsoFalla;
	uint32_t eventosVistos = 0;
	float luzFalla = 0.f;
	std::atomic<float> motorUI{0.f};
	float srActual = 0.f;
	int vista = V_HIPOTESIS;
	int lastre = 400;              // senos por muestra en la condición LASTRE
	volatile float sumidero = 0.f;

	Vigia() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(DURACION_PARAM, 2.f, 20.f, 6.f, "Prueba combinada: segundos por prueba", " s");
		auto* p = configParam(BLOQUE_PARAM, 10.f, 60.f, 20.f, "Experimento: segundos por condición", " s");
		p->description = "BASE, ANCLA, LÍMITE y LASTRE se alternan en orden aleatorio; más largo = evidencia más sólida.";
		configParam(SENSIBILIDAD_PARAM, 0.f, 1.f, 0.5f, "Sensibilidad a los clics", "%", 0.f, 100.f);
		configParam(NIVEL_PARAM, 1.f, 8.f, 5.f, "Nivel del testigo de audio", " V");
		configButton(PRUEBA_PARAM, "Prueba combinada sin el patch (otra vez: detener)");
		configButton(EXPERIMENTO_PARAM, "Experimento con el patch sonando (otra vez: detener)");
		configButton(BORRAR_PARAM, "Borrar registro y volver a enganchar");
		configButton(VISTA_PARAM, "Vista: hipótesis · experimento · prueba");
		for (int c = 0; c < NC; ++c) {
			configInput(CARRIL_INPUTS + c, string::f("Carril %s (polifónico, un Merge con lo que iba al codificador)", NOMBRE_CARRIL[c]));
			configOutput(CARRIL_OUTPUTS + c, string::f("Carril %s (polifónico, a un Split hacia el codificador)", NOMBRE_CARRIL[c]));
			configBypass(CARRIL_INPUTS + c, CARRIL_OUTPUTS + c);
		}
		configInput(RETORNO_INPUT, "Retorno del testigo de audio (entrada con el lazo de TESTIGO)");
		configInput(RETORNO_EXP_INPUT, "Retorno del testigo de expansión (entrada con el lazo desde ESX-8CV salida 8)");
		configOutput(TESTIGO_OUTPUT, "Testigo de audio 3001 Hz (hacia una salida libre)");
		configOutput(FALLA_OUTPUT, "Falla (10 ms a 10 V en cada evento)");
		nucleo.init(48000.f);
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override { nucleo.init(e.sampleRate); srActual = e.sampleRate; }
	void onReset(const ResetEvent& e) override { Module::onReset(e); nucleo.borrar(); nucleo.detenerPrueba(); nucleo.detenerExperimento(); }

	json_t* dataToJson() override {
		json_t* r = json_object();
		json_object_set_new(r, "vista", json_integer(vista));
		json_object_set_new(r, "lastre", json_integer(lastre));
		json_object_set_new(r, "anclaFija", json_boolean(nucleo.anclaFija));
		json_object_set_new(r, "limiteFijo", json_boolean(nucleo.limiteFijo));
		return r;
	}
	void dataFromJson(json_t* r) override {
		if (json_t* j = json_object_get(r, "vista")) vista = clamp((int)json_integer_value(j), 0, N_VISTAS - 1);
		if (json_t* j = json_object_get(r, "lastre")) lastre = clamp((int)json_integer_value(j), 0, 2000);
		if (json_t* j = json_object_get(r, "anclaFija")) nucleo.anclaFija = json_boolean_value(j);
		if (json_t* j = json_object_get(r, "limiteFijo")) nucleo.limiteFijo = json_boolean_value(j);
	}

	void process(const ProcessArgs& args) override {
		if (args.sampleRate != srActual) { nucleo.init(args.sampleRate); srActual = args.sampleRate; }
		nucleo.nivel = params[NIVEL_PARAM].getValue() / 10.f;
		nucleo.sensibilidad = params[SENSIBILIDAD_PARAM].getValue();
		nucleo.duracion = params[DURACION_PARAM].getValue();
		nucleo.bloque = params[BLOQUE_PARAM].getValue();
		nucleo.motor = motorUI.load();

		if (bPrueba.process(params[PRUEBA_PARAM].getValue() > 0.f)) {
			if (nucleo.enPrueba()) nucleo.detenerPrueba(); else { nucleo.iniciarPrueba(); vista = V_PRUEBA; }
		}
		if (bExperimento.process(params[EXPERIMENTO_PARAM].getValue() > 0.f)) {
			if (nucleo.experimento) nucleo.detenerExperimento(); else { nucleo.iniciarExperimento(); vista = V_EXPERIMENTO; }
		}
		if (bBorrar.process(params[BORRAR_PARAM].getValue() > 0.f)) { nucleo.borrar(); eventosVistos = 0; }
		if (bVista.process(params[VISTA_PARAM].getValue() > 0.f)) vista = (vista + 1) % N_VISTAS;

		const bool hayExp = inputs[RETORNO_EXP_INPUT].isConnected();
		const float ret = inputs[RETORNO_INPUT].isConnected() ? inputs[RETORNO_INPUT].getVoltage() / 10.f : 0.f;
		const float retExp = hayExp ? inputs[RETORNO_EXP_INPUT].getVoltage() / 10.f : 0.f;
		outputs[TESTIGO_OUTPUT].setVoltage(nucleo.process(ret, retExp, hayExp) * 10.f);

		const bool prueba = nucleo.enPrueba();
		const bool ancla = nucleo.ancla();
		for (int c = 0; c < NC; ++c) {
			Input& in = inputs[CARRIL_INPUTS + c];
			Output& out = outputs[CARRIL_OUTPUTS + c];
			const int nin = in.getChannels();
			int n = prueba ? 8 : nin;
			if ((c == 1 && ancla) || (c == 2 && hayExp)) n = std::max(n, 8);
			n = std::min(n, PORT_MAX_CHANNELS);
			out.setChannels(n);
			for (int ch = 0; ch < n; ++ch) {
				float v = prueba ? nucleo.generador(c) * 10.f : (ch < nin ? in.getVoltage(ch) : 0.f);
				if (c == 1 && ch == CANAL_ANCLA && ancla) v = 10.f;
				if (c == 2 && ch == CANAL_EXP && hayExp) v = nucleo.testigoExp() * 10.f;
				v = nucleo.limitar(c, ch, v / 10.f) * 10.f;
				out.setVoltage(v, ch);
				nucleo.carril(c, ch, v / 10.f);
			}
		}
		if (nucleo.lastre()) {
			float a = sumidero;
			for (int i = 0; i < lastre; ++i) a += std::sin(a + (float)i * 0.001f);
			sumidero = a * 1e-9f;
		}

		if (nucleo.nEventos != eventosVistos) { eventosVistos = nucleo.nEventos; pulsoFalla.trigger(0.01f); luzFalla = 1.f; }
		outputs[FALLA_OUTPUT].setVoltage(pulsoFalla.process(args.sampleTime) ? 10.f : 0.f);
		luzFalla *= 0.9997f;
		lights[FALLA_LIGHT].setBrightness(luzFalla);
		lights[ENGANCHE_LIGHT].setBrightness(nucleo.enganchado ? 1.f : 0.f);
		lights[EXP_LIGHT].setBrightness(nucleo.expEnganchado ? 1.f : (hayExp ? 0.25f : 0.f));
		lights[PRUEBA_LIGHT].setBrightness(prueba ? (nucleo.fase ? 1.f : 0.35f) : 0.f);
		lights[EXPERIMENTO_LIGHT].setBrightness(nucleo.experimento ? 1.f : 0.f);
		lights[BORRAR_LIGHT].setBrightness(0.f);
		lights[VISTA_LIGHT].setBrightness(0.f);

		// vecindad: si UMBRALES está pegado a la derecha, le cuenta los testigos y las fallas sin cables
		if (rightExpander.module && rightExpander.module->model == modelUmbrales) {
			MensajeVigia* m = (MensajeVigia*)rightExpander.module->leftExpander.producerMessage;
			if (m) {
				m->eventos = nucleo.nEventos;
				m->ultimoTipo = nucleo.nEventos ? nucleo.ev[(nucleo.nEventos - 1) % NEV].tipo : 0;
				m->audio = nucleo.enganchado; m->amp = nucleo.amp; m->derivaPpm = nucleo.derivaPpm;
				m->expActivo = nucleo.expActivo; m->expEnganchado = nucleo.expEnganchado; m->expError = nucleo.expError;
				rightExpander.module->leftExpander.requestMessageFlip();
			}
		}
	}

	// ---------------------------------------------------------------- textos
	static std::string combo(uint8_t m) {
		std::string s;
		for (int c = 0; c < NC; ++c) if (m & (1 << c)) { if (!s.empty()) s += "+"; s += NOMBRE_CARRIL[c]; }
		return s;
	}
	static std::string veces(float log2r) { return string::f("×%.2g", std::pow(2.f, log2r)); }

	std::string evidenciaTexto(const Evidencia& E, int h) const {
		const bool base = nucleo.segCond[C_BASE] >= 10.f;
		switch (h) {
			case H_MOTOR: {
				std::string s = string::f("CPU>85%% en %.0f%% de las fallas", E.fracMotor * 100.f);
				if (base && nucleo.segCond[C_LASTRE] >= 10.f) s += " · LASTRE " + veces(E.efecto[C_LASTRE]);
				return s;
			}
			case H_DATOS: {
				if (!nucleo.expActivo) return "sin testigo: ESX-8CV 8 -> entrada libre -> RET. EXP";
				if (!nucleo.expEnganchado && nucleo.total[EV_EXP] == 0) return "enganchando el testigo de expansión…";
				std::string s = string::f("%u fallas · GT3 en cero ×%.2g", nucleo.total[EV_EXP], E.rrLsb);
				if (base && nucleo.segCond[C_ANCLA] >= 10.f) s += " · ANCLA " + veces(E.efectoExp[C_ANCLA]);
				return s;
			}
			case H_DENSIDAD: {
				std::string s = string::f("con ráfagas ×%.2g", E.rrDenso);
				if (base && nucleo.segCond[C_LIMITE] >= 10.f) s += " · LÍMITE " + veces(E.efecto[C_LIMITE]);
				return s;
			}
			case H_USB: return string::f("%.0f%% de los cortes sin CPU ni carga", E.fracSinCausa * 100.f);
			case H_FUENTE: return string::f("con 4 o más compuertas altas ×%.2g", E.rrMuchas);
			default: return nucleo.enganchado ? string::f("deriva %+.1f ppm", nucleo.derivaPpm) : std::string("sin testigo de audio");
		}
	}
	static const char* veredicto(float p, int d) {
		if (d < 3) return "SIN DATOS";
		if (p > 0.5f) return "RESPALDADA";
		if (p > 0.15f) return "INDICIOS";
		if (p < -0.4f) return "REFUTADA";
		return "DÉBIL";
	}

	std::string informe() const {
		Evidencia E; nucleo.evidencia(E);
		std::string s;
		char fecha[64]; std::time_t ahora = std::time(nullptr); std::strftime(fecha, sizeof(fecha), "%Y-%m-%d %H:%M:%S", std::localtime(&ahora));
		s += "VIGÍA 2 · informe de hipótesis · ESPECTROS\n";
		s += "Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado\n";
		s += "Escuela de Artes y Humanidades, Universidad EAFIT\n\n";
		s += string::f("Fecha: %s · motor %.0f Hz · tiempo observado %.0f s\n", fecha, srActual, nucleo.t);
		s += string::f("Testigo de audio: %s · nivel %.0f%% · deriva %+.1f ppm\n", nucleo.enganchado ? "enganchado" : "sin retorno", nucleo.amp * 100.f, nucleo.derivaPpm);
		s += string::f("Testigo de expansión: %s · latencia %d muestras · error medio %.3f V\n",
			nucleo.expEnganchado ? "enganchado" : (nucleo.expActivo ? "sin enganche" : "no conectado"), nucleo.expLatencia, nucleo.expError * 10.f);
		s += string::f("Totales: cortes %u · caídas %u · saltos %u · clics %u · expansión %u · motor al límite %u\n\n",
			nucleo.total[EV_CORTE], nucleo.total[EV_CAIDA], nucleo.total[EV_SALTO], nucleo.total[EV_CLIC], nucleo.total[EV_EXP], nucleo.total[EV_MOTOR]);
		s += "HIPÓTESIS (−1 refutada … +1 respaldada)\n";
		for (int h = 0; h < N_HIP; ++h)
			s += string::f("  %-14s %+.2f  %-10s  %s\n                 %s\n", NOMBRE_HIP[h], E.puntaje[h], veredicto(E.puntaje[h], E.datos[h]), DESC_HIP[h], evidenciaTexto(E, h).c_str());
		s += "\nEXPERIMENTO (condición · segundos · fallas · de expansión · por minuto · respecto a BASE)\n";
		for (int k = 0; k < N_COND; ++k) {
			const float seg = nucleo.segCond[k];
			s += string::f("  %-7s %6.0f s  %5u  %5u  %6.2f/min  %s\n", NOMBRE_COND[k], seg, nucleo.fallasCond[k], nucleo.fallasExpCond[k],
				seg > 0.f ? nucleo.fallasCond[k] * 60.f / seg : 0.f, k == C_BASE ? "—" : veces(E.efecto[k]).c_str());
		}
		s += "\nPRUEBA COMBINADA (cortes/caídas/saltos/clics/expansión · nivel mínimo)\n";
		for (int k = 0; k < NCOMB; ++k) {
			s += string::f("  %-16s", combo(COMBOS[k]).c_str());
			for (int v = 0; v < NVEL; ++v) {
				const Resultado& R = nucleo.res[k * NVEL + v];
				if (!R.hecha) s += string::f(" | %2g Hz      —      ", VELOCIDADES[v]);
				else if (R.hecha == 2) s += string::f(" | %2g Hz sin testigo   ", VELOCIDADES[v]);
				else s += string::f(" | %2g Hz %u/%u/%u/%u/%u %3.0f%%", VELOCIDADES[v], R.n[EV_CORTE], R.n[EV_CAIDA], R.n[EV_SALTO], R.n[EV_CLIC], R.n[EV_EXP], R.nivelMin * 100.f);
			}
			s += "\n";
		}
		s += "\nEVENTOS (los más recientes al final)\n";
		const uint32_t n = std::min<uint32_t>(nucleo.nEventos, NEV);
		for (uint32_t j = 0; j < n; ++j) {
			const Evento& V = nucleo.ev[(nucleo.nEventos - n + j) % NEV];
			s += string::f("  %8.2f s  %-9s", V.t, NOMBRE_TIPO[V.tipo]);
			s += V.dur > 0.f ? string::f(" %6.1f ms", V.dur * 1000.f) : std::string("          ");
			s += string::f("  CPU %3.0f%%  altas %u  GT3=0 %s  ES5g8 %s", V.motor * 100.f, V.altas, V.lsbCero ? "sí" : "no", V.gate8 ? "alta" : "baja");
			for (int c = 0; c < NC; ++c) s += string::f("  %s %.0f/s", NOMBRE_CARRIL[c], V.tasa[c]);
			if (V.cond != 255) s += string::f("  [%s]", NOMBRE_COND[V.cond]);
			if (V.prueba != 255) s += string::f("  [prueba %s a %g Hz]", combo(COMBOS[V.prueba / NVEL]).c_str(), VELOCIDADES[V.prueba % NVEL]);
			s += "\n";
		}
		return s;
	}
};

// ================================================================ estética
static const NVGcolor V_C = nvgRGB(0x2e, 0xe6, 0xff);
static const NVGcolor V_M = nvgRGB(0xff, 0x3d, 0xc8);
static const NVGcolor V_H = nvgRGB(0xff, 0xb4, 0x2e);
static const NVGcolor V_V = nvgRGB(0x7c, 0xff, 0x4a);
static const NVGcolor V_R = nvgRGB(0xff, 0x40, 0x40);
static const NVGcolor V_P = nvgRGB(0xb0, 0x7c, 0xff);
static const NVGcolor V_TXT = nvgRGB(0xd8, 0xe2, 0xea);
static const NVGcolor V_DIM = nvgRGB(0x7d, 0x8a, 0x96);
static const NVGcolor COLOR_TIPO[N_TIPOS] = {V_DIM, V_R, V_H, V_M, V_C, nvgRGB(0xff, 0xff, 0xff), V_P};
static const NVGcolor COLOR_CARRIL[NC] = {V_V, V_C, V_H, V_M};

static std::shared_ptr<window::Font> fuenteVigia() { return APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf")); }

struct PantallaVigia : TransparentWidget {
	Vigia* module = nullptr;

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

	void dibujar(const DrawArgs& args) {
		NVGcontext* vg = args.vg;
		const float W = box.size.x, H = box.size.y;
		const Nucleo* n = module ? &module->nucleo : nullptr;
		nvgSave(vg);
		nvgScissor(vg, 0, 0, W, H);
		std::shared_ptr<window::Font> f = fuenteVigia();
		if (f && f->handle >= 0) nvgFontFaceId(vg, f->handle);

		// ---------------- franja superior: testigo y estado
		const float gx = 5.f, gy = 4.f, gw = W * 0.44f, gh = 34.f;
		rect(vg, gx, gy, gw, gh, nvgRGBA(0x10, 0x14, 0x18, 255));
		const float bw = gw / NHIST;
		for (int i = 0; i < NHIST; ++i) {
			float v; uint8_t marca = 0;
			if (n) { const uint32_t k = n->histPos + 1 + i; v = n->hist[k % NHIST]; marca = n->histMarca[k % NHIST]; }
			else v = 1.f - 0.95f * (i == 170) - 0.3f * (i > 200 && i < 206);
			v = clamp(v, 0.f, 1.2f);
			const float hh = gh * 0.8f * v;
			const NVGcolor c = v > 0.85f ? V_V : v > 0.3f ? V_H : V_R;
			rect(vg, gx + i * bw, gy + gh - hh, std::max(bw - 0.2f, 0.5f), hh, nvgTransRGBAf(c, 0.7f));
			if (marca) for (int t = N_TIPOS - 1; t > 0; --t) if (marca & (1 << t)) { rect(vg, gx + i * bw, gy, std::max(bw, 1.f), 4.f, COLOR_TIPO[t]); break; }
		}
		texto(vg, gx + 2.f, gy + 7.f, 6.f, V_DIM, -1, "testigo de audio · 12 s");
		const float sx = gx + gw + 7.f;
		const bool eng = n ? n->enganchado : true;
		const bool expOn = n ? n->expEnganchado : true;
		const float motor = module ? module->motorUI.load() : 0.48f;
		texto(vg, sx, gy + 4.f, 7.5f, eng ? V_V : V_R, -1, eng ? string::f("AUDIO %3.0f%%  %+.1f ppm", (n ? n->amp : 1.f) * 100.f, n ? n->derivaPpm : 0.3f) : string::f("AUDIO sin retorno · llega %.1f V", n ? n->llegaAudio * 10.f : 0.f));
		texto(vg, sx, gy + 13.f, 7.5f, expOn ? V_V : V_H, -1,
			expOn ? string::f("EXPANSIÓN ok · error %.2f V", n ? n->expError * 10.f : 0.01f) : (n && n->expActivo ? string::f("EXPANSIÓN enganchando · llega %.1f V", n->llegaExp * 10.f) : std::string("EXPANSIÓN sin lazo")));
		texto(vg, sx, gy + 22.f, 7.5f, motor > 0.9f ? V_R : motor > 0.7f ? V_H : V_TXT, -1, string::f("CPU %3.0f%%", motor * 100.f));
		static const char* CORTO[N_TIPOS] = {"", "COR", "CAÍ", "SAL", "CLI", "MOT", "EXP"};
		const float cw6 = (W - sx - 5.f) / 6.f;
		for (int t = 1; t < N_TIPOS; ++t) texto(vg, sx + (t - 1) * cw6, gy + 31.f, 6.5f, COLOR_TIPO[t], -1, string::f("%s %u", CORTO[t], n ? n->total[t] : (unsigned)(t == 6 ? 41 : t == 4 ? 7 : 1)));

		// ---------------- cuerpo
		const float by = gy + gh + 6.f;
		const int vista = module ? module->vista : V_HIPOTESIS;
		nvgBeginPath(vg); nvgMoveTo(vg, 4.f, by - 2.f); nvgLineTo(vg, W - 4.f, by - 2.f);
		nvgStrokeColor(vg, nvgRGB(0x1d, 0x28, 0x33)); nvgStrokeWidth(vg, 0.7f); nvgStroke(vg);
		if (vista == V_HIPOTESIS) hipotesis(vg, n, by, H);
		else if (vista == V_EXPERIMENTO) experimento(vg, n, W, by);
		else pruebaComb(vg, n, W, by);
		nvgResetScissor(vg);
		nvgRestore(vg);
	}

	void hipotesis(NVGcontext* vg, const Nucleo* n, float by, float H) {
		Evidencia E;
		if (n) n->evidencia(E);
		else {
			memset(&E, 0, sizeof(E));
			const float d[N_HIP] = {-0.35f, 0.92f, 0.2f, -0.4f, -0.1f, -0.33f};
			for (int k = 0; k < N_HIP; ++k) { E.puntaje[k] = d[k]; E.datos[k] = 40; }
		}
		texto(vg, 5.f, by + 4.f, 7.f, V_DIM, -1, "HIPÓTESIS · −1 refutada  +1 respaldada");
		const float rh = (H - by - 12.f) / N_HIP;
		for (int h = 0; h < N_HIP; ++h) {
			const float y = by + 12.f + h * rh + rh * 0.35f;
			const float p = E.puntaje[h];
			const bool sinDatos = E.datos[h] < 3;
			const NVGcolor c = sinDatos ? V_DIM : p > 0.5f ? V_R : p > 0.15f ? V_H : p < -0.4f ? V_V : V_TXT;
			texto(vg, 5.f, y, 7.5f, c, -1, NOMBRE_HIP[h]);
			const float bx = 66.f, bwid = 70.f, mid = bx + bwid / 2;
			rect(vg, bx, y - 2.5f, bwid, 5.f, nvgRGBA(0x16, 0x1a, 0x20, 255));
			rect(vg, mid - 0.4f, y - 3.5f, 0.8f, 7.f, V_DIM);
			if (!sinDatos) {
				const float wv = p * bwid / 2;
				rect(vg, wv >= 0 ? mid : mid + wv, y - 2.5f, std::fabs(wv), 5.f, nvgTransRGBAf(c, 0.85f));
			}
			texto(vg, bx + bwid + 4.f, y, 6.5f, c, -1, Vigia::veredicto(p, E.datos[h]));
			const std::string ev = module ? module->evidenciaTexto(E, h) : std::string(h == H_DATOS ? "41 fallas · GT3 en cero ×14 · ANCLA ×0.11" : "");
			texto(vg, bx + bwid + 46.f, y - 2.5f, 6.f, V_TXT, -1, ev);
			texto(vg, bx + bwid + 46.f, y + 4.f, 5.2f, V_DIM, -1, DESC_HIP[h]);
		}
	}

	void experimento(NVGcontext* vg, const Nucleo* n, float W, float by) {
		Evidencia E;
		if (n) n->evidencia(E); else memset(&E, 0, sizeof(E));
		std::string tit = "EXPERIMENTO";
		if (n && n->experimento) tit += string::f(" · ronda %d · %s · quedan %.0f s", n->ronda + 1, NOMBRE_COND[n->cond], n->bloque - n->tBloque);
		else tit += " · pulsa EXPERIM. con el patch sonando";
		if (n && !n->enganchado && !n->expEnganchado) tit += " · SIN TESTIGOS: no mide";
		texto(vg, 5.f, by + 4.f, 7.f, n && n->experimento ? V_H : V_DIM, -1, tit);
		const float x0 = 5.f, cols[6] = {0.f, 40.f, 78.f, 112.f, 150.f, 192.f};
		const char* cab[6] = {"condición", "segundos", "fallas", "de exp.", "por min", "vs BASE"};
		for (int k = 0; k < 6; ++k) texto(vg, x0 + cols[k], by + 14.f, 6.f, V_DIM, -1, cab[k]);
		for (int k = 0; k < N_COND; ++k) {
			const float y = by + 23.f + k * 9.f;
			const bool act = n && n->experimento && n->cond == k;
			if (act) rect(vg, x0 - 2.f, y - 4.f, 230.f, 8.f, nvgRGBA(0xff, 0xb4, 0x2e, 40));
			const float seg = n ? n->segCond[k] : 60.f;
			const unsigned fa = n ? n->fallasCond[k] : (k == 1 ? 2u : 20u), fe = n ? n->fallasExpCond[k] : (k == 1 ? 1u : 17u);
			texto(vg, x0 + cols[0], y, 7.f, act ? V_H : V_TXT, -1, NOMBRE_COND[k]);
			texto(vg, x0 + cols[1], y, 7.f, V_TXT, -1, string::f("%.0f", seg));
			texto(vg, x0 + cols[2], y, 7.f, V_TXT, -1, string::f("%u", fa));
			texto(vg, x0 + cols[3], y, 7.f, V_TXT, -1, string::f("%u", fe));
			texto(vg, x0 + cols[4], y, 7.f, V_TXT, -1, string::f("%.1f", seg > 0.f ? fa * 60.f / seg : 0.f));
			if (k != C_BASE) {
				const float ef = n ? E.efecto[k] : (k == 1 ? -3.f : 0.1f);
				texto(vg, x0 + cols[5], y, 7.f, ef < -1.f ? V_V : ef > 1.f ? V_R : V_TXT, -1, Vigia::veces(ef));
			}
		}
		const float cy = by + 23.f + N_COND * 9.f + 6.f;
		texto(vg, x0, cy, 6.5f, V_DIM, -1, "CONTEXTO AHORA");
		for (int c = 0; c < NC; ++c) {
			const float y = cy + 9.f + c * 8.f;
			const float r = n ? n->tasa[c] : 6.f * (c + 1);
			texto(vg, x0, y, 6.5f, COLOR_CARRIL[c], -1, NOMBRE_CARRIL[c]);
			const float bx = x0 + 24.f, bwid = 110.f;
			rect(vg, bx, y - 2.f, bwid, 4.f, nvgRGBA(0x14, 0x18, 0x1c, 255));
			const float fr = clamp(std::log2(1.f + r) / std::log2(1.f + 2048.f), 0.f, 1.f);
			rect(vg, bx, y - 2.f, bwid * fr, 4.f, nvgTransRGBAf(COLOR_CARRIL[c], 0.8f));
			texto(vg, bx + bwid + 4.f, y, 6.f, V_DIM, -1, string::f("%.0f/s · %u canales", r, n ? n->canales[c] : 3u));
		}
		const float tx = W - 88.f;
		const bool lsb = n ? n->lsbCero : true;
		texto(vg, tx, cy + 9.f, 6.5f, V_TXT, -1, string::f("compuertas altas %d", n ? n->altas : 2));
		texto(vg, tx, cy + 17.f, 6.5f, lsb ? V_H : V_TXT, -1, string::f("byte GT3 en cero: %s", lsb ? "sí" : "no"));
		texto(vg, tx, cy + 25.f, 6.5f, V_TXT, -1, string::f("compuerta 8 ES-5: %s", (n && n->gate8) ? "alta" : "baja"));
		texto(vg, tx, cy + 33.f, 6.5f, (n && n->ancla()) ? V_V : V_DIM, -1, (n && n->ancla()) ? "ANCLA activa" : "ancla inactiva");
	}

	void pruebaComb(NVGcontext* vg, const Nucleo* n, float W, float by) {
		const float ty = by + 16.f, lx = 30.f, cw = (W - lx - 6.f) / NCOMB, ch = 10.f;
		const bool hay = n && n->enPrueba();
		std::string t = "PRUEBA COMBINADA (sin el patch)";
		if (hay) t += string::f(" · %d/%d · %s a %g Hz · %s", n->prueba + 1, NPRUEBAS, Vigia::combo(COMBOS[n->prueba / NVEL]).c_str(), VELOCIDADES[n->prueba % NVEL], n->fase ? "activa" : "descanso");
		else if (n && n->terminada) t += " · terminada";
		if (n && !n->enganchado && !n->expEnganchado) t += " · SIN TESTIGOS: gris = no medido";
		texto(vg, 5.f, by + 4.f, 7.f, hay ? V_H : V_DIM, -1, t);
		for (int v = 0; v < NVEL; ++v) texto(vg, lx - 3.f, ty + v * ch + ch / 2, 6.5f, V_DIM, 1, string::f("%g Hz", VELOCIDADES[v]));
		for (int k = 0; k < NCOMB; ++k) {
			const float x = lx + k * cw;
			for (int v = 0; v < NVEL; ++v) {
				const int p = k * NVEL + v;
				NVGcolor c = nvgRGBA(0x18, 0x1c, 0x22, 255);
				if (n && n->res[p].hecha == 2) c = nvgRGBA(0x40, 0x44, 0x4c, 255);
				else if (n && n->res[p].hecha) {
					const Resultado& R = n->res[p];
					if (R.n[EV_CORTE] || R.n[EV_EXP] || R.nivelMin < 0.3f) c = V_R;
					else if (R.n[EV_CAIDA] || R.n[EV_SALTO]) c = V_H;
					else if (R.n[EV_CLIC]) c = nvgRGB(0xd0, 0xd0, 0x40);
					else c = nvgRGB(0x2a, 0x8a, 0x3a);
				}
				rect(vg, x + 0.6f, ty + v * ch + 0.6f, cw - 1.2f, ch - 1.2f, c);
				if (hay && n->prueba == p) { nvgBeginPath(vg); nvgRect(vg, x + 0.3f, ty + v * ch + 0.3f, cw - 0.6f, ch - 0.6f); nvgStrokeColor(vg, V_TXT); nvgStrokeWidth(vg, 1.f); nvgStroke(vg); }
			}
			for (int c = 0; c < NC; ++c) {
				nvgBeginPath(vg); nvgCircle(vg, x + cw / 2, ty + NVEL * ch + 6.f + c * 6.f, 1.7f);
				nvgFillColor(vg, (COMBOS[k] & (1 << c)) ? COLOR_CARRIL[c] : nvgRGBA(0x30, 0x34, 0x3a, 255)); nvgFill(vg);
			}
		}
		for (int c = 0; c < NC; ++c) texto(vg, lx - 3.f, ty + NVEL * ch + 6.f + c * 6.f, 5.5f, COLOR_CARRIL[c], 1, NOMBRE_CARRIL[c]);
	}
};

struct RotuloV { float x, y, tam; const char* txt; int alin, color; };
struct RotulosVigia : TransparentWidget {
	std::vector<RotuloV> lista;
	void draw(const DrawArgs& args) override {
		std::shared_ptr<window::Font> f = fuenteVigia();
		if (!f || f->handle < 0) return;
		nvgFontFaceId(args.vg, f->handle);
		const NVGcolor cs[] = {V_TXT, V_DIM, V_C, V_M, V_H, V_V, V_R};
		for (const RotuloV& r : lista) {
			nvgFontSize(args.vg, r.tam);
			nvgTextAlign(args.vg, (r.alin < 0 ? NVG_ALIGN_LEFT : r.alin > 0 ? NVG_ALIGN_RIGHT : NVG_ALIGN_CENTER) | NVG_ALIGN_MIDDLE);
			nvgFillColor(args.vg, cs[r.color]);
			const Vec p = mm2px(Vec(r.x, r.y));
			nvgText(args.vg, p.x, p.y, r.txt, nullptr);
		}
	}
};

// ================================================================ panel (24 HP)
static const float KV[8] = {8.5f, 23.5f, 38.5f, 53.4f, 68.4f, 83.4f, 98.4f, 113.4f};

struct VigiaWidget : ModuleWidget {
	VigiaWidget(Vigia* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Vigia.svg")));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		PantallaVigia* p = new PantallaVigia;
		p->module = module;
		p->box.pos = mm2px(Vec(4.f, 9.5f));
		p->box.size = mm2px(Vec(113.92f, 62.f));
		addChild(p);

		typedef Vigia V;
		const float yk = 83.f;
		addParam(createParamCentered<RoundSmallBlackKnob>(mm2px(Vec(KV[0], yk)), module, V::DURACION_PARAM));
		addParam(createParamCentered<RoundSmallBlackKnob>(mm2px(Vec(KV[1], yk)), module, V::BLOQUE_PARAM));
		addParam(createParamCentered<RoundSmallBlackKnob>(mm2px(Vec(KV[2], yk)), module, V::SENSIBILIDAD_PARAM));
		addParam(createParamCentered<RoundSmallBlackKnob>(mm2px(Vec(KV[3], yk)), module, V::NIVEL_PARAM));
		addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(KV[4], yk)), module, V::PRUEBA_PARAM, V::PRUEBA_LIGHT));
		addParam(createLightParamCentered<VCVLightBezel<GreenLight>>(mm2px(Vec(KV[5], yk)), module, V::EXPERIMENTO_PARAM, V::EXPERIMENTO_LIGHT));
		addParam(createLightParamCentered<VCVLightBezel<WhiteLight>>(mm2px(Vec(KV[6], yk)), module, V::BORRAR_PARAM, V::BORRAR_LIGHT));
		addParam(createLightParamCentered<VCVLightBezel<BlueLight>>(mm2px(Vec(KV[7], yk)), module, V::VISTA_PARAM, V::VISTA_LIGHT));

		for (int c = 0; c < NC; ++c) {
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(KV[c], 101.f)), module, V::CARRIL_INPUTS + c));
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(KV[c], 116.6f)), module, V::CARRIL_OUTPUTS + c));
		}
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(KV[5], 101.f)), module, V::RETORNO_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(KV[6], 101.f)), module, V::RETORNO_EXP_INPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(KV[5], 116.6f)), module, V::TESTIGO_OUTPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(KV[7], 116.6f)), module, V::FALLA_OUTPUT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(KV[5] + 5.6f, 96.f)), module, V::ENGANCHE_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(KV[6] + 5.6f, 96.f)), module, V::EXP_LIGHT));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(KV[7], 101.f)), module, V::FALLA_LIGHT));

		RotulosVigia* r = new RotulosVigia;
		r->box.size = box.size;
		const float t = 6.0f, s = 6.0f;
		r->lista = {
			{4.f, 4.6f, 13.f, "VIGÍA", -1, 0},
			{118.f, 2.6f, 5.6f, "ESPECTROS · laboratorio de hipótesis de la interfaz", 1, 5},
			{118.f, 5.0f, 4.4f, "Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado", 1, 1},
			{118.f, 7.2f, 4.4f, "Escuela de Artes y Humanidades · Universidad EAFIT", 1, 1},
			{KV[0], 76.5f, t, "DURACIÓN", 0, 0}, {KV[1], 76.5f, t, "BLOQUE", 0, 0}, {KV[2], 76.5f, t, "SENSIBIL.", 0, 0}, {KV[3], 76.5f, t, "NIVEL", 0, 0},
			{KV[4], 76.5f, t, "PRUEBA", 0, 4}, {KV[5], 76.5f, t, "EXPERIM.", 0, 5}, {KV[6], 76.5f, t, "BORRAR", 0, 0}, {KV[7], 76.5f, t, "VISTA", 0, 2},
			{KV[0], 94.5f, s, "ES-5", 0, 5}, {KV[1], 94.5f, s, "8GT", 0, 2}, {KV[2], 94.5f, s, "8CV", 0, 4}, {KV[3], 94.5f, s, "DC", 0, 3},
			{KV[5], 94.5f, s, "RETORNO", 0, 2}, {KV[6], 94.5f, s, "RET. EXP", 0, 3},
			{KV[0] - 5.f, 108.6f, 4.8f, "arriba entran · abajo salen al codificador", -1, 1},
			{KV[5], 110.2f, s, "TESTIGO", 0, 2}, {KV[7], 110.2f, s, "FALLA", 0, 6},
			{KV[6], 108.0f, 4.3f, "lazo: 8CV sal. 8", 0, 1}, {KV[6], 110.6f, 4.3f, "a entrada libre", 0, 1}, {KV[6], 113.2f, 4.3f, "y a RET. EXP", 0, 1},
		};
		addChild(r);
	}

	void step() override {
		if (Vigia* m = getModule<Vigia>()) m->motorUI.store((float)APP->engine->getMeterMax());
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		Vigia* m = getModule<Vigia>();
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Guardar informe (.txt)…", "", [=]() {
			osdialog_filters* filtros = osdialog_filters_parse("Texto:txt");
			char* ruta = osdialog_file(OSDIALOG_SAVE, nullptr, "VIGIA informe.txt", filtros);
			osdialog_filters_free(filtros);
			if (!ruta) return;
			std::ofstream f(ruta, std::ios::binary);
			f << m->informe();
			std::free(ruta);
		}));
		menu->addChild(createMenuItem("Copiar informe al portapapeles", "", [=]() { glfwSetClipboardString(APP->window->win, m->informe().c_str()); }));
		menu->addChild(new MenuSeparator);
		menu->addChild(createBoolPtrMenuItem("Ancla fija (canal 8 del 8GT siempre alto)", "", &m->nucleo.anclaFija));
		menu->addChild(createBoolPtrMenuItem("Límite fijo (compuertas a 20 Hz como máximo)", "", &m->nucleo.limiteFijo));
		menu->addChild(createIndexSubmenuItem("Lastre de la condición LASTRE", {"ligero", "medio", "fuerte"},
			[=]() { return m->lastre <= 200 ? 0 : m->lastre <= 400 ? 1 : 2; },
			[=](int i) { m->lastre = i == 0 ? 200 : i == 1 ? 400 : 800; }));
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Lazos: TESTIGO → salida libre → entrada libre → RETORNO"));
		menu->addChild(createMenuLabel("y ESX-8CV salida 8 → entrada libre → RET. EXP"));
		menu->addChild(createMenuLabel("Carriles: Merge con lo que iba al codificador → carril → Split"));
	}
};

Model* modelVigia = createModel<Vigia, VigiaWidget>("Vigia");
