// CORO — un coro de insectos microtonal para voces físicas · ESPECTROS para VCV Rack
// Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Ocho insectos cantan, cada uno con su ritmo. El ACOPLE los lleva del canto libre a la sincronía
// (Kuramoto); el NICHO los hace escuchar la mezcla y buscar una altura libre o callar; un golpe fuerte
// los asusta. Cada insecto tiene su V/OCT y su compuerta: pensados para tocar voces del modular.
// CALIBRAR escucha cada voz física (entrada AFINAR) y corrige sus V/OCT para que la microtonalidad
// llegue afinada. Adaptador delgado: perillas y voltajes → nucleos/coro/Nucleo.hpp.
#include "plugin.hpp"
#include "coro/Nucleo.hpp"
#include "comun/Scala.hpp"
#include <osdialog.h>
#include <atomic>
#include <fstream>
#include <sstream>

using namespace coro;

static const int AFIN_SCALA_CORO = N_AFINACIONES;

struct Coro : Module {
	enum ParamId {
		TEMPO_PARAM, ACOPLE_PARAM, DISPERSION_PARAM, DENSIDAD_PARAM, NICHO_PARAM, REGISTRO_PARAM,
		BASE_PARAM, AFIN_PARAM, DURACION_PARAM, VOCES_PARAM, NIVEL_PARAM, SUSTO_PARAM,
		SACUDIR_PARAM, CALIBRAR_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		VOCT_INPUT, TEMPO_INPUT, ACOPLE_INPUT, DISPERSION_INPUT, DENSIDAD_INPUT, NICHO_INPUT,
		RELOJ_INPUT, SACUDIR_INPUT, OIDO_INPUT, AFINAR_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		ENUMS(VOCT_OUTPUTS, NI), ENUMS(GATE_OUTPUTS, NI),
		ORDEN_OUTPUT, PULSO_OUTPUT, L_OUTPUT, R_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId { SACUDIR_LIGHT, CALIBRAR_LIGHT, PULSO_LIGHT, LIGHTS_LEN };

	Nucleo nucleo;
	dsp::ClockDivider control;
	dsp::SchmittTrigger trigReloj, trigSacudir;
	dsp::BooleanTrigger botonSacudir, botonCalibrar;
	dsp::PulseGenerator luzSacudir, pulsoCoro;
	uint32_t pulsosVistos = 0;
	int afinCargada = -1;
	float voltVoz[NI] = {};

	struct Escala { std::string descripcion; std::vector<float> cents; float periodo = 1200.f; };
	Escala scala, scalaPendiente;
	std::atomic<bool> scalaNueva{false};
	// pedidos desde el menú (hilo de la interfaz): los atiende el hilo de audio
	std::atomic<uint32_t> pedidoCalibrar{0}, pedidoBorrar{0};

	Coro() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		auto* p = configParam(TEMPO_PARAM, std::log2(0.1f), std::log2(8.f), std::log2(1.2f), "Tempo · cantos por segundo", " /s", 2.f);
		p->description = "Ritmo medio de canto. Si RELOJ recibe pulsos, el coro sigue al reloj.";
		p = configParam(ACOPLE_PARAM, 0.f, 1.f, 0.25f, "Acople", "%", 0.f, 100.f);
		p->description = "0: cada insecto canta a su tiempo · 100 %: se atraen hasta cantar juntos (Kuramoto).";
		p = configParam(DISPERSION_PARAM, 0.f, 1.f, 0.4f, "Dispersión de los ritmos propios", "%", 0.f, 100.f);
		p = configParam(DENSIDAD_PARAM, 0.f, 1.f, 0.75f, "Densidad · probabilidad de cantar en cada ciclo", "%", 0.f, 100.f);
		p = configParam(NICHO_PARAM, 0.f, 1.f, 0.5f, "Nicho acústico", "%", 0.f, 100.f);
		p->description = "Cuánto escuchan: con más nicho buscan una altura libre del espectro, o callan y esperan su turno.";
		p = configParam(REGISTRO_PARAM, 0.25f, 4.f, 2.f, "Registro · octavas que abarca el coro", " oct");
		p = configParam(BASE_PARAM, std::log2(27.5f), std::log2(880.f), std::log2(110.f), "Base · el insecto más grave y raíz de la afinación", " Hz", 2.f);
		std::vector<std::string> nombres;
		for (int i = 0; i < N_AFINACIONES; ++i) nombres.push_back(std::string(AFINACIONES[i].nombre) + " · " + AFINACIONES[i].grupo);
		nombres[0] = "Nativa · la serie armónica de BASE";
		nombres.push_back("Archivo Scala (cárgalo con clic derecho)");
		auto* sq = configSwitch(AFIN_PARAM, 0.f, (float)N_AFINACIONES, 0.f, "Afinación", nombres);
		sq->snapEnabled = true;
		configParam(DURACION_PARAM, 0.05f, 0.9f, 0.35f, "Duración · compuerta como fracción del ciclo", "%", 0.f, 100.f);
		p = configParam(VOCES_PARAM, 1.f, (float)NI, (float)NI, "Voces activas");
		p->snapEnabled = true;
		configParam(NIVEL_PARAM, 0.f, 1.5f, 0.8f, "Nivel de la estridulación interna", "%", 0.f, 100.f);
		configSwitch(SUSTO_PARAM, 0.f, 1.f, 1.f, "Susto", {"No: el coro no se asusta", "Sí: un golpe fuerte lo calla y vuelve casi al unísono"});
		configButton(SACUDIR_PARAM, "Sacudir: fases al azar");
		configButton(CALIBRAR_PARAM, "Calibrar las voces físicas (otra vez: detener)");

