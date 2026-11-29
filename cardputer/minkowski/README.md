# MINKOWSKI para Cardputer ADV

**Ph.D. Mauricio Vásquez Arias**
Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT

Síntesis por la geometría del espaciotiempo (ds² = c²dt² − dx²). Un anillo de 12 segundos-luz tiene relojes en reposo; cada uno da un tick con su altura y su periodo. Tú viajas por el anillo a una velocidad β y solo oyes un tick cuando su luz te alcanza, es decir, cuando cruza tu cono de luz pasado. Todo se calcula con tiempos retardados exactos. El Doppler relativista no se impone con una fórmula: aparece solo. Los relojes que tienes delante suenan más agudos y rápidos; los de atrás, más graves y lentos.

El núcleo está en `nucleos/minkowski/Nucleo.hpp` y sigue el motor `SpacetimeEngine.h` de la suite ESPECTROS. El hardware y el MIDI funcionan igual que en [Ganglio](../ganglio/README.md), [RYDBERG](../rydberg/README.md) y [LYAPUNOV](../lyapunov/README.md).

![Las vistas de la TERM512](docs/term512_vistas.png)
![La pantalla de control](docs/control.png)

*Capturas generadas en el computador con el núcleo real y el mismo código de dibujo del firmware. El valor de cpu es de ejemplo.*

## Instalar

Descarga `minkowski-cardputer.bin` de la versión **minkowski-cardputer** del repositorio y ábrelo desde el **Launcher**. `minkowski-cardputer-completo.bin` es la imagen completa para M5Burner o esptool en la dirección `0x0`; borra el Launcher.

## Los tres modos

- **INTERVALOS:** oyes la altura y el ritmo que te llegan, con su Doppler.
- **HIPÉRBOLAS:** oyes la altura propia de cada reloj, que es invariante. Los drones siguen el intervalo ds² hasta el próximo tick: suben si el tick está en tu futuro y bajan si está «en otra parte».
- **GEMELOS:** la paradoja de los gemelos. Un reloj se queda en casa y el otro viaja de ida y vuelta. El tick del viajero llega por luz: grave mientras se aleja y agudo mientras vuelve. Al reencontrarse suena un acorde con la razón de sus edades, 1/γ. El viaje dura VIAJE segundos de casa y luego hay 4 s de reposo.

Con **ARMÓNICAS** activado, la velocidad salta entre las β que dan un Doppler racional exacto: 5:4, 4:3, 3:2, 2:1 y 3:1 (β = (n² − 1)/(n² + 1)). Con la afinación de fábrica, la serie armónica 8–16, esos Doppler caen dentro de la escala.

**EN OTRA PARTE** es un ruido que crece con los ticks que ya ocurrieron según tu presente, pero que todavía no te llegan: es la relatividad de la simultaneidad.

## Las tres vistas de la TERM512

- **CONOS:** el diagrama de Minkowski en tu marco. Eres el eje vertical y el origen es tu aquí-ahora.
  - En ámbar, el cono de luz.
  - Inclinadas, las líneas de universo de los relojes, con sus ticks:
    - puntos azules o rojos: ticks que ya te llegaron;
    - cuadros magenta: ticks en otra parte;
    - puntos grises: ticks futuros.
  - Punteadas, las hipérbolas invariantes, más marcadas en HIPÉRBOLAS.
  - En verde azulado, «el ahora del anillo»: la simultaneidad de los relojes, inclinada según tu velocidad.
  - En GEMELOS, la vista muestra el viaje desde casa: el viajero, sus ticks de tiempo propio y la luz que está llegando.
- **ANILLO:** el universo de 12 segundos-luz, con los relojes coloreados por su Doppler (azul = se acerca, rojo = se aleja) y tú como triángulo blanco.
- **RELOJES:** el reloj de CASA y tu reloj PROPIO, a dos ticks por segundo. Su diferencia es la dilatación del tiempo, t/τ = γ. En GEMELOS se comparan casa y viajero.

En la pantalla del Cardputer, una barra muestra la velocidad viva: a la derecha y azul si vas en un sentido, a la izquierda y roja si vas en el otro.

## Parámetros

