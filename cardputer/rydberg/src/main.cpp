// =============================================================================
//  RYDBERG para M5Stack Cardputer ADV — el átomo de hidrógeno como instrumento espectral
//  · pantalla TERM512 (320×240): espacio de visualización (ÁTOMO, ESPECTRO, CANTO)
//  · pantalla nativa (240×135): espacio de control, con letra grande
//  · Unit MIDI SAM2695 (Grove): cada fotón sale como nota con su pitch bend; entra MIDI
//
//  Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
//  Escuela de Artes y Humanidades, Universidad EAFIT
//
//  Adaptador delgado: el sonido y la física viven en nucleos/rydberg/Nucleo.hpp, el mismo núcleo del módulo de
//  VCV Rack. Aquí solo hay teclas, pantallas y MIDI.
// =============================================================================
#include <M5Cardputer.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include "Term512.hpp"
#include "SalidaParlante.hpp"
#include "Interfaz.hpp"
#include "Dibujo.hpp"

using namespace rcard;

static const uint32_t SR = 32000;
static const int BLOQUE_AUDIO = 256;
static const int N_BUF = 3;
static const uint32_t BAUD_MIDI = 31250;

static rydberg::Nucleo nucleo;
static Ajustes ajustes;
static Estado estado;
static Preferences prefs;
static SalidaParlante parlante;   // volumen digital + limitador: el parlante del Cardputer queda en ganancia 1

static Term512 term;
static Lienzo lienzoExt(&term.dispositivo);
static bool extLista = false;
static Lienzo lienzoCtl(&M5Cardputer.Display);

static HardwareSerial& uartMidi = Serial1;
static SalidaFotones salida;
static LectorMidi lector;
static SemaphoreHandle_t candadoMidi;

// órdenes de la interfaz al hilo de audio (lo que toca el estado de los átomos solo lo hace el audio)
enum Orden : uint8_t { O_EXCITAR, O_OLVIDAR, O_PREPARAR_MIDI, O_PANICO };
struct Cmd { Orden o; };
static QueueHandle_t ordenes;
static void ordenar(Orden o) { Cmd c{o}; xQueueSend(ordenes, &c, 0); }

// ----------------------------------------------------------------------------- MIDI de bajo nivel
static void enviar(const Bytes& b) {
  if (!b.n) return;
  xSemaphoreTake(candadoMidi, portMAX_DELAY);
  uartMidi.write(b.b, b.n);
  xSemaphoreGive(candadoMidi);
  estado.midiSalT = millis();
}

static void configurarSalidaMidi() {
  salida.modo = ajustes.entero(P_MSAL);
  salida.base = ajustes.entero(P_MCANAL);
  salida.rango = ajustes.entero(P_MBEND);
  salida.programa = ajustes.entero(P_MINSTR);
  salida.duracion = ajustes.v[P_MDUR];
}

static void iniciarUart() {
  const bool invertidos = ajustes.entero(P_MPINES) == 1;
  const int tx = invertidos ? 2 : 1, rx = invertidos ? 1 : 2;
  uartMidi.end();
  uartMidi.setTxBufferSize(1024);   // preparar 8 canales son 184 bytes: sin búfer bloquearía el audio
  uartMidi.setRxBufferSize(512);
  uartMidi.begin(BAUD_MIDI, SERIAL_8N1, rx, tx);
  gpio_pullup_en((gpio_num_t)rx);   // en modo SEPARATE la entrada queda al aire
  estado.pinesTX = tx; estado.pinesRX = rx;
}

