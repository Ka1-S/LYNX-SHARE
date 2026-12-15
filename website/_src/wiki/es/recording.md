---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La ventana Grabación pregunta qué grabar: audio, notas y automatización, todo, o audio en el editor de audio](/assets/img/wiki/record-dialog.webp)

El botón de grabar del transporte, o la tecla `R`, activa la grabación. La primera vez, una ventana pregunta qué quieres grabar. El audio va a la [Playlist](/wiki/playlist/) como clips de audio. Las notas van al patrón actual. Los controles que mueves se convierten en automatización.

## Grabar un micrófono o un instrumento

1. Abre `Opciones › Configuración de audio...` y elige un dispositivo de entrada.
2. Abre el [Mixer](/wiki/mixer/) (`F9`) y selecciona un insert vacío.
3. Haz clic en la caja de entrada sobre las ranuras de efecto del insert y elige una entrada. Los pares estéreo van primero, los canales sueltos están marcados con `(mono)`.
4. Haz clic en el botón de armado de grabación junto a la caja de entrada, o en el punto de la fila de iconos bajo la franja del insert.
5. Pulsa `R` y elige `Audio, en la Playlist como clip de audio`.
6. Pulsa reproducir si la reproducción no empezó sola, y toca.
7. Pulsa detener. La toma es un clip de audio en la Playlist.

`Shift+R` hace los pasos 4 a 6 con una sola tecla: arma el insert seleccionado, graba solo audio e inicia la reproducción. Púlsala de nuevo para detener.

Un insert armado no necesita entrada. Sin ella graba el audio enviado a él (samples, instrumentos, otros inserts) en la posición elegida en el menú de la caja de entrada, `Post EQ` por defecto, así que puedes hacer bounce de un insert a un clip mientras lo escuchas. Si además tiene una entrada, la toma contiene la entrada y el audio enviado juntos, como en FL Studio.

Cuando eliges una entrada para un insert que graba más que esa entrada (también se graban otros canales que le envían), LYNX SHARE pregunta, como hace FL Studio, si quieres cambiar a `Solo entrada externa`. Responde `Sí` para grabar solo la entrada en ese insert.

## Grabación de audio con un clic

`Herram. › Grabación de audio con un clic` inicia una toma en un solo paso, como en FL Studio. Actúa sobre el insert del mixer seleccionado. Con el Master o nada seleccionado, toma el primer insert con una entrada, o si no un insert libre.

| Comando | Qué hace |
|---|---|
| `En el editor/grabador de audio Edison` | Pone Edison en el insert, fijado para grabar cuando empieza la reproducción, e inicia la reproducción. Mira [Mixer](/wiki/mixer/) |
| `En la playlist como clip de audio` | Cambia al modo Song, arma el insert, pide su entrada si no la tiene, e inicia la grabación y la reproducción. Los inserts que ya están armados graban tal como están |

## Qué ofrece la ventana Grabación

| Opción | Qué hace |
|---|---|
| `Audio, en la Playlist como clip de audio` | Arma el insert del mixer seleccionado y le pide una entrada si no tiene |
| `Notas y automatización` | Graba notas de un teclado MIDI o del teclado del ordenador, y los controles que mueves |
| `Todo` | Notas, automatización y audio de los inserts armados |
| `Audio, en el editor de audio` | Graba la entrada en un editor de audio nuevo mientras suena la canción |

Marca `No volver a preguntar` para conservar tu elección. Después, haz clic derecho en el botón de grabar para ver el filtro de grabación: `Automatización`, `Notas`, `Audio`, `Clips`, y `Preguntar qué grabar al empezar a grabar` para recuperar la ventana.

## La caja de entrada de un insert

![El Mixer con el insert 3 armado y su caja de entrada puesta en las entradas 1 y 2](/assets/img/wiki/mixer-input.webp)

