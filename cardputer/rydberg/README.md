# RYDBERG para Cardputer ADV

**Ph.D. Mauricio Vásquez Arias**
Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT

El átomo de hidrógeno como instrumento espectral. Cada salto de un electrón de un nivel *n* a otro emite un fotón. Su frecuencia es proporcional a 1/n'² − 1/n², así que la escala no es el temperamento igual sino el espectro del hidrógeno: Lyman, Balmer, Paschen… El núcleo es el mismo del módulo RYDBERG de VCV Rack (`nucleos/rydberg/Nucleo.hpp`), con tres modos:

- **CASCADA:** cada fotón suena.
- **ESPECTRO:** las líneas más emitidas quedan sonando como bordones.
- **ZEEMAN:** el campo magnético abre cada línea en tres.

El hardware y el MIDI funcionan igual que en [Ganglio](../ganglio/README.md):

- **TERM512:** el espacio de visualización.
- **Pantalla nativa:** el control, con letra grande.
- **Unit MIDI SAM2695:** cada fotón sale como una nota con su afinación exacta, y el Cardputer recibe MIDI.

![Las vistas de la TERM512](docs/term512_vistas.png)
![La pantalla de control](docs/control.png)

*Capturas generadas en el computador con el núcleo real y el mismo código de dibujo del firmware. El valor de cpu es de ejemplo.*

## Instalar

Descarga `rydberg-cardputer.bin` de la versión **rydberg-cardputer** del repositorio y ábrelo desde el **Launcher**. `rydberg-cardputer-completo.bin` es la imagen completa para M5Burner o esptool en la dirección `0x0`; borra el Launcher.

El cableado de la TERM512 y la Unit MIDI, y lo que hay que hacer si la pantalla no muestra imagen, están en la guía de Ganglio.

## Las tres vistas de la TERM512

- **ÁTOMO:** los niveles de energía a su escala real, E = 1 − 1/n². Los niveles altos se apiñan bajo la ionización. Cada fotón es una flecha del nivel de partida al de llegada, en la columna de su serie y del color de su longitud de onda. Los átomos son los puntos de color sobre su nivel. El centelleo magenta entre n = 2 y n = 1 es el continuo de dos fotones del nivel 2s.
- **ESPECTRO:** todas las líneas sobre un eje de longitud de onda, de 90 nm a 13 µm. La altura de cada línea es cuánto se ha emitido, y el color es el real: Balmer cae en el visible (franja de arco iris), Lyman en el ultravioleta (lila) y Paschen y las siguientes en el infrarrojo (granate). En ZEEMAN, cada línea muestra su triplete.
- **CANTO:** una partitura de los últimos 12 s. Las líneas tenues son las alturas posibles del hidrógeno, como un pentagrama propio, y cada fotón es un golpe con su estela.

La columna derecha muestra los últimos fotones (por ejemplo «3→2 La4»: Balmer alfa sonando en La 440), el continuo, el campo, el espacio y la actividad MIDI.

## Parámetros

| Grupo | Parámetros |
|---|---|
| ÁTOMO | MODO · NIVEL MÁXIMO (2–12) · TEMPERATURA (0,1–11 excitaciones/s) · ÁTOMOS (1–4) · CAMPO B · ESTRUCTURA FINA |
| SONIDO | H-ALFA (55–1760 Hz, en cuartos de tono; el espectro entero es proporcional) · ESPACIO · NIVEL · PARLANTE |
| MIDI | SALIDA MIDI · CANAL · RANGO BEND · INSTRUMENTO · DURACIÓN (de cada nota) · ENTRADA MIDI · PINES GROVE · PROBAR MIDI |
| PANTALLA | VISTA · CONTROLADOR · INVERTIR · VELOCIDAD SPI · LUZ · PROBAR PANTALLA |

## Teclas

| Tecla | Hace |
|---|---|
| `;` `.` / `,` `/` | elegir parámetro / cambiar el valor (fn = ×5) |
| TAB | grupo siguiente (fn + TAB, el anterior) |
| ENTER | acción (PROBAR MIDI, PROBAR PANTALLA) |
| ESPACIO | **excitar**: los átomos en el fundamental absorben ya |
| 1 · 2 · 3 | modo CASCADA · ESPECTRO · ZEEMAN |
| O | olvidar el espectro acumulado (los bordones se apagan) |
| F | estructura fina sí o no |
| `+` / `-` | un átomo más o menos |
| V | vista de la TERM512 |
| P | pánico MIDI |
| H | ayuda |

## MIDI

**Salida.** Cada fotón es una nota que dura DURACIÓN y luego se apaga sola. Su altura es la nota MIDI más cercana más un pitch bend con el desvío en cents.

- **8 CANALES** (de fábrica): las voces rotan entre 8 canales (sin el 10), así que varias notas suenan a la vez y cada una conserva su afinación exacta.
- **UN CANAL:** todo va por un solo canal; el bend de cada fotón nuevo desafina las notas que siguen sonando.
- **SEMITONOS:** sin pitch bend, cada nota se redondea al semitono.

**PROBAR MIDI** toca la serie de Balmer (3→2, 4→2, 5→2, 6→2) por la Unit.

**Entrada** (Unit en modo BYPASS):

- **Una nota:** pasa a ser H-alfa, de modo que todo el espectro se transpone, y los átomos absorben.
- **Cambio de programa 1–3:** elige el modo.
- **CC:** 1 temperatura · 7 nivel · 71 nivel máximo · 74 campo B · 75 espacio · 76 átomos.

## Código

```
nucleos/rydberg/Nucleo.hpp           el instrumento (el mismo de VCV Rack)
cardputer/comun/                     MIDI, texto con tildes y TERM512, compartidos con Ganglio
cardputer/rydberg/src/Interfaz.hpp   parámetros y MIDI de fotones (test/cardputer_rydberg_test.cpp)
cardputer/rydberg/src/Dibujo.hpp     las dos pantallas (se previsualizan con tools/vista_previa.cpp)
cardputer/rydberg/src/main.cpp       adaptador: teclado, audio a 32 kHz (núcleo 0), pantallas y UART
```

## Si la TERM512 se queda sin imagen

1. Apaga el Cardputer y vuelve a abrir el firmware **manteniendo oprimida la tecla DEL (borrar)** hasta que arranque. La TERM512 vuelve a la configuración de fábrica (ILI9341, sin invertir, velocidad normal) y la pantalla del Cardputer muestra «PANTALLA DE FÁBRICA».
2. Si sigue sin imagen, revisa que el kit TERM512 esté bien encajado y prueba **PROBAR PANTALLA** (grupo PANTALLA, ENTER): deben salir barras de color.

**CONTROLADOR** y **VELOCIDAD SPI** solo cambian al oprimir **ENTER** sobre ellos; entonces el Cardputer se reinicia con el cambio. Si las flechas los mueven sin querer, al apagar vuelven a lo que funcionaba.

## Volumen (pestaña VOL)

La última pestaña del menú superior es **VOL**. Llega con TAB, o con fn + TAB desde la primera pestaña.

- **VOLUMEN** (0–200 %): el volumen de salida del Cardputer. Se aplica en digital, antes del parlante, y pasa por un limitador con anticipación que nunca deja la señal por encima del 90 % de la escala. Por encima de 100 % suena más fuerte, pero no satura ni produce clics.
- **PARLANTE** (sí/no): en NO, el Cardputer queda mudo y solo sale MIDI.

El volumen interno del parlante queda fijo en ganancia 1. Antes, el ajuste PARLANTE lo ponía en 5,5× y recortaba la señal en seco: esa era la saturación.