// ----------------------------------------------------------------------------- hilo de audio (núcleo 0)
static void tareaAudio(void*) {
  static int16_t buf[N_BUF][BLOQUE_AUDIO];
  int cual = 0;
  uint32_t visto = 0;
  Bytes b;
  for (;;) {
    Cmd c;
    while (xQueueReceive(ordenes, &c, 0) == pdTRUE) {
      b.limpiar();
      switch (c.o) {
        case O_EXCITAR: nucleo.excitar(); break;
        case O_OLVIDAR: memset(nucleo.intensidad, 0, sizeof nucleo.intensidad); break;
        case O_PANICO: salida.panico(b); break;
        case O_PREPARAR_MIDI: salida.panico(b); enviar(b); b.limpiar(); configurarSalidaMidi(); salida.preparar(b); break;
      }
      enviar(b);
    }

    const uint32_t t0 = micros();
    int16_t* out = buf[cual];
    for (int k = 0; k < BLOQUE_AUDIO; ++k) {
      float l, r; nucleo.process(l, r);
      out[k] = parlante(0.5f * (l + r));
    }
    const float uso = (micros() - t0) / (1e6f * BLOQUE_AUDIO / SR);
    estado.cpu += (uso - estado.cpu) * 0.05f;

    // los fotones nuevos (del anillo del núcleo): a MIDI y a la pantalla
    const uint32_t ahora = millis();
    const float t = ahora / 1000.f;
    uint32_t nuevos = nucleo.emitidos - visto;
    if (nuevos > (uint32_t)rydberg::NFOTON) nuevos = rydberg::NFOTON;
    b.limpiar();
    for (uint32_t j = nuevos; j >= 1; --j) {
      const rydberg::Foton& f = nucleo.fotones[(nucleo.fotonCabeza - (int)j + rydberg::NFOTON) % rydberg::NFOTON];
      const float hz = nucleo.lineaHz(f.hi, f.lo);
      estado.foton(f.hi, f.lo, f.atomo, hz, ahora);
      salida.foton(f.hi, f.lo, hz, t, b);
      if (b.n > 200) { enviar(b); b.limpiar(); }
    }
    visto = nucleo.emitidos;
    salida.tick(t, b);
    enviar(b);

    while (M5Cardputer.Speaker.isPlaying(0) >= 2) vTaskDelay(1);
    M5Cardputer.Speaker.playRaw(out, BLOQUE_AUDIO, SR, false, 1, 0, false);
    cual = (cual + 1) % N_BUF;
  }
}

// ----------------------------------------------------------------------------- persistencia
static uint32_t guardarAjustesEn = 0;
// CONTROLADOR y VELOCIDAD SPI solo se guardan con ENTER (y el Cardputer se reinicia): un toque accidental de las
// flechas ya no deja la TERM512 sin imagen en el próximo encendido
static float ctrlArranque = 0, mhzArranque = 0;
static void guardarAjustes() {
  float copia[N_PARAMS]; memcpy(copia, ajustes.v, sizeof copia);
  copia[P_CTRL] = ctrlArranque; copia[P_MHZ] = mhzArranque;
  prefs.putBytes("ajustes", copia, sizeof copia);
}
// rescate: con DEL oprimida al encender, la TERM512 vuelve a la configuración de fábrica
static bool rescatePantalla() {
  for (int i = 0; i < 10; ++i) { M5Cardputer.update(); delay(10); }
  return M5Cardputer.Keyboard.keysState().del;
}
static void aplicarPantallaYReiniciar() {
  ctrlArranque = ajustes.v[P_CTRL]; mhzArranque = ajustes.v[P_MHZ];
  guardarAjustes();
  delay(400);
  ESP.restart();
}
static void cargarAjustes() {
  ajustes.deFabrica();
  if (prefs.getBytesLength("ajustes") == sizeof ajustes.v) prefs.getBytes("ajustes", ajustes.v, sizeof ajustes.v);
  ajustes.sanear();
}

// ----------------------------------------------------------------------------- interfaz
static Param listaGrupo[N_PARAMS];
static int nGrupo = 0;
static void elegirGrupo(int g) {
  estado.grupo = (g % N_GRUPOS + N_GRUPOS) % N_GRUPOS;
  nGrupo = paramsDe((Grupo)estado.grupo, listaGrupo);
  if (estado.sel >= nGrupo) estado.sel = nGrupo - 1;
  if (estado.sel < 0) estado.sel = 0;
}
static Param elegido() { return listaGrupo[estado.sel]; }

static void alCambiar(Param p) {
  aplicar(ajustes, nucleo);
  switch (p) {
    case P_PARLANTE: parlante.silencio(!ajustes.si(P_PARLANTE)); break;
    case P_VOLUMEN: parlante.volumen(ajustes.v[P_VOLUMEN]); break;
    case P_LUZ: M5Cardputer.Display.setBrightness((uint8_t)(ajustes.entero(P_LUZ) * 25)); break;
    case P_INV: if (extLista) term.invertir(ajustes.si(P_INV)); break;
    case P_MSAL: case P_MCANAL: case P_MBEND: case P_MINSTR: case P_MDUR: ordenar(O_PREPARAR_MIDI); break;
    case P_MPINES: iniciarUart(); ordenar(O_PREPARAR_MIDI); break;
    default: break;
  }
  guardarAjustesEn = millis() + 2000;
}

