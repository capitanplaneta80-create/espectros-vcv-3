// VIGÍA — monitor y diagnóstico de la interfaz DC y sus expansiones · ESPECTROS para VCV Rack
// Ph.D. Mauricio Vásquez Arias
// Profesor titular – Investigador asociado
// Escuela de Artes y Humanidades, Universidad EAFIT
//
// Un testigo de 3001 Hz sale por TESTIGO hacia una salida libre de la interfaz y vuelve por RETORNO
// (cable de lazo). VIGÍA vigila cortes, caídas de nivel, saltos de muestras, clics y deriva de reloj, y
// anota cada falla con la carga que tenían en ese instante los cuatro carriles que pasan a través de
// él (ES-5 propio, ESX-8GT, ESX-8CV, salidas DC) y el motor de audio. PRUEBA recorre las 15
// combinaciones de carriles a 4, 16 y 64 Hz y muestra en una tabla cuáles hacen fallar el sistema.
// Adaptador delgado: voltajes → nucleos/vigia/Nucleo.hpp.
#include "plugin.hpp"
#include "vigia/Nucleo.hpp"
#include <osdialog.h>
#include <atomic>
#include <fstream>
#include <ctime>

using namespace vigia;

static const char* NOMBRE_CARRIL[NC] = {"ES-5", "8GT", "8CV", "DC"};
static const char* NOMBRE_TIPO[N_TIPOS] = {"", "CORTE", "CAÍDA", "SALTO", "CLIC", "MOTOR"};

struct Vigia : Module {
	enum ParamId { DURACION_PARAM, SENSIBILIDAD_PARAM, NIVEL_PARAM, PRUEBA_PARAM, BORRAR_PARAM, PARAMS_LEN };
	enum InputId { ENUMS(CARRIL_INPUTS, NC), RETORNO_INPUT, INPUTS_LEN };
	enum OutputId { ENUMS(CARRIL_OUTPUTS, NC), TESTIGO_OUTPUT, FALLA_OUTPUT, OUTPUTS_LEN };
	enum LightId { PRUEBA_LIGHT, BORRAR_LIGHT, ENGANCHE_LIGHT, FALLA_LIGHT, LIGHTS_LEN };

	Nucleo nucleo;
	dsp::BooleanTrigger botonPrueba, botonBorrar;
	dsp::PulseGenerator pulsoFalla;
	uint32_t eventosVistos = 0;
	float luzFalla = 0.f;
	std::atomic<float> motorUI{0.f};      // carga del motor, la escribe la interfaz
	float srActual = 0.f;

	Vigia() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		auto* p = configParam(DURACION_PARAM, 2.f, 20.f, 6.f, "Duración de cada prueba", " s");
		p->description = "45 pruebas (15 combinaciones × 3 velocidades) más 1,5 s de descanso entre ellas.";
		p = configParam(SENSIBILIDAD_PARAM, 0.f, 1.f, 0.5f, "Sensibilidad a los clics", "%", 0.f, 100.f);
		p->description = "Más alta detecta discontinuidades más pequeñas en el testigo.";
		p = configParam(NIVEL_PARAM, 1.f, 8.f, 5.f, "Nivel del testigo", " V");
		configButton(PRUEBA_PARAM, "Prueba combinada (otra vez: detener)");
		configButton(BORRAR_PARAM, "Borrar registro y volver a enganchar");
		for (int c = 0; c < NC; ++c) {
			configInput(CARRIL_INPUTS + c, string::f("Carril %s (polifónico): lo que iba a las entradas del codificador", NOMBRE_CARRIL[c]));
			configOutput(CARRIL_OUTPUTS + c, string::f("Carril %s (polifónico): hacia el codificador (Split)", NOMBRE_CARRIL[c]));
			configBypass(CARRIL_INPUTS + c, CARRIL_OUTPUTS + c);
		}
		configInput(RETORNO_INPUT, "Retorno del testigo (entrada de la interfaz con el cable de lazo)");
		configOutput(TESTIGO_OUTPUT, "Testigo 3001 Hz (hacia una salida libre de la interfaz)");
		configOutput(FALLA_OUTPUT, "Falla (10 ms a 10 V en cada evento)");
		nucleo.init(48000.f);
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override { nucleo.init(e.sampleRate); srActual = e.sampleRate; }
	void onReset(const ResetEvent& e) override { Module::onReset(e); nucleo.borrar(); nucleo.detenerPrueba(); }

