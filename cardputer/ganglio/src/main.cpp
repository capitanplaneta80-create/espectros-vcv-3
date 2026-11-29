// =============================================================================
//  GANGLIO 3.0 para M5Stack Cardputer ADV
//  · pantalla TERM512 (ILI9341 2,8", 320×240): espacio de visualización
//  · pantalla nativa (240×135): espacio de control, con letra grande
//  · Unit MIDI SAM2695 (Grove): el canto sale como notas microtonales; entra MIDI
//
//  Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
//  Escuela de Artes y Humanidades, Universidad EAFIT
//
//  Adaptador delgado: el sonido y la red viven en nucleos/ganglio/Nucleo.hpp, el mismo núcleo del módulo de VCV
//  Rack (versión 2.3: canto, lectura, sentidos y plasticidad). Aquí solo hay teclas, pantallas y MIDI.
// =============================================================================
#include <M5Cardputer.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include "Term512.hpp"
#include "SalidaParlante.hpp"
#include "Interfaz.hpp"
#include "Dibujo.hpp"

using namespace gcard;

// ----------------------------------------------------------------------------- constantes
static const uint32_t SR = 32000;            // frecuencia de muestreo del núcleo
static const int BLOQUE_AUDIO = 256;         // muestras por búfer del parlante (8 ms)
static const int N_BUF = 3;
static const uint32_t BAUD_MIDI = 31250;


// ----------------------------------------------------------------------------- estado global
static ganglio::Nucleo nucleo;
static Ajustes ajustes;
static Estado estado;
static Preferences prefs;
static SalidaParlante parlante;   // volumen digital + limitador: el parlante del Cardputer queda en ganancia 1

// TERM512
static Term512 term;
static Lienzo lienzoExt(&term.dispositivo);
static bool extLista = false;
// pantalla nativa
static Lienzo lienzoCtl(&M5Cardputer.Display);

// MIDI
static HardwareSerial& uartMidi = Serial1;
static SalidaCanto salida;
static LectorMidi lector;
static SemaphoreHandle_t candadoMidi;

// órdenes de la interfaz al hilo de audio (los gestos cambian el estado de la red: solo el audio los aplica)
enum Orden : uint8_t { O_SACUDIR, O_MUTAR, O_NUEVA, O_FABRICA, O_LECTURA, O_OLVIDAR, O_NOTA_ON, O_NOTA_OFF, O_GUARDAR, O_PREPARAR_MIDI, O_PANICO };
struct Cmd { Orden o; float a, b; };
static QueueHandle_t ordenes;
static volatile bool guardarListo = false;
static float copiaRed[ganglio::Nucleo::TAM_RED], copiaHab[ganglio::Nucleo::TAM_MATRIZ], copiaLec[ganglio::Nucleo::TAM_MATRIZ];

static void ordenar(Orden o, float a = 0, float b = 0) { Cmd c{o, a, b}; xQueueSend(ordenes, &c, 0); }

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
}

static void iniciarUart() {
  const bool invertidos = ajustes.entero(P_MPINES) == 1;
  const int tx = invertidos ? 2 : 1, rx = invertidos ? 1 : 2;
  uartMidi.end();
  uartMidi.setTxBufferSize(1024);   // preparar 8 canales son 184 bytes: sin búfer bloquearía el audio ~60 ms
  uartMidi.setRxBufferSize(512);
  uartMidi.begin(BAUD_MIDI, SERIAL_8N1, rx, tx);
  gpio_pullup_en((gpio_num_t)rx);   // en modo SEPARATE la entrada queda al aire: sin esto entra ruido
  estado.pinesTX = tx; estado.pinesRX = rx;
}