static void accion(Param p) {
  if (p == P_MPRUEBA) {
    // la serie de Balmer (3→2, 4→2, 5→2, 6→2) por la Unit, con su afinación exacta
    const uint8_t c = (uint8_t)((ajustes.entero(P_MCANAL) - 1) & 15);
    Bytes b; prepararCanal(b, c, ajustes.entero(P_MBEND), ajustes.entero(P_MINSTR)); enviar(b);
    for (int hi = 3; hi <= 6; ++hi) {
      int nota; float cents; hzAMidi(nucleo.lineaHz(hi, 2), nota, cents);
      b.limpiar();
      const int v = valorBend(cents, ajustes.entero(P_MBEND));
      b.p3(0xE0 | c, v & 127, v >> 7); b.p3(0x90 | c, (uint8_t)nota, 100); enviar(b);
      delay(350);
      b.limpiar(); b.p3(0x80 | c, (uint8_t)nota, 0); enviar(b);
    }
    ordenar(O_PREPARAR_MIDI);
    char s[48]; snprintf(s, sizeof s, "Balmer por TX G%d", estado.pinesTX); estado.avisar(s, 2500);
  } else if (p == P_CTRL || p == P_MHZ) {
    if (fabsf(ajustes.v[P_CTRL] - ctrlArranque) < 0.5f && fabsf(ajustes.v[P_MHZ] - mhzArranque) < 0.5f) estado.avisar("ya está en uso");
    else { estado.avisar("REINICIANDO", 3000); aplicarPantallaYReiniciar(); }
  } else if (p == P_PRUEBA) {
    estado.prueba = !estado.prueba;
    estado.avisar(estado.prueba ? "barras en la TERM512" : "fin de la prueba");
  }
}

static void moverElegido(int dir, int mult) {
  const Param p = elegido();
  if (DEFS[p].tipo == T_ACCION) return;
  if (ajustes.mover(p, dir, mult)) alCambiar(p);
}

static void ponerModo(int m) {
  ajustes.v[P_MODO] = (float)m; alCambiar(P_MODO);
  estado.avisar(rydberg::NOMBRE_MODO[m]);
}

static void tecla(char k, bool fn) {
  switch (k) {
    case ' ': ordenar(O_EXCITAR); estado.avisar("ÁTOMOS EXCITADOS"); break;
    case '1': ponerModo(rydberg::CASCADA); break;
    case '2': ponerModo(rydberg::ESPECTRO); break;
    case '3': ponerModo(rydberg::ZEEMAN); break;
    case 'o': ordenar(O_OLVIDAR); estado.avisar("ESPECTRO OLVIDADO"); break;
    case 'f':
      ajustes.v[P_FINA] = ajustes.si(P_FINA) ? 0.f : 1.f; alCambiar(P_FINA);
      estado.avisar(ajustes.si(P_FINA) ? "DOBLETES" : "LÍNEAS SIMPLES"); break;
    case '=': case '+': case '-': case '_': {
      ajustes.mover(P_ATOMOS, (k == '-' || k == '_') ? -1 : 1); alCambiar(P_ATOMOS);
      char s[24]; snprintf(s, sizeof s, "%d ÁTOMOS", ajustes.entero(P_ATOMOS)); estado.avisar(s); break;
    }
    case 'v': ajustes.mover(P_VISTA, fn ? -1 : 1); alCambiar(P_VISTA); estado.avisar(NOMBRE_VISTA[ajustes.entero(P_VISTA)]); break;
    case 'p': ordenar(O_PANICO); estado.avisar("PÁNICO MIDI"); break;
    case 'h': estado.ayuda = !estado.ayuda; break;
    default: break;
  }
}

struct Repetidor { bool antes = false; uint32_t proximo = 0; int veces = 0; };
static Repetidor rep[4];
static bool repetir(int i, bool ahora) {
  Repetidor& r = rep[i];
  const uint32_t t = millis();
  bool dispara = false;
  if (ahora && !r.antes) { dispara = true; r.proximo = t + 380; r.veces = 0; }
  else if (ahora && t >= r.proximo) { dispara = true; ++r.veces; r.proximo = t + (r.veces > 8 ? 35 : 80); }
  r.antes = ahora;
  return dispara;
}

static void leerTeclado() {
  M5Cardputer.update();
  auto& kb = M5Cardputer.Keyboard;
  const auto st = kb.keysState();
  const bool fn = st.fn;
  const bool arriba = kb.isKeyPressed(';'), abajo = kb.isKeyPressed('.'), izq = kb.isKeyPressed(','), der = kb.isKeyPressed('/');
  const int mult = fn ? 5 : 1;
  if (!estado.ayuda) {
    if (repetir(0, arriba)) { if (estado.sel > 0) --estado.sel; }
    if (repetir(1, abajo)) { if (estado.sel < nGrupo - 1) ++estado.sel; }
    if (repetir(2, izq)) moverElegido(-1, mult * (rep[2].veces > 12 ? 4 : 1));
    if (repetir(3, der)) moverElegido(+1, mult * (rep[3].veces > 12 ? 4 : 1));
  }
  if (!kb.isChange() || !kb.isPressed()) return;
  if (st.tab) { elegirGrupo(estado.grupo + (fn ? -1 : 1)); estado.ayuda = false; return; }
  if (st.enter) { accion(elegido()); return; }
  for (char c : st.word) {
    if (c == ';' || c == '.' || c == ',' || c == '/') continue;
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    tecla(c, fn);
  }
}

