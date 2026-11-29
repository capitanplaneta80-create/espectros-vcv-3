// =============================================================================
//  MINKOWSKI para M5Stack Cardputer ADV — síntesis por la geometría del espaciotiempo
//  · pantalla TERM512 (320×240): espacio de visualización (CONOS, ANILLO, RELOJES)
//  · pantalla nativa (240×135): espacio de control, con letra grande
//  · Unit MIDI SAM2695 (Grove): cada tick que te llega sale como nota con su Doppler (pitch bend); entra MIDI
//
//  Ph.D. Mauricio Vásquez Arias · Profesor titular – Investigador asociado
//  Escuela de Artes y Humanidades, Universidad EAFIT
//
//  Adaptador delgado: la física y el sonido viven en nucleos/minkowski/Nucleo.hpp. Aquí solo hay teclas,
//  pantallas y MIDI.
// =============================================================================
#include <M5Cardputer.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include "Term512.hpp"
#include "SalidaParlante.hpp"
#include "Interfaz.hpp"
#include "Dibujo.hpp"

using namespace mcard;

static const uint32_t SR = 32000;
static const int BLOQUE_AUDIO = 256;
static const int N_BUF = 3;
static const uint32_t BAUD_MIDI = 31250;

static mink::Nucleo nucleo;
static Ajustes ajustes;
static Estado estado;
static Preferences prefs;
static SalidaParlante parlante;   // volumen digital + limitador: el parlante del Cardputer queda en ganancia 1

static Term512 term;
static Lienzo lienzoExt(&term.dispositivo);
static bool extLista = false;
static Lienzo lienzoCtl(&M5Cardputer.Display);

static HardwareSerial& uartMidi = Serial1;
static SalidaNotas salida;
static LectorMidi lector;
static SemaphoreHandle_t candadoMidi;

// órdenes de la interfaz al hilo de audio (los gestos tocan el estado del núcleo: solo el audio los aplica)
enum Orden : uint8_t { O_REINICIAR, O_TOCAR, O_PREPARAR_MIDI, O_PANICO };
struct Cmd { Orden o; float a, b; };
static QueueHandle_t ordenes;
static void ordenar(Orden o, float a = 0, float b = 0) { Cmd c{o, a, b}; xQueueSend(ordenes, &c, 0); }

// ----------------------------------------------------------------------------- MIDI de bajo nivel
static void enviar(const Bytes& b) {
  if (!b.n) return;
  xSemaphoreTake(candadoMidi, portMAX_DELAY);
  uartMidi.write(b.b, b.n);
  xSemaphoreGive(candadoMidi);
  estado.midiSalT = millis();
}

static void iniciarUart() {
  const bool invertidos = ajustes.entero(P_MPINES) == 1;
  int tx = 1, rx = 2;
  if (invertidos) { tx = 2; rx = 1; }
  uartMidi.end();
  uartMidi.setTxBufferSize(1024);
  uartMidi.setRxBufferSize(512);
  uartMidi.begin(BAUD_MIDI, SERIAL_8N1, rx, tx);
  gpio_pullup_en((gpio_num_t)rx);
  estado.pinesTX = tx; estado.pinesRX = rx;
}