		configInput(VOCT_INPUT, "V/OCT · transpone todo el coro");
		configInput(TEMPO_INPUT, "Tempo · 1 V por duplicación");
		configInput(ACOPLE_INPUT, "Acople · 10 V = +100 %");
		configInput(DISPERSION_INPUT, "Dispersión · 10 V = +100 %");
		configInput(DENSIDAD_INPUT, "Densidad · 10 V = +100 %");
		configInput(NICHO_INPUT, "Nicho · 10 V = +100 %");
		configInput(RELOJ_INPUT, "Reloj externo · el tempo sigue sus pulsos");
		configInput(SACUDIR_INPUT, "Sacudir (disparo)");
		configInput(OIDO_INPUT, "Oído · la mezcla que escucha el coro (audio)");
		configInput(AFINAR_INPUT, "Afinar · la voz física que se calibra (audio seco)");
		for (int i = 0; i < NI; ++i) {
			configOutput(VOCT_OUTPUTS + i, string::f("Insecto %d · V/OCT (corregido si la voz está calibrada)", i + 1));
			configOutput(GATE_OUTPUTS + i, string::f("Insecto %d · compuerta", i + 1));
		}
		configOutput(ORDEN_OUTPUT, "Orden · sincronía del coro (0 V libre · 10 V al unísono)");
		configOutput(PULSO_OUTPUT, "Pulso del coro · disparo en cada vuelta de la fase media");
		configOutput(L_OUTPUT, "Izquierda · estridulación interna");
		configOutput(R_OUTPUT, "Derecha · estridulación interna");

		control.setDivision(16);
		nucleo.init(48000.f);
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override { reiniciarNucleo(e.sampleRate); }
	void onReset(const ResetEvent& e) override {
		Module::onReset(e);
		reiniciarNucleo(APP->engine->getSampleRate());
		for (int i = 0; i < NI; ++i) nucleo.cal.borrar(i);
	}
	// el núcleo se reinicia sin perder la calibración
	void reiniciarNucleo(float sr) {
		Calibrador c = nucleo.cal;
		c.abortar();
		nucleo.init(sr);
		nucleo.cal = c;
		afinCargada = -1;
		pulsosVistos = 0;
	}

	float entrada(int id, float escala) { return inputs[id].isConnected() ? inputs[id].getVoltage() * escala : 0.f; }

	void aplicarAfinacion(int k) {
		Afin& a = nucleo.afin;
		if (k < N_AFINACIONES) {
			const Afinacion& t = AFINACIONES[k];
			a.n = t.n; a.periodo = t.periodo;
			for (int i = 0; i < t.n; ++i) a.cents[i] = t.cents[i];
		} else {
			a.n = (int)std::min<size_t>(scala.cents.size(), 128); a.periodo = scala.periodo;
			for (int i = 0; i < a.n; ++i) a.cents[i] = scala.cents[i];
		}
		afinCargada = k;
	}

	uint32_t mascaraConectada() {
		uint32_t m = 0;
		for (int i = 0; i < NI; ++i) if (outputs[VOCT_OUTPUTS + i].isConnected()) m |= 1u << i;
		return m;
	}
	void calibrar(uint32_t mascara) {
		if (!inputs[AFINAR_INPUT].isConnected() || !mascara) return;
		nucleo.cal.iniciar(mascara);
	}