	void process(const ProcessArgs& args) override {
		if (args.sampleRate != srActual) { nucleo.init(args.sampleRate); srActual = args.sampleRate; }
		nucleo.nivel = params[NIVEL_PARAM].getValue() / 10.f;
		nucleo.sensibilidad = params[SENSIBILIDAD_PARAM].getValue();
		nucleo.duracion = params[DURACION_PARAM].getValue();
		nucleo.motor = motorUI.load();

		if (botonPrueba.process(params[PRUEBA_PARAM].getValue() > 0.f)) {
			if (nucleo.enPrueba()) nucleo.detenerPrueba(); else nucleo.iniciarPrueba();
		}
		if (botonBorrar.process(params[BORRAR_PARAM].getValue() > 0.f)) { nucleo.borrar(); eventosVistos = 0; }

		const float ret = inputs[RETORNO_INPUT].isConnected() ? inputs[RETORNO_INPUT].getVoltage() / 10.f : 0.f;
		outputs[TESTIGO_OUTPUT].setVoltage(nucleo.process(ret) * 10.f);

		const bool prueba = nucleo.enPrueba();
		for (int c = 0; c < NC; ++c) {
			Input& in = inputs[CARRIL_INPUTS + c];
			Output& out = outputs[CARRIL_OUTPUTS + c];
			const int n = in.getChannels();
			if (prueba) {
				const float v = nucleo.generador(c) * 10.f;
				out.setChannels(8);
				for (int ch = 0; ch < 8; ++ch) { out.setVoltage(v, ch); nucleo.carril(c, ch, v / 10.f); }
			} else {
				out.setChannels(n);
				for (int ch = 0; ch < n; ++ch) { const float v = in.getVoltage(ch); out.setVoltage(v, ch); nucleo.carril(c, ch, v / 10.f); }
			}
		}

		if (nucleo.nEventos != eventosVistos) { eventosVistos = nucleo.nEventos; pulsoFalla.trigger(0.01f); luzFalla = 1.f; }
		outputs[FALLA_OUTPUT].setVoltage(pulsoFalla.process(args.sampleTime) ? 10.f : 0.f);
		luzFalla *= 0.9997f;
		lights[FALLA_LIGHT].setBrightness(luzFalla);
		lights[ENGANCHE_LIGHT].setBrightness(nucleo.enganchado ? 1.f : 0.f);
		lights[PRUEBA_LIGHT].setBrightness(prueba ? (nucleo.fase ? 1.f : 0.35f) : 0.f);
		lights[BORRAR_LIGHT].setBrightness(0.f);
	}

	// ---- textos compartidos por la pantalla y el informe
	static std::string combo(uint8_t m) {
		std::string s;
		for (int c = 0; c < NC; ++c) if (m & (1 << c)) { if (!s.empty()) s += "+"; s += NOMBRE_CARRIL[c]; }
		return s;
	}
	std::string veredictoTexto() const {
		int c; float f;
		switch (nucleo.veredicto(c, f)) {
			case Nucleo::V_SIN_DATOS: return "ESPERANDO EL TESTIGO";
			case Nucleo::V_SIN_RETORNO: return "SIN RETORNO: conecta TESTIGO→salida libre y entrada→RETORNO";
			case Nucleo::V_LIMPIO: return "LIMPIO: el lazo no ha fallado";
			case Nucleo::V_RELOJ: return string::f("RELOJ: deriva de %.0f ppm, ¿frecuencias de muestreo distintas?", nucleo.derivaPpm);
			case Nucleo::V_MOTOR: return string::f("MOTOR: %.0f%% de las fallas con el CPU al límite", f * 100.f);
			case Nucleo::V_CARGA: return string::f("CARGA: %.0f%% de las fallas con carriles activos, sobre todo %s", f * 100.f, NOMBRE_CARRIL[clamp(c, 0, NC - 1)]);
			default: return string::f("SISTEMA: %.0f%% de las fallas sin CPU ni carga (USB, driver, fuente)", f * 100.f);
		}
	}

