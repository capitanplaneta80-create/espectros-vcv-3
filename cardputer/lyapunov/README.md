# LYAPUNOV para Cardputer ADV

**Ph.D. Mauricio Vásquez Arias**
Profesor titular – Investigador asociado · Escuela de Artes y Humanidades, Universidad EAFIT

Dos péndulos dobles gemelos que parten casi iguales: los separan δ0 grados. Su separación crece como δ0·e^(λt), y lo que se escucha, se ve y sale por MIDI es esa divergencia. Cuando δ pasa de 0,5, los gemelos dejan de parecerse: es el **horizonte de predictibilidad**. Cada vez que la segunda masa de un gemelo vuelca por arriba, ese gemelo da una nota en la afinación elegida (38 afinaciones del mundo y espectrales).

El núcleo es el mismo del módulo LYAPUNOV de VCV Rack (`nucleos/lyapunov/Nucleo.hpp`). El hardware y el MIDI funcionan igual que en [Ganglio](../ganglio/README.md) y [RYDBERG](../rydberg/README.md).

![Las vistas de la TERM512 y la pantalla de control](docs/term512_vistas.png)
![La pantalla de control](docs/control.png)

*Capturas generadas en el computador con el núcleo real y el mismo código de dibujo del firmware. El valor de cpu es de ejemplo.*

## Instalar

Descarga `lyapunov-cardputer.bin` de la versión **lyapunov-cardputer** del repositorio y ábrelo desde el **Launcher**. `lyapunov-cardputer-completo.bin` es la imagen completa para M5Burner o esptool en la dirección `0x0`; borra el Launcher.

## Las tres vistas de la TERM512

- **PÉNDULOS:** los dos gemelos, A en cian y B en magenta, con las estelas de su segunda masa. Tras el horizonte, la estela de B se vuelve ámbar.
- **DIVERGENCIA:** log δ desde que se soltaron. La recta crema tiene pendiente λ; la línea ámbar es el horizonte (δ = 0,5). La historia se comprime sola para mostrar siempre todo el recorrido.
- **CANTO:** los vuelcos de los últimos 12 s sobre los grados de la afinación, que aparecen como líneas tenues. La raíz de cada periodo va más marcada.

La columna derecha muestra los últimos vuelcos («A Mi4 +17c»), la separación, la energía, λ, τ, el horizonte y la afinación. En la pantalla del Cardputer, una barra muestra la separación de los gemelos: cian mientras siguen siendo predecibles y ámbar tras el horizonte.

## Parámetros

| Grupo | Parámetros |
|---|---|
| PÉNDULO | RÉGIMEN (pequeños, grandes, divergencia) · f0 (0,05–215 Hz) · ENERGÍA · IMPULSO (fricción ↔ bombeo) · SEPARACIÓN δ0 · TIEMPO · AUTO-SOLTAR |
| SONIDO | SONIDO (audificación o FM) · BASE (raíz de la afinación) · AFINACIÓN (38) · ATRACCIÓN · MEZCLA A·B · NIVEL · PARLANTE |
| MIDI | SALIDA MIDI · CANAL · RANGO BEND · INSTRUMENTO · DURACIÓN · ENTRADA MIDI · PINES GROVE · PROBAR MIDI |
| PANTALLA | VISTA · CONTROLADOR · INVERTIR · VELOCIDAD SPI · LUZ · PROBAR PANTALLA |

La ENERGÍA se aplica al soltar (ESPACIO). Cambiar el RÉGIMEN suelta de nuevo los péndulos.

## Teclas

| Tecla | Hace |
|---|---|
| `;` `.` / `,` `/` | elegir parámetro / cambiar el valor (fn = ×5) |
| TAB | grupo siguiente (fn + TAB, el anterior) |
| ENTER | acción (PROBAR MIDI, PROBAR PANTALLA) |
| ESPACIO | **soltar** los dos péndulos |
| B | perturbar a B (la divergencia recomienza desde ahí) |
| Y | sincronizar: B = A + δ0 |
| G | golpe a los dos |
| C | congelar el tiempo (se desliza a 0 y vuelve) |
| 1 · 2 · 3 | régimen PEQUEÑOS · GRANDES · DIVERGENCIA |
| A | sonido: audificación o FM |
| T | afinación siguiente (fn + T, la anterior) |
| V | vista de la TERM512 |
| P · H | pánico MIDI · ayuda |

## MIDI

**Salida.** Cada vuelco es una nota en la afinación, con su desvío en cents como pitch bend. Dura DURACIÓN y se apaga sola.

| SALIDA MIDI | Qué hace |
|---|---|
| **GEMELOS** (de fábrica) | A en el canal base y B en el siguiente, cada uno con su bend: un sintetizador por gemelo |
| **8 CANALES** | voces rotativas en 8 canales (sin el 10): varias notas a la vez, cada una afinada |
| **UN CANAL** | todo por un canal; el bend del último vuelco desafina las notas que siguen sonando |
| **SEMITONOS** | sin bend: redondea al semitono |

**PROBAR MIDI** toca los grados de la afinación sobre 2 × BASE.

**Entrada** (Unit en modo BYPASS):

- **Una nota:** pasa a ser la BASE, así que la afinación entera se transpone, y golpea a los dos péndulos con su velocidad.
- **Cambio de programa:** elige la afinación.
- **CC:** 1 impulso · 7 nivel · 71 f0 · 74 mezcla · 75 atracción · 76 tiempo · 77 energía.