	void process(const ProcessArgs& args) override {
		if (scalaNueva.exchange(false)) { scala = scalaPendiente; afinCargada = -1; }
		if (uint32_t b = pedidoBorrar.exchange(0)) { for (int i = 0; i < NI; ++i) if (b & (1u << i)) nucleo.cal.borrar(i); }
		if (uint32_t c = pedidoCalibrar.exchange(0)) { if (!nucleo.cal.activo()) calibrar(c); }

		if (control.process()) {
			const float voct = entrada(VOCT_INPUT, 1.f);
			nucleo.tempoHz = clamp(std::pow(2.f, params[TEMPO_PARAM].getValue() + entrada(TEMPO_INPUT, 1.f)), 0.05f, 16.f);
			nucleo.acople = clamp(params[ACOPLE_PARAM].getValue() + entrada(ACOPLE_INPUT, 0.1f), 0.f, 1.f);
			nucleo.dispersion = clamp(params[DISPERSION_PARAM].getValue() + entrada(DISPERSION_INPUT, 0.1f), 0.f, 1.f);
			nucleo.densidad = clamp(params[DENSIDAD_PARAM].getValue() + entrada(DENSIDAD_INPUT, 0.1f), 0.f, 1.f);
			nucleo.nicho = clamp(params[NICHO_PARAM].getValue() + entrada(NICHO_INPUT, 0.1f), 0.f, 1.f);
			nucleo.registro = params[REGISTRO_PARAM].getValue();
			nucleo.baseHz = clamp(std::pow(2.f, params[BASE_PARAM].getValue() + voct), 8.f, 4000.f);
			nucleo.duracion = params[DURACION_PARAM].getValue();
			nucleo.voces = (int)std::round(params[VOCES_PARAM].getValue());
			nucleo.nivel = params[NIVEL_PARAM].getValue();
			nucleo.susto = params[SUSTO_PARAM].getValue() > 0.5f;
			const int k = clamp((int)std::round(params[AFIN_PARAM].getValue()), 0, AFIN_SCALA_CORO);
			if (k != afinCargada) aplicarAfinacion(k);
		}

		// gestos
		if (trigReloj.process(inputs[RELOJ_INPUT].getVoltage(), 0.1f, 1.f)) nucleo.reloj();
		if (botonSacudir.process(params[SACUDIR_PARAM].getValue() > 0.f) | trigSacudir.process(inputs[SACUDIR_INPUT].getVoltage(), 0.1f, 1.f)) {
			nucleo.sacudir();
			luzSacudir.trigger(0.12f);
		}
		if (botonCalibrar.process(params[CALIBRAR_PARAM].getValue() > 0.f)) {
			if (nucleo.cal.activo()) nucleo.cal.abortar();
			else calibrar(mascaraConectada());
		}

		float l, r;
		nucleo.process(inputs[OIDO_INPUT].getVoltage() * 0.2f, inputs[AFINAR_INPUT].getVoltage() * 0.2f, l, r);
		outputs[L_OUTPUT].setVoltage(l * 5.f);
		outputs[R_OUTPUT].setVoltage(r * 5.f);

		// voces: V/OCT corregido por la calibración y compuertas
		const Calibrador& cal = nucleo.cal;
		const bool calibrando = cal.activo();
		for (int i = 0; i < NI; ++i) {
			bool g;
			if (calibrando) {
				if (i == cal.voz) voltVoz[i] = cal.voltPrueba();
				g = i == cal.voz && cal.gatePrueba();
			} else {
				voltVoz[i] = clamp(cal.volts(i, nucleo.ins[i].nota), -10.f, 10.f);
				g = nucleo.gate(i);
			}
			outputs[VOCT_OUTPUTS + i].setVoltage(voltVoz[i]);
			outputs[GATE_OUTPUTS + i].setVoltage(g ? 10.f : 0.f);
		}

		outputs[ORDEN_OUTPUT].setVoltage(nucleo.orden * 10.f);
		if (nucleo.pulsos != pulsosVistos) { pulsosVistos = nucleo.pulsos; pulsoCoro.trigger(5e-3f); luzPulso = 1.f; }
		const float st = args.sampleTime;
		outputs[PULSO_OUTPUT].setVoltage(pulsoCoro.process(st) ? 10.f : 0.f);
		luzPulso *= 0.9995f;
		lights[PULSO_LIGHT].setBrightness(luzPulso);
		lights[SACUDIR_LIGHT].setBrightnessSmooth(luzSacudir.process(st) ? 1.f : 0.f, st);
		lights[CALIBRAR_LIGHT].setBrightness(calibrando ? 0.5f + 0.5f * (cal.gatePrueba() ? 1.f : 0.f) : 0.f);
	}
	float luzPulso = 0.f;