	std::string informe() const {
		std::string s;
		char fecha[64]; std::time_t ahora = std::time(nullptr); std::strftime(fecha, sizeof(fecha), "%Y-%m-%d %H:%M:%S", std::localtime(&ahora));
		s += "VIGÍA · informe de diagnóstico · ESPECTROS\n";
		s += "Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado\n";
		s += "Escuela de Artes y Humanidades, Universidad EAFIT\n\n";
		s += string::f("Fecha: %s · frecuencia del motor: %.0f Hz\n", fecha, srActual);
		s += string::f("Testigo: %s · nivel %.0f%% · deriva %.1f ppm\n", nucleo.enganchado ? "enganchado" : "sin retorno", nucleo.amp * 100.f, nucleo.derivaPpm);
		s += string::f("Totales: cortes %u · caídas %u · saltos %u · clics %u · motor al límite %u\n",
			nucleo.total[EV_CORTE], nucleo.total[EV_CAIDA], nucleo.total[EV_SALTO], nucleo.total[EV_CLIC], nucleo.total[EV_MOTOR]);
		s += "Veredicto: " + veredictoTexto() + "\n\n";
		s += "PRUEBA COMBINADA (cortes/caídas/saltos/clics · nivel mínimo)\n";
		for (int k = 0; k < NCOMB; ++k) {
			s += string::f("  %-16s", combo(COMBOS[k]).c_str());
			for (int v = 0; v < NVEL; ++v) {
				const Resultado& R = nucleo.res[k * NVEL + v];
				if (!R.hecha) s += string::f(" | %2g Hz   —          ", VELOCIDADES[v]);
				else s += string::f(" | %2g Hz %u/%u/%u/%u %3.0f%%", VELOCIDADES[v], R.n[EV_CORTE], R.n[EV_CAIDA], R.n[EV_SALTO], R.n[EV_CLIC], R.nivelMin * 100.f);
			}
			s += "\n";
		}
		s += "\nEVENTOS (los más recientes al final)\n";
		const uint32_t n = std::min<uint32_t>(nucleo.nEventos, NEV);
		for (uint32_t j = 0; j < n; ++j) {
			const Evento& E = nucleo.ev[(nucleo.nEventos - n + j) % NEV];
			s += string::f("  %8.2f s  %-6s", E.t, NOMBRE_TIPO[E.tipo]);
			if (E.dur > 0.f) s += string::f(" %5.0f ms", E.dur * 1000.f); else s += "         ";
			s += string::f("  nivel %3.0f%%  CPU %3.0f%%", E.nivel * 100.f, E.motor * 100.f);
			for (int c = 0; c < NC; ++c) s += string::f("  %s %4.0f/s (%u)", NOMBRE_CARRIL[c], E.tasa[c], E.canales[c]);
			if (E.prueba != 255) s += string::f("  [prueba %s a %g Hz]", combo(COMBOS[E.prueba / NVEL]).c_str(), VELOCIDADES[E.prueba % NVEL]);
			s += "\n";
		}
		return s;
	}
};

// ============================================================ estética
static const NVGcolor V_C = nvgRGB(0x2e, 0xe6, 0xff);
static const NVGcolor V_M = nvgRGB(0xff, 0x3d, 0xc8);
static const NVGcolor V_H = nvgRGB(0xff, 0xb4, 0x2e);
static const NVGcolor V_V = nvgRGB(0x7c, 0xff, 0x4a);
static const NVGcolor V_R = nvgRGB(0xff, 0x40, 0x40);
static const NVGcolor V_TXT = nvgRGB(0xd8, 0xe2, 0xea);
static const NVGcolor V_DIM = nvgRGB(0x7d, 0x8a, 0x96);
static const NVGcolor COLOR_TIPO[N_TIPOS] = {V_DIM, V_R, V_H, V_M, V_C, nvgRGB(0xff, 0xff, 0xff)};
static const NVGcolor COLOR_CARRIL[NC] = {V_V, V_C, V_H, V_M};