// ----------------------------------------------------------------------------- hilo de audio (núcleo 0)
static void tareaAudio(void*) {
  static int16_t buf[N_BUF][BLOQUE_AUDIO];
  int cual = 0, afinCargada = -1, alterno = 0;
  float tiempoEf = 1.f;
  Bytes b;
  for (;;) {
    Cmd c;
    while (xQueueReceive(ordenes, &c, 0) == pdTRUE) {
      b.limpiar();
      switch (c.o) {
        case O_REINICIAR: nucleo.reiniciar(); break;
        case O_TOCAR: nucleo.tocar(c.a, c.b); break;
        case O_PANICO: salida.panico(b); break;
        case O_PREPARAR_MIDI: salida.panico(b); enviar(b); b.limpiar(); configurar(salida, ajustes); salida.preparar(b); break;
      }
      enviar(b);
    }
    // la afinación se carga aquí (Afin no es atómica) y el tiempo se desliza 80 ms
    const int k = ajustes.entero(P_AFIN);
    if (k != afinCargada) { cargarAfinacion(nucleo, k); afinCargada = k; }
    float tObj = ajustes.v[P_TIEMPO];
    if (estado.congelado) tObj = 0.f;
    tiempoEf += (tObj - tiempoEf) * (1.f - expf(-(float)BLOQUE_AUDIO / SR / 0.08f));
    if (fabsf(tiempoEf - tObj) < 1e-3f) tiempoEf = tObj;
    nucleo.tiempo = tiempoEf;

    const uint32_t t0 = micros();
    const uint32_t ahora = millis();
    const float t = ahora / 1000.f;
    int16_t* out = buf[cual];
    const bool relojesMidi = ajustes.si(P_MRELOJ);
    b.limpiar();
    for (int i = 0; i < BLOQUE_AUDIO; ++i) {
      float iz, de; nucleo.process(iz, de);
      // los ticks son eventos de una muestra: se leen aquí mismo
      for (int j = 0; j < nucleo.nNotas; ++j) {
        const mink::Nucleo::Nota& nt = nucleo.notas[j];
        int grupo = nt.fuente;
        if (grupo < 0) { grupo = alterno; alterno ^= 1; }   // el acorde del reencuentro, en dos canales
        estado.nota(nt.fuente, nt.hz, nt.vel, dopplerDeNota(nucleo, nt.fuente), ahora);
        if (b.n < 200) salida.nota(nt.hz, nt.vel, t, b, grupo);
      }
      if (nucleo.relojCasa) {
        estado.casaT = ahora;
        if (relojesMidi && b.n < 240) { b.p3(0x99, NOTA_CASA, 80); b.p3(0x89, NOTA_CASA, 0); }
      }
      if (nucleo.relojPropio) {
        estado.propioT = ahora;
        if (relojesMidi && b.n < 240) { b.p3(0x99, NOTA_PROPIO, 90); b.p3(0x89, NOTA_PROPIO, 0); }
      }
      out[i] = parlante(0.5f * (iz + de));
    }
    const float uso = (micros() - t0) / (1e6f * BLOQUE_AUDIO / SR);
    estado.cpu += (uso - estado.cpu) * 0.05f;
    enviar(b);
    b.limpiar(); salida.tick(t, b); enviar(b);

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
    // cada reloj con su altura propia, por su canal
    const bool porReloj = ajustes.entero(P_MSAL) == SM_FUENTES;
    const int nf = ajustes.entero(P_FUENTES);
    Bytes b;
    for (int k = 0; k < nf; ++k) {
      uint8_t c = (uint8_t)((ajustes.entero(P_MCANAL) - 1) & 15);
      if (porReloj) c = (uint8_t)canalSinPercusion(ajustes.entero(P_MCANAL), k);
      b.limpiar(); prepararCanal(b, c, ajustes.entero(P_MBEND), ajustes.entero(P_MINSTR)); enviar(b);
      int nota; float desvio; hzAMidi(nucleo.hzFuente(k), nota, desvio);
      const int v = valorBend(desvio, ajustes.entero(P_MBEND));
      b.limpiar(); b.p3(0xE0 | c, v & 127, v >> 7); b.p3(0x90 | c, (uint8_t)nota, 100); enviar(b);
      delay(260);
      b.limpiar(); b.p3(0x80 | c, (uint8_t)nota, 0); enviar(b);
    }
    ordenar(O_PREPARAR_MIDI);
    char s[48]; snprintf(s, sizeof s, "relojes por TX G%d", estado.pinesTX); estado.avisar(s, 2500);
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

static void avisarVelocidad() {
  char val[48], desc[64]; textoValor(ajustes, P_BETA, val, sizeof val, desc, sizeof desc);
  estado.avisar(val);
}

static void tecla(char k, bool fn) {
  switch (k) {
    case ' ': ordenar(O_REINICIAR); estado.avisar("REINICIADO"); break;
    case '-': ajustes.mover(P_BETA, -1, fn ? 5 : 1); alCambiar(P_BETA); avisarVelocidad(); break;
    case '=': ajustes.mover(P_BETA, +1, fn ? 5 : 1); alCambiar(P_BETA); avisarVelocidad(); break;
    case '0': ajustes.v[P_BETA] = 0.f; alCambiar(P_BETA); estado.avisar("EN REPOSO"); break;
    case 'r': ajustes.v[P_BETA] = -ajustes.v[P_BETA]; alCambiar(P_BETA); estado.avisar("DE VUELTA"); break;
    case 'c': estado.congelado = !estado.congelado; estado.avisar(estado.congelado ? "CONGELADO" : "EN MARCHA"); break;
    case '1': case '2': case '3':
      ajustes.v[P_MODO] = (float)(k - '1'); alCambiar(P_MODO); estado.avisar(NOMBRE_MODO[k - '1']); break;
    case 'a':
      ajustes.v[P_ARMON] = (float)!ajustes.si(P_ARMON); alCambiar(P_ARMON);
      estado.avisar(ajustes.si(P_ARMON) ? "ARMÓNICAS" : "VELOCIDAD LIBRE"); break;
    case 'n': ajustes.mover(P_FUENTES, -1); alCambiar(P_FUENTES); { char s[16]; snprintf(s, sizeof s, "%d RELOJES", ajustes.entero(P_FUENTES)); estado.avisar(s); } break;
    case 'm': ajustes.mover(P_FUENTES, +1); alCambiar(P_FUENTES); { char s[16]; snprintf(s, sizeof s, "%d RELOJES", ajustes.entero(P_FUENTES)); estado.avisar(s); } break;
    case 't': ajustes.mover(P_AFIN, fn ? -1 : 1); alCambiar(P_AFIN); estado.avisar(AFINACIONES[ajustes.entero(P_AFIN)].nombre); break;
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
        // la nota pasa a ser la BASE (los relojes se transponen) y suena como una cuerda de luz
        ajustes.v[P_BASE] = notaABase(m.d1); alCambiar(P_BASE);
        ordenar(O_TOCAR, baseHz(ajustes.v[P_BASE]), m.d2 / 127.f);
        char s[16]; nombreAltura(baseHz(ajustes.v[P_BASE]), s, sizeof s);
        snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in %s", s);
        break;
      }
      case 0xE0:   // la rueda de pitch bend es la velocidad
        ajustes.v[P_BETA] = bendABeta(m.d1 | (m.d2 << 7)); alCambiar(P_BETA);
        snprintf(estado.midiEntTexto, sizeof estado.midiEntTexto, "in beta %+.2f", ajustes.v[P_BETA]);
        break;
      case 0xC0:
        ajustes.v[P_AFIN] = (float)(m.d1 % N_AFINACIONES); alCambiar(P_AFIN);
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
  prefs.begin("minkowski", false);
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
  cargarAfinacion(nucleo, ajustes.entero(P_AFIN));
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
  configurar(salida, ajustes);
  { Bytes b; salida.preparar(b); enviar(b); }

  elegirGrupo(G_VIAJE);
  estado.sel = 1;   // VELOCIDAD: lo primero que se quiere mover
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
