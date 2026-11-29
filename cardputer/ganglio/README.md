# GANGLIO 3.0 para Cardputer ADV

**Ph.D. Mauricio Vásquez Arias**
Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT

Un cerebro de insecto de 8 neuronas (CTRNN) que late solo, canta notas microtonales, escucha y aprende. Es el mismo núcleo del módulo GANGLIO 2.3 de VCV Rack (`nucleos/ganglio/Nucleo.hpp`). Aquí solo cambia el cuerpo:

- **TERM512** (pantalla ILI9341 de 2,8", 320×240): el espacio de **visualización**.
- **Pantalla nativa** (240×135): el espacio de **control**, un parámetro a la vez y con letra grande.
- **Unit MIDI SAM2695** (Grove): el canto sale como notas con *pitch bend* microtonal, y el Cardputer recibe notas, CC y cambios de programa.

![Las cuatro vistas de la TERM512](docs/term512_vistas.png)
![La pantalla de control](docs/control.png)

*Capturas generadas en el computador con el núcleo real y el mismo código de dibujo del firmware (`tools/vista_previa.cpp`). El valor de cpu es de ejemplo.*

## Instalar

1. Descarga `ganglio-cardputer.bin` de la versión **ganglio-cardputer** del repositorio. GitHub Actions la compila sola con cada cambio.
2. Cópialo a la SD e instálalo desde el **Launcher**, como los firmwares anteriores. `ganglio-cardputer-completo.bin` sirve para M5Burner o esptool en la dirección `0x0`.

Para compilarlo tú mismo: `cd cardputer/ganglio && pio run`.

## Conexiones

### TERM512 (según la guía de Prokuon/term512)

| Pantalla | GND | VCC | SCL | SDA | RES | DC | CS | BLK |
|---|---|---|---|---|---|---|---|---|
| Cardputer ADV | GND | 3,3 V del regulador | **G40** | **G14** | **G3** | **G6** | **G5** | 3,3 V |

El regulador AMS1117 toma 5 V de **5VOUT** del conector EXT. Como la luz de fondo (BLK) va directo a 3,3 V, la pantalla **se enciende aunque ningún firmware la maneje**: luz sin imagen es lo normal hasta que Ganglio la inicializa. Comparte el bus SPI con la SD, así que Ganglio no usa la SD y guarda todo en la memoria interna.

**Si no aparece imagen.** Al encender, Ganglio muestra durante un segundo barras de color en la TERM512. Si no las ves:

1. En **PANTALLA › VELOCIDAD SPI**, pasa a 20 MHz y reinicia. Los cables largos o finos no aguantan más.
2. En **PANTALLA › CONTROLADOR**, prueba **ST7789** y reinicia. Algunas pantallas de 2,8" traen ese chip en vez del ILI9341.
3. Si se ve en negativo, activa **PANTALLA › INVERTIR** (cambia al instante).
4. Revisa SCL→G40, SDA→G14, DC→G6, CS→G5 y RES→G3. Un DC o un CS cruzado da exactamente "luz y nada más".
5. **PANTALLA › PROBAR PANTALLA** (ENTER) vuelve a mostrar las barras cuando quieras.

### Unit MIDI SAM2695

Va al Grove del Cardputer (UART a 31 250 baudios). Según la documentación de M5Stack, el interruptor de la unidad decide qué se puede hacer:

| Interruptor | El Cardputer envía a… | El Cardputer recibe de… |
|---|---|---|
| **SEPARATE** | el SAM2695 **y** la salida DIN (tus sintetizadores) | nada |
| **BYPASS** | solo el SAM2695 | la entrada DIN (que además pasa directo a la salida DIN) |

En resumen: **SEPARATE** para que el canto toque tus sintetizadores; **BYPASS** para tocar el cerebro desde un teclado o desde Ecotono. Ganglio siempre escucha y siempre envía, así que no hay que configurar nada. Basta con mover el interruptor.

Si el SAM2695 no suena, cambia **MIDI › PINES GROVE** (TX G1 · RX G2 ↔ TX G2 · RX G1) y usa **MIDI › PROBAR MIDI** (ENTER): suena un acorde de Do mayor y luego se desafina un cuarto de tono.

## La salida MIDI del canto

Cada neurona que cruza el **UMBRAL** canta una nota del acorde vivo del bordón. Esas alturas no son temperadas, así que el firmware convierte cada una en la nota MIDI más cercana más un *pitch bend*.

| SALIDA MIDI | Qué hace |
|---|---|
| **8 CANALES** (de fábrica) | Cada neurona tiene su canal, así que cada nota lleva su propia afinación: microtonalismo polifónico real. Desde CANAL, saltando el 10 (percusión en General MIDI). |
| **UN CANAL** | Todas en un canal; el *bend* de la última nota desafina las que siguen sonando. |
| **SEMITONOS** | Sin *bend*: redondea al semitono. |
| **APAGADA** | No envía notas. |

Al elegir un modo, Ganglio configura el rango de *bend* (RPN 0, **RANGO BEND**, ±2 de fábrica) y el **INSTRUMENTO** General MIDI en cada canal. En un sintetizador externo, pon el mismo rango de *bend*. **P** apaga todas las notas.

## La entrada MIDI (modo BYPASS)

- **Notas:** tocan la voz interna con el TIMBRE elegido y empujan a una neurona: "tocar un cerebro".
- **Cambio de programa 1–8:** cambia el temperamento.
- **CC:** 1 metabolismo · 7 nivel · 71 umbral · 74 lectura · 75 plasticidad · 76 sentidos · 77 intensidad · 78 tónica.

## Teclas

| Tecla | Hace |
|---|---|
| `;` `.` | elegir parámetro (arriba / abajo) |
| `,` `/` | cambiar el valor (sostener acelera; con **fn**, ×5) |
| **TAB** | grupo siguiente (con **fn**, el anterior): RED · SONIDO · CAPAS · MIDI · PANTALLA |
| **ENTER** | ejecutar una acción (PROBAR MIDI, PROBAR PANTALLA) |
| **1–8** | estimular esa neurona mientras se sostiene |
| **ESPACIO** | congelar el cerebro (el sonido sigue) |
| **S M N F** | sacudir · mutar · red nueva · volver al temperamento de fábrica |
| **L O** | nueva lectura poblacional · olvidar el hábito |
| **T** | temperamento siguiente (con fn, el anterior) |
| **C B E** | canta · bordón · escucha |
| **V** | vista de la TERM512: RED · EEG · CANTO · HÁBITO |
| **G K** | guardar · cargar el cerebro (red, hábito y lectura) en la memoria interna |
| **P** | pánico MIDI |
| **H** | ayuda en pantalla |

Los ajustes se guardan solos dos segundos después del último cambio. Al encender se carga el último cerebro guardado con **G**.

## Las cuatro vistas de la TERM512

- **RED:** las 8 neuronas en anillo. El tamaño muestra la actividad y el borde claro, que la neurona canta. Las sinapsis W + hábito van en ocre si excitan y en teal si inhiben, con un brillo proporcional a la fuerza por la actividad que llega.
- **EEG:** ~9 s de historia de cada neurona, con el nombre del parámetro que mueve y la línea del umbral.
- **CANTO:** una partitura microtonal de los últimos 12 s. Las notas van sobre una rejilla de semitonos, y a la derecha se marcan las alturas posibles del acorde vivo.
- **HÁBITO:** las matrices W + D (la red vigente), D (lo aprendido, a escala automática) y L (la lectura poblacional).

La columna derecha muestra siempre las últimas notas con nombre y desvío en cents, los sentidos (oído, brillo y hábito) y la actividad MIDI.

## Arquitectura

```
nucleos/ganglio/Nucleo.hpp          el instrumento (el mismo de VCV Rack)
cardputer/ganglio/src/Interfaz.hpp  parámetros y MIDI, sin plataforma (test/cardputer_test.cpp)
cardputer/ganglio/src/Dibujo.hpp    las dos pantallas (LovyanGFX/M5GFX: se previsualiza en el computador)
cardputer/ganglio/src/main.cpp      adaptador: teclado, audio (núcleo 0), pantallas y UART
```

- **Audio:** 32 kHz en el núcleo 0 del ESP32-S3, en búferes de 256 muestras.
- **Interfaz:** el teclado y las pantallas corren en el núcleo 1. Los gestos que cambian la red llegan al audio por una cola de órdenes.
- **Memoria:** los lienzos de las pantallas ocupan 77 KB (8 bits con paleta) y 65 KB (16 bits).

## Si la TERM512 se queda sin imagen

1. Apaga el Cardputer y vuelve a abrir el firmware **manteniendo oprimida la tecla DEL (borrar)** hasta que arranque. La TERM512 vuelve a la configuración de fábrica (ILI9341, sin invertir, velocidad normal) y la pantalla del Cardputer muestra «PANTALLA DE FÁBRICA».
2. Si sigue sin imagen, revisa que el kit TERM512 esté bien encajado y prueba **PROBAR PANTALLA** (grupo PANTALLA, ENTER): deben salir barras de color.

**CONTROLADOR** y **VELOCIDAD SPI** solo cambian al oprimir **ENTER** sobre ellos; entonces el Cardputer se reinicia con el cambio. Si las flechas los mueven sin querer, al apagar vuelven a lo que funcionaba.

## Volumen (pestaña VOL)

La última pestaña del menú superior es **VOL**. Llega con TAB, o con fn + TAB desde la primera pestaña.

- **VOLUMEN** (0–200 %): el volumen de salida del Cardputer. Se aplica en digital, antes del parlante, y pasa por un limitador con anticipación que nunca deja la señal por encima del 90 % de la escala. Por encima de 100 % suena más fuerte, pero no satura ni produce clics.
- **PARLANTE** (sí/no): en NO, el Cardputer queda mudo y solo sale MIDI.

El volumen interno del parlante queda fijo en ganancia 1. Antes, el ajuste PARLANTE lo ponía en 5,5× y recortaba la señal en seco: esa era la saturación.