	// ---- Scala
	bool cargarScala(const std::string& ruta, std::string& error) {
		std::ifstream f(ruta, std::ios::binary);
		if (!f) { error = "no se pudo abrir el archivo"; return false; }
		std::stringstream ss; ss << f.rdbuf();
		ScalaArchivo sc;
		if (!scalaParse(ss.str(), sc)) { error = sc.error; return false; }
		scalaPendiente.descripcion = sc.descripcion.empty() ? system::getFilename(ruta) : sc.descripcion;
		scalaPendiente.cents = sc.cents;
		scalaPendiente.periodo = sc.periodo;
		scalaNueva = true;
		actualizarEtiquetaScala(scalaPendiente.descripcion);
		params[AFIN_PARAM].setValue((float)AFIN_SCALA_CORO);
		return true;
	}
	void actualizarEtiquetaScala(const std::string& d) {
		if (auto* sq = dynamic_cast<SwitchQuantity*>(paramQuantities[AFIN_PARAM])) sq->labels.back() = "Scala · " + d;
	}
	std::string nombreAfinacion() {
		const int k = clamp((int)std::round(params[AFIN_PARAM].getValue()), 0, AFIN_SCALA_CORO);
		if (k == 0) return "Nativa · serie armónica";
		if (k < N_AFINACIONES) return AFINACIONES[k].nombre;
		const std::string& d = scalaNueva ? scalaPendiente.descripcion : scala.descripcion;
		return d.empty() ? "Scala (sin archivo)" : "Scala · " + d;
	}