static std::shared_ptr<window::Font> fuenteVigia() { return APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf")); }

struct PantallaVigia : TransparentWidget {
	Vigia* module = nullptr;

	void draw(const DrawArgs& args) override {
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 3.f);
		nvgFillColor(args.vg, nvgRGB(0x04, 0x05, 0x07));
		nvgFill(args.vg);
		if (!module) dibujar(args, nullptr);
	}
	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer == 1 && module) dibujar(args, &module->nucleo);
		Widget::drawLayer(args, layer);
	}
	void texto(NVGcontext* vg, float x, float y, float tam, NVGcolor c, int alin, const std::string& t) {
		nvgFontSize(vg, tam);
		nvgFillColor(vg, c);
		nvgTextAlign(vg, (alin < 0 ? NVG_ALIGN_LEFT : alin > 0 ? NVG_ALIGN_RIGHT : NVG_ALIGN_CENTER) | NVG_ALIGN_MIDDLE);
		nvgText(vg, x, y, t.c_str(), nullptr);
	}
	void rect(NVGcontext* vg, float x, float y, float w, float h, NVGcolor c) {
		nvgBeginPath(vg); nvgRect(vg, x, y, w, h); nvgFillColor(vg, c); nvgFill(vg);
	}

	void dibujar(const DrawArgs& args, const Nucleo* n) {
		NVGcontext* vg = args.vg;
		const float W = box.size.x, H = box.size.y;
		nvgSave(vg);
		nvgScissor(vg, 0, 0, W, H);
		std::shared_ptr<window::Font> f = fuenteVigia();
		if (f && f->handle >= 0) nvgFontFaceId(vg, f->handle);

		// ---------------- testigo (arriba a la izquierda)
		const float gx = 6.f, gy = 14.f, gw = W * 0.58f, gh = H * 0.30f;
		texto(vg, gx, 7.f, 8.f, V_DIM, -1, "TESTIGO · amplitud que vuelve (12 s)");
		rect(vg, gx, gy, gw, gh, nvgRGBA(0x10, 0x14, 0x18, 255));
		const float y100 = gy + gh * 0.15f;
		nvgBeginPath(vg); nvgMoveTo(vg, gx, y100); nvgLineTo(vg, gx + gw, y100);
		nvgStrokeColor(vg, nvgRGBA(0x7c, 0xff, 0x4a, 60)); nvgStrokeWidth(vg, 0.6f); nvgStroke(vg);
		const float bw = gw / NHIST;
		for (int i = 0; i < NHIST; ++i) {
			float v; uint8_t marca = 0;
			if (n) { const uint32_t k = n->histPos + 1 + i; v = n->hist[k % NHIST]; marca = n->histMarca[k % NHIST]; }
			else v = 1.f - 0.6f * (i == 170) - 0.25f * (i > 200 && i < 206);
			v = clamp(v, 0.f, 1.2f);
			const float hh = gh * 0.85f * v;
			NVGcolor c = v > 0.85f ? V_V : v > 0.3f ? V_H : V_R;
			rect(vg, gx + i * bw, gy + gh - hh, std::max(bw - 0.2f, 0.5f), hh, nvgTransRGBAf(c, 0.75f));
			if (marca) {
				for (int t = N_TIPOS - 1; t > 0; --t) if (marca & (1 << t)) { rect(vg, gx + i * bw, gy, std::max(bw, 1.f), gh * 0.12f, COLOR_TIPO[t]); break; }
			}
		}

		// ---------------- estado (arriba a la derecha)
		const float sx = gx + gw + 8.f, sw = W - sx - 6.f;
		const bool eng = n ? n->enganchado : true;
		texto(vg, sx, 7.f, 9.f, eng ? V_V : V_R, -1, eng ? "ENGANCHADO" : "SIN RETORNO");
		const float motor = module ? module->motorUI.load() : 0.42f;
		texto(vg, sx, 17.f, 7.5f, V_TXT, -1, string::f("nivel %3.0f%%   deriva %+.1f ppm", (n ? n->amp : 1.f) * 100.f, n ? n->derivaPpm : 0.f));
		texto(vg, sx, 26.f, 7.5f, motor > 0.9f ? V_R : motor > 0.7f ? V_H : V_TXT, -1, string::f("CPU del motor %3.0f%%", motor * 100.f));
		static const char* CORTO[N_TIPOS] = {"", "COR", "CAÍ", "SAL", "CLI", "MOT"};
		for (int t = 1; t < N_TIPOS; ++t)
			texto(vg, sx + (t - 1) * sw / 5.f, 36.f, 7.f, COLOR_TIPO[t], -1, string::f("%s %u", CORTO[t], n ? n->total[t] : 0u));
		// carriles
		for (int c = 0; c < NC; ++c) {
			const float y = 46.f + c * 9.5f;
			const float r = n ? n->tasa[c] : 8.f * (c + 1);
			texto(vg, sx, y, 7.f, COLOR_CARRIL[c], -1, NOMBRE_CARRIL[c]);
			const float bx = sx + 22.f, bwid = sw - 22.f - 34.f;
			rect(vg, bx, y - 2.5f, bwid, 5.f, nvgRGBA(0x14, 0x18, 0x1c, 255));
			const float frac = clamp(std::log2(1.f + r) / std::log2(1.f + 2048.f), 0.f, 1.f);
			rect(vg, bx, y - 2.5f, bwid * frac, 5.f, nvgTransRGBAf(COLOR_CARRIL[c], 0.8f));
			texto(vg, sx + sw, y, 6.5f, V_DIM, 1, string::f("%.0f/s·%u", r, n ? n->canales[c] : 8u));
		}

		// ---------------- tabla de la prueba combinada (abajo)
		const float ty = gy + gh + 18.f;
		const float lx = 30.f, cw = (W - lx - 6.f) / NCOMB, ch = 9.f;
		const bool hayPrueba = n && n->enPrueba();
		std::string titulo = "PRUEBA COMBINADA";
		if (hayPrueba) titulo += string::f(" · %d/%d · %s a %g Hz · %s", n->prueba + 1, NPRUEBAS, Vigia::combo(COMBOS[n->prueba / NVEL]).c_str(), VELOCIDADES[n->prueba % NVEL], n->fase ? "activa" : "descanso");
		else if (n && n->terminada) titulo += " · terminada";
		else titulo += " · pulsa PRUEBA";
		texto(vg, 6.f, ty - 9.f, 7.5f, hayPrueba ? V_H : V_DIM, -1, titulo);
		for (int v = 0; v < NVEL; ++v) texto(vg, lx - 3.f, ty + v * ch + ch / 2, 6.5f, V_DIM, 1, string::f("%g Hz", VELOCIDADES[v]));
		for (int k = 0; k < NCOMB; ++k) {
			const float x = lx + k * cw;
			for (int v = 0; v < NVEL; ++v) {
				const int p = k * NVEL + v;
				NVGcolor c = nvgRGBA(0x18, 0x1c, 0x22, 255);
				if (n && n->res[p].hecha) {
					const Resultado& R = n->res[p];
					if (R.n[EV_CORTE] || R.nivelMin < 0.3f) c = V_R;
					else if (R.n[EV_CAIDA] || R.n[EV_SALTO]) c = V_H;
					else if (R.n[EV_CLIC]) c = nvgRGB(0xd0, 0xd0, 0x40);
					else c = nvgRGB(0x2a, 0x8a, 0x3a);
				} else if (!n && ((k == 8 && v > 0) || (k > 9 && v == 2))) c = V_R;
				else if (!n && k < 8) c = nvgRGB(0x2a, 0x8a, 0x3a);
				rect(vg, x + 0.6f, ty + v * ch + 0.6f, cw - 1.2f, ch - 1.2f, c);
				if (hayPrueba && n->prueba == p) {
					nvgBeginPath(vg); nvgRect(vg, x + 0.3f, ty + v * ch + 0.3f, cw - 0.6f, ch - 0.6f);
					nvgStrokeColor(vg, V_TXT); nvgStrokeWidth(vg, 1.f); nvgStroke(vg);
				}
			}
			// qué carriles entran en la combinación
			for (int c = 0; c < NC; ++c) {
				const bool on = COMBOS[k] & (1 << c);
				nvgBeginPath(vg);
				nvgCircle(vg, x + cw / 2, ty + NVEL * ch + 5.f + c * 5.5f, 1.6f);
				nvgFillColor(vg, on ? COLOR_CARRIL[c] : nvgRGBA(0x30, 0x34, 0x3a, 255));
				nvgFill(vg);
			}
		}
		for (int c = 0; c < NC; ++c) texto(vg, lx - 3.f, ty + NVEL * ch + 5.f + c * 5.5f, 5.5f, COLOR_CARRIL[c], 1, NOMBRE_CARRIL[c]);

		// ---------------- veredicto y último evento
		const float vy = H - 15.f;
		std::string ver = module ? module->veredictoTexto() : "CARGA: 80% de las fallas con carriles activos, sobre todo 8CV";
		texto(vg, 6.f, vy, 7.5f, V_TXT, -1, ver);
		if (n && n->nEventos) {
			const Evento& E = n->ev[(n->nEventos - 1) % NEV];
			std::string u = string::f("último: %s a %.1f s · CPU %.0f%%", NOMBRE_TIPO[E.tipo], E.t, E.motor * 100.f);
			for (int c = 0; c < NC; ++c) if (E.tasa[c] > 0.5f) u += string::f(" · %s %.0f/s", NOMBRE_CARRIL[c], E.tasa[c]);
			texto(vg, 6.f, vy + 8.f, 6.5f, COLOR_TIPO[E.tipo], -1, u);
		}
		nvgResetScissor(vg);
		nvgRestore(vg);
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

// ============================================================ panel (24 HP)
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
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(KV[0], 83.f)), module, V::DURACION_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(KV[1], 83.f)), module, V::SENSIBILIDAD_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(KV[2], 83.f)), module, V::NIVEL_PARAM));
		addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(KV[3], 83.f)), module, V::PRUEBA_PARAM, V::PRUEBA_LIGHT));
		addParam(createLightParamCentered<VCVLightBezel<WhiteLight>>(mm2px(Vec(KV[4], 83.f)), module, V::BORRAR_PARAM, V::BORRAR_LIGHT));
		addChild(createLightCentered<MediumLight<GreenLight>>(mm2px(Vec(KV[5], 83.f)), module, V::ENGANCHE_LIGHT));
		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(KV[6], 83.f)), module, V::FALLA_LIGHT));

		for (int c = 0; c < NC; ++c) {
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(KV[c], 101.f)), module, V::CARRIL_INPUTS + c));
			addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(KV[c], 116.6f)), module, V::CARRIL_OUTPUTS + c));
		}
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(KV[5], 101.f)), module, V::RETORNO_INPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(KV[5], 116.6f)), module, V::TESTIGO_OUTPUT));
		addOutput(createOutputCentered<DarkPJ301MPort>(mm2px(Vec(KV[7], 116.6f)), module, V::FALLA_OUTPUT));

		RotulosVigia* r = new RotulosVigia;
		r->box.size = box.size;
		const float t = 6.6f, s = 6.2f;
		r->lista = {
			{4.f, 4.6f, 13.f, "VIGÍA", -1, 0},
			{118.f, 2.6f, 5.6f, "ESPECTROS · monitor y diagnóstico de la interfaz", 1, 5},
			{118.f, 5.0f, 4.4f, "Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado", 1, 1},
			{118.f, 7.2f, 4.4f, "Escuela de Artes y Humanidades · Universidad EAFIT", 1, 1},
			{KV[0], 76.f, t, "DURACIÓN", 0, 0}, {KV[1], 76.f, t, "SENSIBIL.", 0, 0}, {KV[2], 76.f, t, "NIVEL", 0, 0},
			{KV[3], 76.f, t, "PRUEBA", 0, 4}, {KV[4], 76.f, t, "BORRAR", 0, 0},
			{KV[5], 76.f, t, "ENGANCHE", 0, 5}, {KV[6], 76.f, t, "FALLA", 0, 6},
			{KV[0], 94.5f, s, "ES-5", 0, 5}, {KV[1], 94.5f, s, "8GT", 0, 2}, {KV[2], 94.5f, s, "8CV", 0, 4}, {KV[3], 94.5f, s, "DC", 0, 3},
			{KV[5], 94.5f, s, "RETORNO", 0, 2},
			{KV[0] - 5.f, 108.6f, 5.0f, "arriba entran · abajo salen al codificador", -1, 1},
			{KV[5], 110.2f, s, "TESTIGO", 0, 2}, {KV[7], 110.2f, s, "FALLA", 0, 6},
			{KV[6], 101.f, 4.6f, "lazo:", 0, 1}, {KV[6], 104.f, 4.6f, "TESTIGO→sal.", 0, 1}, {KV[6], 107.f, 4.6f, "ent.→RETORNO", 0, 1},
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
		menu->addChild(createMenuLabel(m->veredictoTexto()));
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
		menu->addChild(createMenuLabel("Conexión: cada carril recibe un Merge con lo que iba al codificador"));
		menu->addChild(createMenuLabel("y su salida va a un Split hacia el codificador (ES-5, 8GT, 8CV) o al Audio."));
	}
};

Model* modelVigia = createModel<Vigia, VigiaWidget>("Vigia");