// ----------------------------------------------------------------------------- hilo de audio (núcleo 0)
static void tareaAudio(void*) {
  static int16_t buf[N_BUF][BLOQUE_AUDIO];
  int cual = 0;
  Bytes b;
  for (;;) {
    // órdenes de la interfaz
    Cmd c;
    while (xQueueReceive(ordenes, &c, 0) == pdTRUE) {
      b.limpiar();
      switch (c.o) {
        case O_SACUDIR: nucleo.sacudir(1.f); break;
        case O_MUTAR: nucleo.mutar(0.6f); break;
        case O_NUEVA: nucleo.redNueva(); break;
        case O_FABRICA: nucleo.restaurar(); break;
        case O_LECTURA: nucleo.nuevaLectura(); break;
        case O_OLVIDAR: nucleo.olvidar(); break;
        case O_NOTA_ON: nucleo.notaOn(c.a, c.b); break;
        case O_NOTA_OFF: nucleo.notaOff(); break;
        case O_GUARDAR:
          nucleo.exportarRed(copiaRed); nucleo.exportarHabito(copiaHab); nucleo.exportarLectura(copiaLec);
          guardarListo = true; break;
        case O_PANICO: salida.panico(b); break;
        case O_PREPARAR_MIDI: salida.panico(b); enviar(b); b.limpiar(); configurarSalidaMidi(); salida.preparar(b); break;
      }
      enviar(b);
    }

    // un búfer
    const uint32_t t0 = micros();
    int16_t* out = buf[cual];
    for (int k = 0; k < BLOQUE_AUDIO; ++k) {
      float l, r; nucleo.process(l, r);
      out[k] = parlante(0.5f * (l + r));
    }
    const float uso = (micros() - t0) / (1e6f * BLOQUE_AUDIO / SR);
    estado.cpu += (uso - estado.cpu) * 0.05f;

    // el canto: a MIDI y a la pantalla
    ganglio::Evento ev;
    b.limpiar();
    const uint32_t ahora = millis();
    while (nucleo.sacarEvento(ev)) {
      if (ev.on) estado.notaOn(ev.neurona, ev.hz, ev.vel, ahora); else estado.notaOff(ev.neurona, ahora);
      salida.evento(ev, b);
      if (b.n > 200) { enviar(b); b.limpiar(); }
    }
    enviar(b);

    // al parlante: espera a que haya un lugar en su cola
    while (M5Cardputer.Speaker.isPlaying(0) >= 2) vTaskDelay(1);
    M5Cardputer.Speaker.playRaw(out, BLOQUE_AUDIO, SR, false, 1, 0, false);
    cual = (cual + 1) % N_BUF;
  }
}

// ----------------------------------------------------------------------------- persistencia (NVS)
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
static bool cargarCerebro() {
  if (prefs.getBytesLength("red") != sizeof copiaRed) return false;
  prefs.getBytes("red", copiaRed, sizeof copiaRed);
  prefs.getBytes("habito", copiaHab, sizeof copiaHab);
  prefs.getBytes("lectura", copiaLec, sizeof copiaLec);
  return true;
}

// ----------------------------------------------------------------------------- TERM512
static void iniciarTerm512() {
  term.iniciar(ajustes.entero(P_CTRL) == 1, ajustes.si(P_INV), VALOR_MHZ[ajustes.entero(P_MHZ) % 3]);
  lienzoExt.setColorDepth(8);
  extLista = lienzoExt.createSprite(VX, VY) != nullptr;
  if (extLista) { lienzoExt.createPalette(); prepararPaleta(lienzoExt); }
}

static void aplicarInversion() { if (extLista) term.invertir(ajustes.si(P_INV)); }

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

// efectos de un cambio que van más allá de copiar el valor al núcleo
static void alCambiar(Param p) {
  aplicar(ajustes, nucleo);
  switch (p) {
    case P_PARLANTE: parlante.silencio(!ajustes.si(P_PARLANTE)); break;
    case P_VOLUMEN: parlante.volumen(ajustes.v[P_VOLUMEN]); break;
    case P_LUZ: M5Cardputer.Display.setBrightness((uint8_t)(ajustes.entero(P_LUZ) * 25)); break;
    case P_INV: aplicarInversion(); break;
    case P_MSAL: case P_MCANAL: case P_MBEND: case P_MINSTR: ordenar(O_PREPARAR_MIDI); break;
    case P_MPINES: iniciarUart(); ordenar(O_PREPARAR_MIDI); break;
    case P_MENT: if (!ajustes.si(P_MENT)) ordenar(O_NOTA_OFF); break;
    default: break;
  }
  guardarAjustesEn = millis() + 2000;
}