	// ---- la calibración y la escala viajan con el patch
	json_t* dataToJson() override {
		json_t* r = json_object();
		json_t* cj = json_array();
		for (int i = 0; i < NI; ++i) {
			json_t* v = json_object();
			json_object_set_new(v, "resultado", json_integer(nucleo.cal.resultado[i]));
			json_object_set_new(v, "a", json_real(nucleo.cal.a[i]));
			json_object_set_new(v, "b", json_real(nucleo.cal.b[i]));
			json_object_set_new(v, "errorCents", json_real(nucleo.cal.errorCents[i]));
			json_array_append_new(cj, v);
		}
		json_object_set_new(r, "calibracion", cj);
		const Escala& e = scalaNueva ? scalaPendiente : scala;
		if (!e.cents.empty()) {
			json_t* s = json_object();
			json_object_set_new(s, "descripcion", json_string(e.descripcion.c_str()));
			json_object_set_new(s, "periodo", json_real(e.periodo));
			json_t* c = json_array();
			for (float x : e.cents) json_array_append_new(c, json_real(x));
			json_object_set_new(s, "cents", c);
			json_object_set_new(r, "scala", s);
		}
		return r;
	}
	void dataFromJson(json_t* r) override {
		if (json_t* cj = json_object_get(r, "calibracion")) {
			size_t i; json_t* v;
			json_array_foreach(cj, i, v) {
				if (i >= (size_t)NI) break;
				Calibrador& c = nucleo.cal;
				if (json_t* x = json_object_get(v, "resultado")) c.resultado[i] = (int)json_integer_value(x);
				if (json_t* x = json_object_get(v, "a")) c.a[i] = (float)json_number_value(x);
				if (json_t* x = json_object_get(v, "b")) c.b[i] = (float)json_number_value(x);
				if (json_t* x = json_object_get(v, "errorCents")) c.errorCents[i] = (float)json_number_value(x);
				if (!(c.b[i] > 0.3f)) { c.b[i] = 1.f; c.resultado[i] = Calibrador::SIN_CALIBRAR; }
			}
		}
		if (json_t* s = json_object_get(r, "scala")) {
			Escala e;
			if (json_t* d = json_object_get(s, "descripcion")) e.descripcion = json_string_value(d);
			if (json_t* p = json_object_get(s, "periodo")) e.periodo = (float)json_number_value(p);
			if (json_t* c = json_object_get(s, "cents")) { size_t i; json_t* v; json_array_foreach(c, i, v) e.cents.push_back((float)json_number_value(v)); }
			if (!e.cents.empty() && e.periodo > 1.f) { scalaPendiente = e; scalaNueva = true; actualizarEtiquetaScala(e.descripcion); }
		}
	}
};

// ============================================================ estética
static const NVGcolor COL_C = nvgRGB(0x2e, 0xe6, 0xff);
static const NVGcolor COL_M = nvgRGB(0xff, 0x3d, 0xc8);
static const NVGcolor COL_H = nvgRGB(0xff, 0xb4, 0x2e);
static const NVGcolor COL_V = nvgRGB(0x7c, 0xff, 0x4a);
static const NVGcolor COL_TXT = nvgRGB(0xd8, 0xe2, 0xea);
static const NVGcolor COL_DIM = nvgRGB(0x7d, 0x8a, 0x96);

static std::shared_ptr<window::Font> fuenteCoro() { return APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf")); }

// un color por insecto: del verde del grillo al magenta
static NVGcolor colorInsecto(int i, float a = 1.f) {
	NVGcolor c = nvgHSLA(fmodf(0.27f + i * 0.105f, 1.f), 0.95f, 0.6f, 255);
	c.a = a;
	return c;
}

struct PantallaCoro : TransparentWidget {
	Coro* module = nullptr;
	float brillo[NI] = {};

	void draw(const DrawArgs& args) override {
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 3.f);
		nvgFillColor(args.vg, nvgRGB(0x04, 0x05, 0x07));
		nvgFill(args.vg);
		if (!module) dibujar(args, true);
	}
	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1 && module) dibujar(args, false);
		Widget::drawLayer(args, layer);
	}
	void linea(NVGcontext* vg, float x0, float y0, float x1, float y1, NVGcolor c, float w) {
		nvgBeginPath(vg); nvgMoveTo(vg, x0, y0); nvgLineTo(vg, x1, y1);
		nvgStrokeColor(vg, c); nvgStrokeWidth(vg, w); nvgStroke(vg);
	}

	void dibujar(const DrawArgs& args, bool previa) {
		NVGcontext* vg = args.vg;
		const float W = box.size.x, H = box.size.y;
		const Nucleo* n = previa ? nullptr : &module->nucleo;
		nvgSave(vg);
		nvgScissor(vg, 0, 0, W, H);
		nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
		const double ahora = system::getTime();
		const int na = n ? clamp(n->voces, 1, NI) : NI;

		// ---- el anillo: cada insecto en su fase; la flecha es el parámetro de orden
		const float cx = H * 0.5f + 2.f, cy = H * 0.5f, R = H * 0.40f;
		nvgBeginPath(vg); nvgCircle(vg, cx, cy, R);
		nvgStrokeColor(vg, nvgRGBA(0x2a, 0x36, 0x44, 200)); nvgStrokeWidth(vg, 0.6f); nvgStroke(vg);
		for (int i = 0; i < na; ++i) {
			const float fase = n ? n->ins[i].fase : (i * 0.13f + 0.05f * std::sin(ahora + i));
			const float ang = 2.f * M_PI * fase - M_PI / 2;
			const bool g = n ? n->gate(i) : (i % 3 == 0);
			brillo[i] = g ? 1.f : brillo[i] * 0.9f;
			const float rr = R * (0.72f + 0.28f * (n ? (float)i / NI : 0.5f));
			const float x = cx + rr * std::cos(ang), y = cy + rr * std::sin(ang);
			if (brillo[i] > 0.02f) {
				nvgBeginPath(vg); nvgCircle(vg, x, y, 2.f + 5.f * brillo[i]);
				nvgFillColor(vg, colorInsecto(i, 0.25f * brillo[i])); nvgFill(vg);
			}
			nvgBeginPath(vg); nvgCircle(vg, x, y, 1.6f);
			nvgFillColor(vg, colorInsecto(i, n && n->ins[i].callado >= 0 && n->ins[i].callado < 0.8f ? 0.35f : 1.f)); nvgFill(vg);
		}
		const float ord = n ? n->orden : 0.6f, psi = n ? n->faseMedia : 0.1f;
		const float pa = 2.f * M_PI * psi - M_PI / 2;
		linea(vg, cx, cy, cx + R * 0.7f * ord * std::cos(pa), cy + R * 0.7f * ord * std::sin(pa), COL_TXT, 1.1f);

		// ---- el espectro: lo que oye el coro (cian), lo que canta (magenta) y dónde cae cada insecto
		const float sx = H + 8.f, sw = W * 0.40f, sy = 9.f, sh = H - 20.f;
		const float bw = sw / NB;
		for (int b = 0; b < NB; ++b) {
			const float vo = n ? n->oido[b] : (b > 5 && b < 9 ? 0.6f : 0.08f);
			const float vc = n ? std::min(1.f, n->coro[b]) : 0.2f;
			NVGcolor c1 = COL_C; c1.a = 0.55f;
			nvgBeginPath(vg); nvgRect(vg, sx + b * bw + 0.4f, sy + sh * (1 - vo), bw - 0.8f, sh * vo); nvgFillColor(vg, c1); nvgFill(vg);
			NVGcolor c2 = COL_M; c2.a = 0.5f;
			nvgBeginPath(vg); nvgRect(vg, sx + b * bw + 0.4f, sy + sh + 1.5f, (bw - 0.8f) * vc, 1.6f); nvgFillColor(vg, c2); nvgFill(vg);
		}
		for (int i = 0; i < na; ++i) {
			const float hz = n ? n->ins[i].hz : 110.f * std::pow(2.f, i * 0.3f);
			const float pos = std::log2(hz / BANDA_LO) / std::log2(BANDA_HI / BANDA_LO);
			if (pos < 0 || pos > 1) continue;
			const float x = sx + pos * sw;
			linea(vg, x, sy, x, sy + sh, colorInsecto(i, 0.25f + 0.75f * brillo[i]), 0.8f + brillo[i]);
		}

		// ---- textos
		auto f = fuenteCoro();
		if (f && f->handle >= 0) {
			nvgGlobalCompositeOperation(vg, NVG_SOURCE_OVER);
			nvgFontFaceId(vg, f->handle);
			nvgFontSize(vg, 8.5f);
			char buf[128];
			const float tx = sx + sw + 8.f;
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
			const Calibrador* cal = n ? &n->cal : nullptr;
			if (cal && cal->activo()) {
				nvgFillColor(vg, COL_H);
				snprintf(buf, sizeof buf, "CALIBRANDO voz %d", cal->voz + 1);
				nvgText(vg, tx, 1.f, buf, nullptr);
				nvgFillColor(vg, COL_TXT);
				snprintf(buf, sizeof buf, "punto %d/4 · %.2f V", cal->punto + 1, cal->voltPrueba());
				nvgText(vg, tx, 12.f, buf, nullptr);
				snprintf(buf, sizeof buf, "oye %.1f Hz", n->det.confianza > 0.6f ? n->det.hz : 0.f);
				nvgText(vg, tx, 23.f, buf, nullptr);
			} else {
				nvgFillColor(vg, n && n->asustado ? COL_M : COL_V);
				nvgText(vg, tx, 1.f, n && n->asustado ? "¡SUSTO! silencio" : (module ? module->nombreAfinacion().c_str() : "Nativa · serie armónica"), nullptr);
				nvgFillColor(vg, COL_TXT);
				snprintf(buf, sizeof buf, "orden r %.2f", ord);
				nvgText(vg, tx, 12.f, buf, nullptr);
				snprintf(buf, sizeof buf, "%s %.2f /s", n && n->relojActivo() ? "reloj" : "tempo", n ? n->tempoEfectivo() : 1.2f);
				nvgText(vg, tx, 23.f, buf, nullptr);
			}
			// estado de la calibración: un punto por voz
			nvgFontSize(vg, 7.f);
			nvgFillColor(vg, COL_DIM);
			nvgText(vg, tx, 34.f, "voces", nullptr);
			for (int i = 0; i < NI; ++i) {
				const int res = cal ? cal->resultado[i] : (i < 3 ? 1 : 0);
				NVGcolor c = res == Calibrador::AFINADA ? COL_V : res == Calibrador::SIN_CALIBRAR ? COL_DIM : COL_M;
				nvgBeginPath(vg); nvgCircle(vg, tx + 26.f + i * 7.f, 37.5f, 2.2f);
				nvgFillColor(vg, c); nvgFill(vg);
			}
			nvgFontSize(vg, 7.f);
			nvgFillColor(vg, COL_DIM);
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM);
			snprintf(buf, sizeof buf, "40 Hz · oído / canto · 5 kHz");
			nvgText(vg, sx, H - 1.f, buf, nullptr);
		}
		nvgResetScissor(vg);
		nvgRestore(vg);
	}
};