| Ajuste | Qué hace |
|---|---|
| `Fuente de entrada de audio` | La entrada del dispositivo que este insert reproduce y graba, o `(ninguno)` |
| `Grabar` | Dónde se toma la señal de la toma: `Solo entrada externa`, `Entrada externa y del Mixer`, `Post efectos`, `Post EQ`, `Post nivel y paneo` o `Post pista` |
| `Grabar también la entrada seca como segunda toma (LYNX)` | Conserva la entrada sin procesar junto a una toma procesada |
| `Monitorizar entrada externa` | `Desact.`, `Cuando está armado`, `Auto (cuando está armado, no durante la reproducción)` o `Act.` |
| `Protegido contra grabación (no se puede armar)` | Protege el insert de armarse por accidente |

## Grabar notas

Las notas vienen de un teclado MIDI, del teclado del ordenador (`Ctrl+T`) o del teclado táctil, y van a los canales seleccionados en el patrón actual. Mira [Controladores MIDI](/wiki/midi-controllers/).

- `Mezclar notas grabadas` (`Ctrl+B`) decide entre superponer y reemplazar. Activado, las notas nuevas se suman a las del patrón. Desactivado, se borran las notas antiguas de un canal grabado.
- `Cuantizar las notas grabadas al ajuste global` está en las opciones de grabación.
- `Edición por pasos` (`Ctrl+E`) funciona con la reproducción detenida: cada nota que tocas entra en el patrón un paso de ajuste tras otro. Como en FL Studio, `Numpad *` salta un paso (un silencio) y `Numpad /` retrocede uno. Mantén una nota y pulsa `Numpad *` para alargarla un paso cada vez. El pedal de sustain también salta un paso. Mira [Edición por pasos](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Capturar MIDI` (`Ctrl+Shift+Alt+R`) pone en el patrón las notas que acabas de tocar, aunque la grabación estuviera desactivada. Mira [Capturar lo que acabas de tocar](#capture-what-you-just-played).
- El pedal de sustain (CC 64) y el pedal de sostenuto (CC 66) mantienen las notas que tocas, y una nota grabada dura hasta que el pedal se suelta. Un canal Layer pasa el pedal a sus canales. Con `El pedal controla el final de las notas` desactivado en `Opciones › Configuración MIDI...`, el pedal llega a los plugins como un controlador.
- En el modo Song, las notas grabadas en un clip de patrón más largo que su patrón se quedan donde las tocaste, y el patrón crece. La toma no se pliega sobre los primeros compases del patrón. Con `Los clips de patrón estirados repiten su patrón (LYNX)` activado, solo las notas tocadas sobre compases que ya tenían notas entran en el bucle.

Los controles que mueves durante la grabación se escriben como clips de automatización en modo Song y como eventos del patrón en modo Pattern. Mira [Automatización](/wiki/automation/).

## Opciones de grabación

Las opciones están en `Opciones › Grabación` y en el menú de clic derecho del botón de grabar.

| Comando | Tecla | Qué hace |
|---|---|---|
| `Cuenta previa` | `Ctrl+P` | Off, 1 compás, 2 compases o 4 compases de metrónomo antes de empezar a grabar. `Ctrl+P` alterna entre desactivado y la duración que elegiste en último lugar. La elección se conserva al cerrar el programa; una instalación nueva empieza con 1 compás, como FL Studio |
| `Metrónomo` | `Ctrl+M` | Clic durante la reproducción |
| `Esperar a la primera nota para empezar` | `Ctrl+I` | La grabación espera hasta que toques |
| `Grabación en bucle` | ninguna | La grabación se repite en bucle en lugar de seguir de largo |
| `Audio: punch in/out en la región del bucle` | ninguna | Reproduce toda la región del bucle y conserva solo el audio de dentro |
| `Audio: pre-roll` y `post-roll` | ninguna | Desactivado, 1, 2 o 4 compases reproducidos antes del punch-in y después del punch-out |
| `Grabar inicia la reproducción` | ninguna | Al activar la grabación también se pulsa reproducir |
| `Desarmar los inserts al detener la grabación` | ninguna | Los inserts armados se liberan tras cada toma |

`Baja latencia al grabar` está en el menú de clic derecho del botón de grabar y en el menú del insert del Mixer, en `Grabación en disco`. Está desactivado por defecto. Mientras un insert con entrada está armado, o su monitorización está en `Act.`, se omiten los efectos que añaden latencia en su camino al Master. Esto cambia solo lo que oyes: un insert conserva todos sus efectos cuando la toma se captura después de ellos, por ejemplo con `Post efectos`. Los efectos vuelven cuando el insert se desarma.

`Alinear las grabaciones con la latencia de audio` (FL Studio: Latency compensation) está en el mismo menú `Grabación en disco` y está activado por defecto, como en FL Studio. Mueve cada toma hacia atrás según el viaje de ida y vuelta del dispositivo de audio, el valor `Ajuste fino (muestras)` de la configuración de audio y el retardo de compensación de los plugins. Desactívalo para dejar las tomas donde se grabaron.

`Herram. › Cancelar grabación` descarta lo que escribió la pasada de grabación actual (sus notas, automatización y tomas de audio) y desactiva la grabación. La reproducción continúa y los inserts armados siguen armados.

## Grabar en ranuras de clip

En el [diseño Clip-launch](/wiki/layouts/), las tomas pueden ir a la cuadrícula de clips en lugar de a la Playlist, como en Ableton Live.

- Arma una pista con su botón de armado en el mixer de Session. Sus ranuras vacías muestran entonces un botón de grabación redondo en lugar del cuadrado de parada. Haz clic en una para grabar en esa ranura.
- `Grabación de sesión`, bajo la cuadrícula, graba las pistas armadas en la escena seleccionada. Mientras suenan sus clips, se añaden notas nuevas a ellos (overdub).
- `Duración de grabación fija`, en el menú de una ranura vacía, termina una grabación en una ranura tras 1 o más compases, y el clip sigue sonando. `Desact.` graba hasta que lo detengas.

## Grabación en bucle y tomas

Con `Grabación en bucle` activado, la grabación se repite sobre la región del bucle en modo Song, o sobre el patrón en modo Pattern. Desactivado, la grabación sigue de largo.

Cada pasada de una grabación de audio en bucle cae en la siguiente pista libre de la Playlist, y las pistas forman un grupo. Lo deciden dos interruptores del menú `Grabación en disco` del Mixer, ambos activados por defecto como en FL Studio: `Agrupar tomas grabadas en bucle` pone las pasadas siguientes en el grupo de la primera, y `Nombrar pistas de la playlist automáticamente` les da el nombre y el color de la pista de la primera pasada. Se aplican mientras `Crear clip de audio automáticamente` está activado. `Mezclar notas grabadas` decide qué suena al detener: desactivado silencia todas las pasadas, activado las reproduce todas. Haz clic derecho en una pista del grupo y elige `Crear comp con estas tomas` para montar una sola toma con las pasadas. `Tras grabar en bucle, solo suena la última pasada` en las opciones de grabación vuelve a una sola pista.

## Clic y cuenta previa

### El metrónomo

El botón de metrónomo de la barra de herramientas (o `Ctrl+M`) marca cada pulso mientras suena la canción. El primer pulso de cada compás suena dos semitonos más agudo.

Haz clic derecho en el botón para elegir el sonido: `Hi-hat`, `Tic`, `Bip`, `Cowbell` o `Pulso`. Si FL Studio está instalado, se usan sus propios samples de clic; si no, LYNX SHARE reproduce sonidos de la misma duración y nivel. El volumen está en `Opciones › Volumen del metrónomo`. El clic nunca forma parte de una exportación ni de un bounce.

Para enviar el clic solo a los auriculares, o a través de otro insert, abre `Opciones › Configuración de audio...` y ajusta `Pista del metrónomo` en la sección del Mixer. `---` es el Master.

En el diseño Clip-launch el mismo menú tiene también `Activar solo al grabar`.

Todavía no hay acento por pulso ni subdivisiones.

### La cuenta previa

Una cuenta previa te da compases de clic antes de que empiece la grabación, para que sientas el tempo.

1. Haz clic en el botón de cuenta previa, o haz clic derecho en él, y elige `1 compás`, `2 compases` o `4 compases` (o `Desact.`). `Ctrl+P` alterna entre desactivado y la última duración que elegiste.
2. Pulsa Grabar y luego Reproducir.
3. El clic suena durante la cuenta previa aunque el metrónomo esté desactivado, y después la grabación empieza justo en el siguiente compás. Una cuenta previa de 1 compás a 120 BPM en 4/4 son cuatro clics y 2 segundos.

La duración de la cuenta previa es exacta a la muestra, y la toma se coloca con exactitud, así que el audio grabado queda sobre la cuadrícula.

### El ajuste de la cuenta previa: tocar un poco antes

A menudo empiezas un pelo antes de tiempo. Con el ajuste activado, una nota tocada justo antes del primer pulso se mueve al primer pulso, en lugar de caer antes del inicio de la canción. Las notas tocadas durante la cuenta previa no se descartan.

Haz clic derecho en el botón de grabar y abre `Las notas tocadas justo antes del inicio van al inicio`:

| Opción | Una nota tocada hasta este tiempo antes del inicio se mueve al inicio |
|---|---|
| `Desactivado (mantener su tiempo real)` | no se mueve nada |
| `Nota de 1/32` | una fusa de 1/32 |
| `Nota de 1/16` | una semicorchea de 1/16 (por defecto) |
| `Nota de 1/8` | una corchea de 1/8 |
| `Nota de 1/4` | una negra |

Las notas más tempranas conservan su lugar real. En el modo Song, una nota tocada antes del inicio de la canción se descarta. En el modo Pattern, una nota más temprana ocupa su lugar en el bucle del patrón, como si el patrón hubiera sonado antes. Una nota que mantienes pulsada sobre el inicio termina al final del bucle. El ajuste se aplica solo a las notas, no al audio.

## Escucharte mientras grabas

Monitorizar significa oír la entrada (tu micrófono o guitarra) por los altavoces o los auriculares mientras tocas. Usa auriculares, o el micrófono oirá los altavoces.

### Elige cuándo la oyes

Cada insert del mixer tiene un ajuste de monitorización. Haz clic derecho en la caja de entrada del insert en el [Mixer](/wiki/mixer/) y mira en `Monitorizar entrada externa`:

| Modo | Oyes la entrada |
|---|---|
| `Desact.` | nunca |
| `Cuando está armado` | mientras el insert está armado. Es el valor por defecto de los inserts nuevos |
| `Auto (cuando está armado, no durante la reproducción)` | cuando el insert está armado y estás grabando o detenido, pero no mientras la canción suena sin grabar |
| `Act.` | siempre |

El comando `Monitorización de entrada sí/no (pista del mezclador seleccionada)` cambia el insert seleccionado entre `Act.` y su modo anterior. No tiene tecla por defecto; asígnale una en [Atajos](/wiki/shortcuts/) o ejecútalo desde la paleta de comandos. Un aviso te dice el nuevo modo. Los proyectos guardados antes de que `Cuando está armado` fuera el valor por defecto conservan su ajuste `Auto`.

Si el Master tiene una entrada y un insert con los mismos canales también, oirías la entrada dos veces. LYNX SHARE te avisa cuando lo configuras así.

### Mantén el retardo pequeño

Lo que oyes es la entrada después de pasar por los efectos del insert. Los efectos que necesitan tiempo para trabajar (algunos compresores, EQ de fase lineal, plugins con anticipación) añaden un retardo. Cantar con ese retardo es difícil.

Activa `Baja latencia al grabar (omite los efectos que añaden latencia en los inserts armados o monitorizados)`. Está en el menú de clic derecho del botón de grabar y en el menú del insert del Mixer, en `Grabación en disco`. Está desactivado por defecto. Mientras está activado:

- Un insert armado, o con la monitorización en `Act.`, omite los efectos que añaden latencia, así que oyes tu entrada con casi ningún retardo.
- Un efecto omitido muestra una luz ámbar. Pasa el ratón por encima y la ayuda dice cuántos milisegundos añade.
- Los efectos vuelven cuando desarmas el insert.

Esto cambia lo que oyes, no lo que se graba. Si la toma se captura después de los efectos (por ejemplo `Post efectos`), la toma sigue teniéndolos.

Reduce también el tamaño del búfer en `Opciones › Configuración de audio...` tanto como tu ordenador permita; mira [Configuración de audio](/wiki/audio-setup/). El interruptor de baja latencia de LYNX SHARE es un único interruptor global, no una marca por pista como en FL Studio.

## Punch y grabación en bucle

### Punch in y out: arregla una frase

El punch te permite reemplazar una parte de una toma sin tocar el resto. Reproduce la canción y solo se conserva el audio de dentro de una región.

1. Fija la región del bucle en la [Playlist](/wiki/playlist/) sobre la parte que quieres rehacer.
2. En el menú de clic derecho del botón de grabar, activa `Audio: punch in/out en la región del bucle (la reproduce entera, conserva solo la región)`. El botón de punch de la barra de herramientas hace lo mismo.
3. Opcional: ajusta `Audio: pre-roll (suena antes del punch-in o de la posición de inicio)` y `Audio: post-roll (suena tras el punch-out y luego se detiene)` en Off, 1, 2 o 4 compases. El pre-roll te deja oír la música antes de entrar.
4. Arma un insert, luego pulsa Grabar y Reproducir.

La canción suena hasta la región. El clip de audio que obtienes es exactamente la región, ni una muestra más, y la grabación se detiene sola tras el post-roll.

Los puntos de punch son los extremos de la región del bucle; todavía no hay marcadores de punch separados.

El punch y la grabación en bucle funcionan juntos: aplica punch a la región del bucle y activa `Grabación en bucle` para tener varios intentos de una frase; mira [Grabación en bucle y tomas](#loop-recording-and-takes). El interruptor `Cuenta previa` también se aplica; mira [Clic y cuenta previa](#click-and-count-in).

## Captura lo que acabas de tocar

Tocas por tocar en el teclado, sale algo genial y te das cuenta de que la grabación estaba desactivada. `Capturar MIDI` lo recupera. LYNX SHARE guarda las notas que tocas, así que no se pierden.

Ejecútalo desde la entrada `Capturar MIDI: las notas recién tocadas sin grabar, al patrón` del menú de clic derecho del botón de grabar, o pulsa `Ctrl+Shift+Alt+R`. Funciona con un teclado MIDI, el teclado del ordenador y el teclado táctil.

### Adónde van las notas

| Diseño | Las notas van a |
|---|---|
| Modo Pattern y Song | el patrón actual, donde las tocaste |
| [Diseño Clip-launch](/wiki/layouts/) con la cuadrícula de clips visible | la pista armada (o la pista seleccionada de la cuadrícula si no hay ninguna armada). Si esa pista reproduce un clip, las notas se añaden a él. Si no, empieza un clip nuevo en la ranura de la escena seleccionada y se lanza al instante |

Un aviso dice cuántas notas se capturaron, o `nothing to capture (play some notes first, without recording)`. Un solo `Ctrl+Z` deshace toda la captura.

### Tempo en la cuadrícula de clips

Si el transporte está detenido cuando capturas en la cuadrícula de clips, LYNX SHARE lee el tempo de la frase que tocaste, como hace Ableton Live. Necesita al menos tres notas; con menos, se mantiene el tempo del proyecto. En los modos Pattern y Song el tempo nunca cambia.

### Conviene saber

- `Capturar automatización` (en el mismo menú) hace lo mismo con los movimientos de potenciómetros y faders que acabas de hacer: se convierten en automatización.

## Haz el comp de la mejor toma

Hacer un comp significa construir una buena interpretación a partir de varias tomas. Canta una estrofa cuatro veces y quédate con la mejor línea de cada pasada. LYNX SHARE lo hace con carriles de tomas, y el resultado es una pista de audio normal.

### Pon las tomas en carriles

Graba con `Grabación en bucle` activado (mira [Grabación en bucle y tomas](#loop-recording-and-takes)). Cada pasada cae en su propia pista de la Playlist, y las pistas forman un grupo. Haz clic derecho en una de ellas y elige `Crear comp con estas tomas`.

Aparece una nueva pista de comp sobre el grupo. Al principio reproduce la última pasada. Las pistas del grupo se convierten en carriles de tomas, con nombres como `Vocal (take 1)`, `Vocal (take 2)`, y quedan silenciadas: solo suena la pista de comp. El comando está en gris cuando el grupo no tiene audio o ya tiene un comp.

### Elige fragmentos: dos maneras

Usa la que te resulte mejor. Las dos hacen lo mismo.

- **Barrer.** Arrastra por el cuerpo de un clip de un carril de toma, sobre la parte que te gusta. El rango se muestra mientras arrastras, y pasa a la pista de comp al soltar. Mantén `Alt` para arrastrar sin ajuste a la cuadrícula. Los bordes del clip y `Ctrl` conservan sus funciones habituales (cambiar tamaño, copiar).
- **Seleccionar y luego enviar.** Haz una selección de tiempo en la Playlist, haz clic derecho en el carril de toma y elige `Pasar la selección de tiempo al comp`. El tiempo seleccionado pasa al comp, sea cual sea el carril del clip en el que hagas clic.

Barrer una parte de un carril donde esa toma no tiene clip de audio borra el comp ahí. Cada barrido es un paso de deshacer, así que `Ctrl+Z` deshace una mala elección.

### Uniones sin clics

Donde el comp pasa de una toma a otra, los dos fragmentos se solapan 5 ms con un crossfade de potencia constante (las dos ganancias siguen un seno y un coseno), así que no hay clic. Si una toma no tiene audio después del cambio, el fundido se acorta para ajustarse.

### Escucha una toma

Cada carril de toma tiene un pequeño botón de audición a la izquierda de su fila de pista. Haz clic y ese carril suena en lugar del comp. Haz clic de nuevo para volver. Solo se puede auditar un carril a la vez, y no se guarda nada con ello.

### Terminar

Cuando estés satisfecho, haz clic derecho en una pista del grupo y elige `Consolidar comp (conserva lo que suena, quita las pistas de tomas)`. La pista de comp conserva sus clips y los carriles desaparecen. Hasta entonces puedes cambiar de opinión.

Los fragmentos del comp son clips de audio normales, así que se guardan en `.lynx` y `.flp` como cualquier otro clip. Escribir los carriles de tomas de vuelta a `.als` todavía no está hecho, así que un set exportado contiene el comp solo como clips.

## Dónde se guardan las grabaciones

- Un proyecto guardado conserva sus tomas en `Audio/Recorded`, junto al archivo del proyecto.
- Un proyecto sin guardar graba en `LYNX/Recordings` dentro de tu carpeta Música.
- Las tomas son archivos WAV a la frecuencia de muestreo del dispositivo de audio, de 16 bits, 24 bits o 32 bits flotante. El formato (`Formato de archivo`) y los nombres de las tomas se fijan en `Grabación` dentro de `Opciones › Configuración de audio...`.
- `Abrir carpeta de grabaciones` está en el menú de clic derecho del botón de grabar. `Archivo › Eliminar grabaciones sin usar y guardar...` elimina las tomas que el proyecto ya no usa.

## Conviene saber

- Un insert armado sin entrada no graba nada. LYNX SHARE te lo dice y señala la caja de entrada.
- La grabación se niega a empezar cuando el disco tiene menos de 30 segundos de espacio, y avisa por debajo de 10 minutos.
- `Opciones › Grabar audio de entrada` graba los dos primeros canales de entrada en un insert nuevo cuando no hay nada armado.
- En macOS el sistema pide acceso al micrófono la primera vez que grabas.
- Si LYNX SHARE se cierra durante la grabación, el siguiente arranque ofrece poner en la Playlist las tomas recuperadas.

## Relacionado

- [Configuración de audio](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automatización](/wiki/automation/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Solución de problemas](/wiki/troubleshooting/)
- [Tocar un sintetizador de hardware](/wiki/hardware-synth/)
- [Consejos de rendimiento](/wiki/performance-tips/)