static void accion(Param p) {
  if (p == P_MPRUEBA) {
    // un acorde de prueba en el canal base: Do–Mi–Sol, luego un cuarto de tono arriba
    Bytes b; const uint8_t c = (uint8_t)((ajustes.entero(P_MCANAL) - 1) & 15);
    b.p(0xC0 | c); b.p((uint8_t)ajustes.entero(P_MINSTR));
    b.p3(0xE0 | c, 0, 0x40);
    b.p3(0x90 | c, 60, 100); b.p3(0x90 | c, 64, 100); b.p3(0x90 | c, 67, 100);
    enviar(b); delay(700);
    b.limpiar(); { const int v = valorBend(50.f, ajustes.entero(P_MBEND)); b.p3(0xE0 | c, v & 127, v >> 7); } enviar(b); delay(700);
    b.limpiar(); b.p3(0x80 | c, 60, 0); b.p3(0x80 | c, 64, 0); b.p3(0x80 | c, 67, 0); b.p3(0xE0 | c, 0, 0x40); enviar(b);
    ordenar(O_PREPARAR_MIDI);
    char s[48]; snprintf(s, sizeof s, "acorde por TX G%d", estado.pinesTX); estado.avisar(s, 2500);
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

static void conmutar(Param p, const char* si, const char* no) {
  ajustes.v[p] = ajustes.si(p) ? 0.f : 1.f; alCambiar(p);
  estado.avisar(ajustes.si(p) ? si : no);
}

// teclas sueltas (minúsculas); las flechas se repiten aparte
static void tecla(char k, bool fn) {
  switch (k) {
    case 's': ordenar(O_SACUDIR); estado.avisar("SACUDIDA"); break;
    case 'm': ordenar(O_MUTAR); estado.avisar("MUTACIÓN"); break;
    case 'n': ordenar(O_NUEVA); estado.avisar("RED NUEVA"); break;
    case 'f': ordenar(O_FABRICA); estado.avisar("DE FÁBRICA"); break;
    case 'l': ordenar(O_LECTURA); estado.avisar("NUEVA LECTURA"); break;
    case 'o': ordenar(O_OLVIDAR); estado.avisar("OLVIDÓ EL HÁBITO"); break;
    case 'p': ordenar(O_PANICO); estado.avisar("PÁNICO MIDI"); break;
    case 'c': conmutar(P_CANTA, "CANTA", "NO CANTA"); break;
    case 'b': conmutar(P_BORDON, "BORDÓN SUENA", "BORDÓN CALLADO"); break;
    case 'e': conmutar(P_ESCUCHA, "ESCUCHA", "SORDO"); break;
    case ' ': conmutar(P_CONGELAR, "CONGELADO", "VIVO"); break;
    case 'v': ajustes.mover(P_VISTA, 1); alCambiar(P_VISTA); estado.avisar(NOMBRE_VISTA[ajustes.entero(P_VISTA)]); break;
    case 't': ajustes.mover(P_TEMP, fn ? -1 : 1); alCambiar(P_TEMP); estado.avisar(ganglio::TEMPERAMENTOS[ajustes.entero(P_TEMP)].nombre); break;
    case 'h': estado.ayuda = !estado.ayuda; break;
    case 'g': guardarListo = false; ordenar(O_GUARDAR); estado.avisar("GUARDANDO…"); break;
    case 'k':
      if (cargarCerebro()) { nucleo.importarRed(copiaRed); nucleo.importarHabito(copiaHab); nucleo.importarLectura(copiaLec); estado.avisar("CEREBRO CARGADO"); }
      else estado.avisar("NADA GUARDADO");
      break;
    default: break;
  }
}

// flechas del Cardputer: ; arriba · . abajo · , izquierda · / derecha (con o sin fn)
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

static uint8_t estimulando = 0;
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

  // estímulo: mientras se sostiene una cifra, su neurona recibe corriente
  uint8_t ahora = 0;
  for (char c : st.word) if (c >= '1' && c <= '8') ahora |= 1 << (c - '1');
  if (ahora != estimulando) {
    for (int i = 0; i < 8; ++i) nucleo.estimulo[i] = (ahora & (1 << i)) ? 3.f : 0.f;
    estimulando = ahora;
  }

  if (!kb.isChange() || !kb.isPressed()) return;
  if (st.tab) { elegirGrupo(estado.grupo + (fn ? -1 : 1)); estado.ayuda = false; return; }
  if (st.enter) { accion(elegido()); return; }
  for (char c : st.word) {
    if (c == ';' || c == '.' || c == ',' || c == '/' || (c >= '1' && c <= '8')) continue;
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    tecla(c, fn);
  }
}

// ----------------------------------------------------------------------------- MIDI de entrada
static int notaEntrante = -1;
static void leerMidi() {
  Mensaje m;
  while (uartMidi.available()) {
    const uint8_t byte = (uint8_t)uartMidi.read();
    if (!ajustes.si(P_MENT)) continue;
    if (!lector.byte(byte, m)) continue;
    const uint32_t t = millis();
    if (m.tipo == 0xF8) { estado.relojT = t; continue; }
    estado.midiEntT = t;
    switch (m.tipo) {
      case 0x90: {
        notaEntrante = m.d1;
        ordenar(O_NOTA_ON, 440.f * exp2f((m.d1 - 69) / 12.f), m.d2 / 127.f);
        char s[16]; nombreAltura(440.f * exp2f((m.d1 - 69) / 12.f), s, sizeof s);
        snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in %s", s);
        break;
      }
      case 0x80: if (m.d1 == notaEntrante) { ordenar(O_NOTA_OFF); notaEntrante = -1; } break;
      case 0xC0: ajustes.v[P_TEMP] = (float)(m.d1 & 7); alCambiar(P_TEMP); snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in PC %d", m.d1 + 1); break;
      case 0xB0:
        for (int k = 0; k < N_MAPA_CC; ++k) if (MAPA_CC[k].cc == m.d1) {
          ajustes.v[MAPA_CC[k].p] = ccAValor(MAPA_CC[k].p, m.d2); alCambiar(MAPA_CC[k].p);
          snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in CC%d %d", m.d1, m.d2);
        }
        if (m.d1 == 123) { ordenar(O_NOTA_OFF); notaEntrante = -1; }
        break;
      default: break;
    }
  }
}

// ----------------------------------------------------------------------------- arranque
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  prefs.begin("ganglio", false);
  cargarAjustes();
  const bool rescatada = rescatePantalla();
  if (rescatada) {
    ajustes.v[P_CTRL] = DEFS[P_CTRL].def; ajustes.v[P_INV] = DEFS[P_INV].def; ajustes.v[P_MHZ] = DEFS[P_MHZ].def;
  }
  ctrlArranque = ajustes.v[P_CTRL]; mhzArranque = ajustes.v[P_MHZ];
  if (rescatada) guardarAjustes();

  // pantalla nativa
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness((uint8_t)(ajustes.entero(P_LUZ) * 25));
  lienzoCtl.setColorDepth(16);
  lienzoCtl.createSprite(240, 135);

  // TERM512
  iniciarTerm512();
  if (extLista) {
    estado.prueba = true; estado.a = &ajustes; estado.n = &nucleo;
    dibujarVisual(lienzoExt, estado); lienzoExt.pushSprite(0, 0);   // barras de prueba al encender
  }

  // núcleo
  aplicar(ajustes, nucleo);
  nucleo.init((float)SR);
  if (cargarCerebro()) { nucleo.importarRed(copiaRed); nucleo.importarHabito(copiaHab); nucleo.importarLectura(copiaLec); }
  estado.n = &nucleo; estado.a = &ajustes;

  // parlante
  auto sc = M5Cardputer.Speaker.config();
  sc.sample_rate = SR;
  sc.task_pinned_core = 0;
  M5Cardputer.Speaker.config(sc);
  M5Cardputer.Speaker.begin();
  M5Cardputer.Speaker.setVolume(VOLUMEN_UNIDAD);
  parlante.init((float)SR); parlante.volumen(ajustes.v[P_VOLUMEN]); parlante.silencio(!ajustes.si(P_PARLANTE));

  // MIDI
  candadoMidi = xSemaphoreCreateMutex();
  ordenes = xQueueCreate(32, sizeof(Cmd));
  iniciarUart();
  configurarSalidaMidi();
  { Bytes b; salida.preparar(b); enviar(b); }

  elegirGrupo(G_RED);
  xTaskCreatePinnedToCore(tareaAudio, "audio", 6144, nullptr, 5, nullptr, 0);
  delay(900);
  estado.prueba = false;
  estado.avisar(rescatada ? "PANTALLA DE FÁBRICA" : "H: ayuda", 2500);
}