// rótulos del panel (texto vivo)
struct RotuloCoro { float x, y, tam; const char* txt; int alin; int color; };
struct RotulosCoro : TransparentWidget {
	std::vector<RotuloCoro> lista;
	void draw(const DrawArgs& args) override {
		auto f = fuenteCoro();
		if (!f || f->handle < 0) return;
		nvgFontFaceId(args.vg, f->handle);
		for (const RotuloCoro& r : lista) {
			nvgFontSize(args.vg, r.tam);
			nvgTextAlign(args.vg, (r.alin < 0 ? NVG_ALIGN_LEFT : r.alin > 0 ? NVG_ALIGN_RIGHT : NVG_ALIGN_CENTER) | NVG_ALIGN_MIDDLE);
			const NVGcolor cs[] = {COL_TXT, COL_DIM, COL_C, COL_M, COL_H, COL_V};
			nvgFillColor(args.vg, cs[r.color]);
			const Vec p = mm2px(Vec(r.x, r.y));
			nvgText(args.vg, p.x, p.y, r.txt, nullptr);
		}
	}
};

// ============================================================ panel (24 HP)
static const float K6[6] = {11.f, 31.f, 51.f, 71.f, 91.f, 110.9f};
static const float K8[8] = {8.5f, 23.5f, 38.5f, 53.4f, 68.4f, 83.4f, 98.4f, 113.4f};