| Grupo | Parámetros |
|---|---|
| VIAJE | MODO · VELOCIDAD (β) · ARMÓNICAS · INERCIA · RELOJES (1–8) · VIAJE · TIEMPO |
| SONIDO | BASE (reloj 1 y raíz) · AFINACIÓN (38) · ATRACCIÓN · RESONANCIA · DRONES · EN OTRA PARTE · NIVEL · PARLANTE |
| MIDI | SALIDA MIDI · CANAL · RANGO BEND · INSTRUMENTO · DURACIÓN · RELOJES CANAL 10 · ENTRADA MIDI · PINES GROVE · PROBAR MIDI |
| PANTALLA | VISTA · CONTROLADOR · INVERTIR · VELOCIDAD SPI · LUZ · PROBAR PANTALLA |

Con **ATRACCIÓN** en 0, el Doppler queda libre, en cualquier altura. En 100 %, cada tick cae en un grado de la afinación.

## Teclas

| Tecla | Hace |
|---|---|
| `;` `.` / `,` `/` | elegir parámetro / cambiar el valor (fn = ×5) |
| TAB | grupo siguiente (fn + TAB, el anterior) |
| ENTER | acción (PROBAR MIDI, PROBAR PANTALLA) |
| `-` · `=` | más lento · más rápido (con ARMÓNICAS, de razón en razón) |
| 0 · R | detenerse · dar la vuelta |
| ESPACIO | reiniciar el viaje |
| C | congelar el tiempo (se desliza a 0 y vuelve) |
| 1 · 2 · 3 | modo INTERVALOS · HIPÉRBOLAS · GEMELOS |
| A | velocidades armónicas sí / no |
| N · M | un reloj menos · uno más |
| T | afinación siguiente (fn + T, la anterior) |
| V | vista de la TERM512 |
| P · H | pánico MIDI · ayuda |

## MIDI

**Salida.** Cada tick que te llega es una nota con su desvío en cents como pitch bend. Dura DURACIÓN y se apaga sola.

| SALIDA MIDI | Qué hace |
|---|---|
| **RELOJES** (de fábrica) | cada reloj en su canal, desde el canal base y sin el 10 (en GEMELOS: casa y viajero). Cada canal lleva su propio bend, así que el Doppler de cada reloj suena exacto |
| **8 CANALES** | voces rotativas en 8 canales |
| **UN CANAL** | todo por un canal; el bend del último tick desafina las notas que siguen sonando |
| **SEMITONOS** | sin bend: redondea al semitono |

**RELOJES CANAL 10** manda el reloj de casa como charles cerrado (nota 42) y el tiempo propio como aro (nota 37). Así la dilatación del tiempo se oye como dos ritmos que se desfasan.

**PROBAR MIDI** toca la altura propia de cada reloj por su canal.

**Entrada** (Unit en modo BYPASS):

- **Una nota:** pasa a ser la BASE, así que los relojes se transponen, y suena como una pulsación.
- **Pitch bend:** es la velocidad. El centro es el reposo y los extremos son ±0,97 c.
- **Cambio de programa:** elige la afinación.
- **CC:** 1 velocidad · 7 nivel · 71 resonancia · 74 drones · 75 atracción · 76 tiempo · 77 en otra parte.

## Si la TERM512 se queda sin imagen

1. Apaga el Cardputer y vuelve a abrir el firmware **manteniendo oprimida la tecla DEL (borrar)** hasta que arranque. La TERM512 vuelve a la configuración de fábrica (ILI9341, sin invertir, velocidad normal) y la pantalla del Cardputer muestra «PANTALLA DE FÁBRICA».
2. Si sigue sin imagen, revisa que el kit TERM512 esté bien encajado y prueba **PROBAR PANTALLA** (grupo PANTALLA, ENTER): deben salir barras de color.

**CONTROLADOR** y **VELOCIDAD SPI** solo cambian al oprimir **ENTER** sobre ellos; entonces el Cardputer se reinicia con el cambio. Si las flechas los mueven sin querer, al apagar vuelven a lo que funcionaba.

## Volumen (pestaña VOL)

La última pestaña del menú superior es **VOL**. Llega con TAB, o con fn + TAB desde la primera pestaña.

- **VOLUMEN** (0–200 %): el volumen de salida del Cardputer. Se aplica en digital, antes del parlante, y pasa por un limitador con anticipación que nunca deja la señal por encima del 90 % de la escala. Por encima de 100 % suena más fuerte, pero no satura ni produce clics.
- **PARLANTE** (sí/no): en NO, el Cardputer queda mudo y solo sale MIDI.

El volumen interno del parlante queda fijo en ganancia 1. Antes, el ajuste PARLANTE lo ponía en 5,5× y recortaba la señal en seco: esa era la saturación.