// ----------------------------------------------------------------------------- MIDI de entrada
static void leerMidi() {
  Mensaje m;
  while (uartMidi.available()) {
    const uint8_t byte = (uint8_t)uartMidi.read();
    if (!ajustes.si(P_MENT)) continue;
    if (!lector.byte(byte, m)) continue;
    if (m.tipo == 0xF8) continue;
    estado.midiEntT = millis();
    switch (m.tipo) {
      case 0x90: {
        // la nota pasa a ser H-alfa (el espectro entero se transpone) y los átomos absorben
        ajustes.v[P_HALFA] = notaAHalfa(m.d1); alCambiar(P_HALFA);
        ordenar(O_EXCITAR);
        char s[16]; nombreAltura(halfaHz(ajustes.v[P_HALFA]), s, sizeof s);
        snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in %s", s);
        break;
      }
      case 0xC0:
        ponerModo(m.d1 % rydberg::N_MODOS);
        snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in PC %d", m.d1 + 1);
        break;
      case 0xB0:
        for (int k = 0; k < N_MAPA_CC; ++k) if (MAPA_CC[k].cc == m.d1) {
          ajustes.v[MAPA_CC[k].p] = ccAValor(MAPA_CC[k].p, m.d2); alCambiar(MAPA_CC[k].p);
          snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in CC%d %d", m.d1, m.d2);
        }
        break;
      default: break;
    }
  }
}

// ----------------------------------------------------------------------------- arranque
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  prefs.begin("rydberg", false);
  cargarAjustes();
  const bool rescatada = rescatePantalla();
  if (rescatada) {
    ajustes.v[P_CTRL] = DEFS[P_CTRL].def; ajustes.v[P_INV] = DEFS[P_INV].def; ajustes.v[P_MHZ] = DEFS[P_MHZ].def;
  }
  ctrlArranque = ajustes.v[P_CTRL]; mhzArranque = ajustes.v[P_MHZ];
  if (rescatada) guardarAjustes();

  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness((uint8_t)(ajustes.entero(P_LUZ) * 25));
  lienzoCtl.setColorDepth(16);
  lienzoCtl.createSprite(240, 135);

  term.iniciar(ajustes.entero(P_CTRL) == 1, ajustes.si(P_INV), VALOR_MHZ[ajustes.entero(P_MHZ) % 3]);
  lienzoExt.setColorDepth(8);
  extLista = lienzoExt.createSprite(VX, VY) != nullptr;
  if (extLista) {
    lienzoExt.createPalette(); prepararPaleta(lienzoExt);
    estado.prueba = true; estado.a = &ajustes; estado.n = &nucleo;
    dibujarVisual(lienzoExt, estado); lienzoExt.pushSprite(0, 0);
  }

  aplicar(ajustes, nucleo);
  nucleo.init((float)SR);
  estado.n = &nucleo; estado.a = &ajustes;

  auto sc = M5Cardputer.Speaker.config();
  sc.sample_rate = SR;
  sc.task_pinned_core = 0;
  M5Cardputer.Speaker.config(sc);
  M5Cardputer.Speaker.begin();
  M5Cardputer.Speaker.setVolume(VOLUMEN_UNIDAD);
  parlante.init((float)SR); parlante.volumen(ajustes.v[P_VOLUMEN]); parlante.silencio(!ajustes.si(P_PARLANTE));

  candadoMidi = xSemaphoreCreateMutex();
  ordenes = xQueueCreate(16, sizeof(Cmd));
  iniciarUart();
  configurarSalidaMidi();
  { Bytes b; salida.preparar(b); enviar(b); }

  elegirGrupo(G_ATOMO);
  xTaskCreatePinnedToCore(tareaAudio, "audio", 6144, nullptr, 5, nullptr, 0);
  delay(900);
  estado.prueba = false;
  estado.avisar(rescatada ? "PANTALLA DE FÁBRICA" : "H: ayuda", 2500);
}

void loop() {
  static uint32_t tExt = 0, tCtl = 0;
  estado.ahora = millis();
  leerTeclado();
  leerMidi();
  if (guardarAjustesEn && estado.ahora > guardarAjustesEn) { guardarAjustes(); guardarAjustesEn = 0; }
  if (estado.ahora - tCtl >= 40) { tCtl = estado.ahora; dibujarControl(lienzoCtl, estado); lienzoCtl.pushSprite(0, 0); }
  if (extLista && estado.ahora - tExt >= 66) { tExt = estado.ahora; dibujarVisual(lienzoExt, estado); lienzoExt.pushSprite(0, 0); }
  delay(1);
}