struct CoroWidget : ModuleWidget {
	CoroWidget(Coro* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Coro.svg")));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		PantallaCoro* p = new PantallaCoro;
		p->module = module;
		p->box.pos = mm2px(Vec(4.f, 9.5f));
		p->box.size = mm2px(Vec(113.92f, 32.f));
		addChild(p);

		typedef Coro C;
		// fila 1: el coro
		const int k1[6] = {C::TEMPO_PARAM, C::ACOPLE_PARAM, C::DISPERSION_PARAM, C::DENSIDAD_PARAM, C::NICHO_PARAM, C::REGISTRO_PARAM};
		for (int i = 0; i < 6; ++i) addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(K6[i], 51.f)), module, k1[i]));
		// fila 2: las alturas
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(K6[0], 66.5f)), module, C::BASE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(mm2px(Vec(K6[1], 66.5f)), module, C::AFIN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(K6[2], 66.5f)), module, C::DURACION_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(mm2px(Vec(K6[3], 66.5f)), module, C::VOCES_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(K6[4], 66.5f)), module, C::NIVEL_PARAM));
		addParam(createParamCentered<CKSS>(mm2px(Vec(K6[5], 66.5f)), module, C::SUSTO_PARAM));
		// fila 3: gestos, reloj, oídos y estéreo
		addParam(createLightParamCentered<VCVLightBezel<WhiteLight>>(mm2px(Vec(K8[0], 80.5f)), module, C::SACUDIR_PARAM, C::SACUDIR_LIGHT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(K8[1], 80.5f)), module, C::SACUDIR_INPUT));
		addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(K8[2], 80.5f)), module, C::CALIBRAR_PARAM, C::CALIBRAR_LIGHT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(K8[3], 80.5f)), module, C::RELOJ_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(K8[4], 80.5f)), module, C::OIDO_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(K8[5], 80.5f)), module, C::AFINAR_INPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(K8[6], 80.5f)), module, C::L_OUTPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(K8[7], 80.5f)), module, C::R_OUTPUT));
		// fila 4: entradas de control y salidas globales
		const int ci[6] = {C::VOCT_INPUT, C::TEMPO_INPUT, C::ACOPLE_INPUT, C::DISPERSION_INPUT, C::DENSIDAD_INPUT, C::NICHO_INPUT};
		for (int i = 0; i < 6; ++i) addInput(createInputCentered<PJ301MPort>(mm2px(Vec(K8[i], 91.8f)), module, ci[i]));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(K8[6], 91.8f)), module, C::ORDEN_OUTPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(K8[7], 91.8f)), module, C::PULSO_OUTPUT));
		addChild(createLightCentered<SmallLight<WhiteLight>>(mm2px(Vec(K8[7] + 5.2f, 88.4f)), module, C::PULSO_LIGHT));
		// filas 5 y 6: una columna por insecto
		for (int i = 0; i < NI; ++i) {
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(K8[i], 105.0f)), module, C::VOCT_OUTPUTS + i));
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(K8[i], 116.6f)), module, C::GATE_OUTPUTS + i));
		}

		RotulosCoro* r = new RotulosCoro;
		r->box.size = box.size;
		const float t = 7.2f, s = 6.4f;
		static const char* NUM[NI] = {"1", "2", "3", "4", "5", "6", "7", "8"};
		r->lista = {
			{4.f, 4.6f, 13.f, "CORO", -1, 0},
			{118.f, 2.6f, 5.6f, "ESPECTROS · un coro de insectos microtonal", 1, 5},
			{118.f, 5.0f, 4.4f, "Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado", 1, 1},
			{118.f, 7.2f, 4.4f, "Escuela de Artes y Humanidades · Universidad EAFIT", 1, 1},
			{K6[0], 44.6f, t, "TEMPO", 0, 0}, {K6[1], 44.6f, t, "ACOPLE", 0, 0}, {K6[2], 44.6f, t, "DISPERSIÓN", 0, 0},
			{K6[3], 44.6f, t, "DENSIDAD", 0, 0}, {K6[4], 44.6f, t, "NICHO", 0, 0}, {K6[5], 44.6f, t, "REGISTRO", 0, 0},
			{K6[0], 59.6f, t, "BASE", 0, 0}, {K6[1], 59.6f, t, "AFINACIÓN", 0, 5}, {K6[2], 59.6f, t, "DURACIÓN", 0, 0},
			{K6[3], 59.6f, t, "VOCES", 0, 0}, {K6[4], 59.6f, t, "NIVEL", 0, 0}, {K6[5], 59.6f, t, "SUSTO", 0, 3},
			{K6[5] + 4.f, 63.6f, 5.4f, "sí", -1, 1}, {K6[5] + 4.f, 69.6f, 5.4f, "no", -1, 1},
			{(K8[0] + K8[1]) / 2, 75.4f, s, "SACUDIR", 0, 0}, {K8[2], 75.4f, s, "CALIBRAR", 0, 4},
			{K8[3], 75.4f, s, "RELOJ", 0, 1}, {K8[4], 75.4f, s, "OÍDO", 0, 2}, {K8[5], 75.4f, s, "AFINAR", 0, 4},
			{K8[6], 75.4f, s, "IZQ", 0, 0}, {K8[7], 75.4f, s, "DER", 0, 0},
			{K8[0], 86.6f, s, "V/OCT", 0, 0}, {K8[1], 86.6f, s, "TEMPO", 0, 1}, {K8[2], 86.6f, s, "ACOPLE", 0, 1},
			{K8[3], 86.6f, s, "DISP", 0, 1}, {K8[4], 86.6f, s, "DENS", 0, 1}, {K8[5], 86.6f, s, "NICHO", 0, 1},
			{K8[6], 86.6f, s, "ORDEN", 0, 2}, {K8[7], 86.6f, s, "PULSO", 0, 2},
			{3.4f, 99.5f, 5.4f, "V/OCT", -1, 5}, {3.4f, 111.2f, 5.4f, "GATE", -1, 5},
		};
		for (int i = 0; i < NI; ++i) {
			r->lista.push_back({K8[i] + 4.4f, 100.2f, 5.8f, NUM[i], 0, 0});
		}
		addChild(r);
	}

	void appendContextMenu(Menu* menu) override {
		Coro* m = getModule<Coro>();
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Afinación: " + m->nombreAfinacion()));
		menu->addChild(createMenuItem("Cargar afinación Scala (.scl)…", "", [=]() {
			osdialog_filters* filtros = osdialog_filters_parse("Scala:scl");
			char* ruta = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, filtros);
			osdialog_filters_free(filtros);
			if (!ruta) return;
			std::string error;
			if (!m->cargarScala(ruta, error)) osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, ("No se pudo leer la afinación: " + error).c_str());
			std::free(ruta);
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Calibración de las voces físicas"));
		if (!m->inputs[Coro::AFINAR_INPUT].isConnected())
			menu->addChild(createMenuLabel("Conecta a AFINAR el audio seco de las voces para calibrar"));
		static const char* RES[] = {"sin calibrar", "afinada", "sin señal", "no sigue 1 V/oct"};
		for (int i = 0; i < NI; ++i) {
			const Calibrador& c = m->nucleo.cal;
			std::string txt;
			if (c.resultado[i] == Calibrador::AFINADA)
				txt = string::f("Voz %d · afinada · %.1f %% por voltio · error ±%.1f cents", i + 1, c.b[i] * 100.f, c.errorCents[i]);
			else txt = string::f("Voz %d · %s", i + 1, RES[clamp(c.resultado[i], 0, 3)]);
			menu->addChild(createSubmenuItem(txt, "", [=](Menu* sub) {
				sub->addChild(createMenuItem("Calibrar solo esta voz", "", [=]() { m->pedidoCalibrar = 1u << i; }));
				sub->addChild(createMenuItem("Borrar su calibración", "", [=]() { m->pedidoBorrar = 1u << i; }));
			}));
		}
		menu->addChild(createMenuItem("Borrar todas las calibraciones", "", [=]() { m->pedidoBorrar = 0xffu; }));
	}
};

Model* modelCoro = createModel<Coro, CoroWidget>("Coro");