// ----------------------------------------------------------------------------- bucle: teclado, MIDI y pantallas
void loop() {
  static uint32_t tExt = 0, tCtl = 0;
  estado.ahora = millis();
  leerTeclado();
  leerMidi();

  if (guardarListo) {
    guardarListo = false;
    prefs.putBytes("red", copiaRed, sizeof copiaRed);
    prefs.putBytes("habito", copiaHab, sizeof copiaHab);
    prefs.putBytes("lectura", copiaLec, sizeof copiaLec);
    estado.avisar("CEREBRO GUARDADO");
  }
  if (guardarAjustesEn && estado.ahora > guardarAjustesEn) { guardarAjustes(); guardarAjustesEn = 0; }

  // pantalla de control: ~25 cuadros por segundo
  if (estado.ahora - tCtl >= 40) {
    tCtl = estado.ahora;
    dibujarControl(lienzoCtl, estado);
    lienzoCtl.pushSprite(0, 0);
  }
  // TERM512: ~15 cuadros por segundo (a 20 MHz un cuadro completo tarda ~60 ms en viajar)
  if (extLista && estado.ahora - tExt >= 66) {
    tExt = estado.ahora;
    dibujarVisual(lienzoExt, estado);
    lienzoExt.pushSprite(0, 0);
  }
  delay(1);
}
