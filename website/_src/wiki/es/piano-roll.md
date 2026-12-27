---
source: a2d7cec7b3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![El Piano Roll](/assets/img/pianoroll.webp)

El Piano Roll muestra las notas de un canal en el patrón actual, con un teclado a la izquierda y un carril para valores por nota abajo. Pulsa `F7` para mostrarlo u ocultarlo, o elige `Piano Roll` en el menú de un canal en el [Channel Rack](/wiki/channel-rack/).

La caja de canal de la barra de herramientas elige qué canal editas. Los canales que tienen notas en este patrón están marcados. La rueda sobre la caja recorre los canales con notas, `Ctrl`+rueda recorre todos.

## Escribir unas notas

1. En el Channel Rack, haz clic derecho en el nombre de un canal y elige `Piano Roll`.
2. Pulsa `P` para el Lápiz.
3. Haz clic en la cuadrícula para añadir una nota. Mantén el botón pulsado y arrastra para colocarla.
4. Arrastra el final de la nota para alargarla o acortarla.
5. Haz clic derecho en una nota para eliminarla.
6. Pulsa `Space` para oír el patrón.

## Herramientas

![La barra de herramientas del Piano Roll con la caja de canal, las herramientas y la caja de ajuste](/assets/img/wiki/pianoroll-tools.webp)

Cada herramienta tiene una tecla de letra. Las letras funcionan mientras el piano del teclado del ordenador (`Ctrl+T`) está desactivado.

| Herramienta | Tecla | Qué hace |
|---|---|---|
| Lápiz | `P` | Un clic añade una nota, arrastrar la coloca |
| Pincel | `B` | Arrastrar pinta una tanda de notas. Con `Shift`, una a una |
| Pincel de batería | `N` | Un golpe por celda de la cuadrícula en la tecla bajo el ratón |
| Borrador | `D` | Clic o arrastrar elimina |
| Silenciar | `T` | Clic o arrastrar silencia o reactiva notas |
| Cuchilla | `C` | Arrastra una línea para cortar a través de las notas; un clic corta en ese punto |
| Lazo | `E` | Arrastrar dibuja un cuadro de selección. `Shift` añade, o quita cuando la primera nota que toca ya está seleccionada |
| Zoom | `Z` | Un clic acerca, arrastrar un rango hace zoom a él, clic derecho aleja |
| Escuchar | `Y` | Clic o arrastrar reproduce las notas bajo el cursor |

## Trabajar con notas

- Arrastra una nota para moverla. `Shift`+arrastrar hace una copia.
- Arrastra el final de una nota para cambiar su tamaño. También se puede arrastrar el principio, con el final en su sitio.
- El clic derecho elimina una nota, con cualquier herramienta.
- Haz doble clic en una nota para abrir sus propiedades.
- `Alt`+rueda sobre una nota cambia su velocidad.
- `Ctrl`+arrastrar selecciona. `Ctrl`+clic selecciona una nota sola, y `Ctrl+Shift`+clic la añade a la selección o la quita, como en FL Studio 2026.
- `Shift también selecciona con la herramienta Dibujar, y solo añade (LYNX)` en el menú View (desactivado por defecto) hace que `Shift`+arrastrar con el Lápiz dibuje un cuadro de selección y que `Shift`+clic seleccione una nota.
- Mantén `Alt` mientras arrastras para ignorar el ajuste. `Backspace` desactiva y activa el ajuste.
- Con varias notas seleccionadas, el tirador de estiramiento las estira o las comprime en el tiempo.

## Teclado y regla

Haz clic en una tecla del teclado para oírla. Cuanto más a la derecha de la tecla, más fuerte. `Ctrl`+clic en una tecla selecciona sus notas. Arrastrar con el botón central en el teclado hace las teclas más altas o más bajas. También lo hace la rueda de zoom vertical, el pequeño cuadrado al final de la barra de desplazamiento del tiempo: arrástrala hacia arriba o abajo, o usa la rueda del ratón sobre ella.

`Ver › Estilo del teclado` en el menú del Piano Roll elige entre `Teclas planas` y `Teclas de piano (líneas entre las teclas blancas)`, que dibuja un teclado tradicional.

Haz clic en la regla para fijar la posición. `Ctrl`+arrastrar, arrastrar con el botón derecho o doble clic y arrastrar en la regla selecciona las notas de un rango de tiempo. `Shift`+arrastrar mueve el rango, y arrastrar con el botón derecho cuando ya hay un rango mueve su borde más cercano. `Ctrl`+rueda hace zoom y `Shift`+rueda desplaza.

## Barra de herramientas

| Ajuste | Qué hace |
|---|---|
| Ajuste | "Main" sigue el ajuste de la barra de herramientas principal, o elige uno para esta ventana. |
| Acorde | Al hacer clic se crea el acorde elegido, con la nota pulsada como fundamental. `Shift+N` vuelve a las notas sueltas. La misma lista es `Sello de acorde` en el menú del Piano Roll. |
| Escala | Resalta las notas de una escala. Un botón aparte ajusta a la escala elegida las notas nuevas y movidas, y el MIDI entrante. Las notas movidas se mueven entonces por pasos de escala, de modo que un acorde se queda en la escala, y `Shift+Up` y `Shift+Down` mueven un paso de escala. |
| Slide (`S`) | Las notas nuevas son notas slide. Las notas del mismo color que están sonando se deslizan hacia ellas (glide 808). Un plugin alojado tiene una sola rueda de pitch, así que allí se doblan todas las notas que suenan. |
| Notas fantasma (`Alt+V`) | Muestra las notas de los otros canales detrás de las tuyas. |
| Color de nota | Las notas nuevas reciben este color. Hay 16. |
| Seguir | La vista se desplaza con el cursor de reproducción mientras suena el patrón. |
| Caja de carril | Elige qué edita el carril de abajo: Velocity, Pan, Fine pitch, Release, Mod X, Mod Y, Chance o Velocity range. |

## Step edit: introducir las notas una a una

Step edit te permite escribir una línea nota a nota desde un teclado MIDI, sin presión sobre tu sentido del tiempo. Es bueno para líneas de bajo y acordes.

1. Selecciona un canal y el patrón en el que quieres escribir.
2. Activa `Edición por pasos`, con `Ctrl+E`, el botón de la barra de herramientas o el menú de clic derecho del botón de grabar. El transporte debe estar detenido.
3. Toca una tecla. La nota se escribe en la posición, con un paso de duración.
4. Suelta la tecla. La posición avanza un paso, y el cursor del Piano Roll muestra dónde irá la siguiente nota.

Para escribir un acorde, mantén las teclas pulsadas a la vez. Todas caen en el mismo paso, y la posición avanza cuando se han soltado todas las teclas.

Tocar la misma tecla otra vez en el mismo paso reemplaza la nota, así que es fácil corregir una nota equivocada. Mientras suena la canción, step edit se aparta y toma el control la grabación normal.

### ¿Cuánto dura un paso?

Un paso es el ajuste principal de la barra de herramientas, como en FL Studio. Elige `1/16` y cada nota dura una semicorchea, y la posición avanza una semicorchea cada vez. Si el ajuste principal no tiene un tamaño propio (por ejemplo, ninguno), se usa en su lugar la cuadrícula del Piano Roll.

### Lo que aún no está

- No se puede introducir un silencio. Las teclas del teclado numérico de FL Studio que saltan un paso o retroceden uno todavía no están en LYNX SHARE. Para dejar un hueco, desactiva step edit, haz clic en la regla para mover la posición y vuelve a activarlo.
- No hay teclas para la duración de la nota ni para ligaduras. Cambia la duración de una nota después, en el Piano Roll.

Consulta también [Grabar notas](/wiki/recording/#recording-notes).

## Probabilidad y rango de velocity

Cada nota tiene una Chance y un Velocity range. Chance es cuán probable es que la nota suene cada vez que le toca. Velocity range deja que su velocity varíe entre la velocity de la nota y esa velocity más el rango. Elige `Probabilidad` o `Rango de velocidad (LYNX)` en la caja de carril para editarlos. `Herram. › Probabilidad (LYNX)` en el menú del Piano Roll agrupa las notas seleccionadas para que suenen todas o solo una de ellas, y tiene `Restablecer probabilidad y rango de velocidad`.

## Herramientas de notas

El menú `Herram.` del Piano Roll abre las herramientas de notas de FL Studio como diálogos. Actúan sobre las notas seleccionadas, o sobre todas las notas cuando no hay ninguna seleccionada. Algunas de ellas:

| Herramienta | Tecla | Qué hace |
|---|---|---|
| Limit | `Alt+K` | Mueve las notas por octavas hasta un rango de teclas y luego las limita. Bajo `Restricción de tonalidad / escala` mantiene las notas en una tecla base y uno de los acordes o escalas de FL Studio, con `Ajuste` en `Arriba`, `Abajo` o `Alternar`. `Envolver hacia arriba / abajo` y `Transponer` fijan a dónde van las notas fuera del rango |
| Flip | `Alt+Y` | `Invertir horizontalmente` refleja las notas en el tiempo. Con `Conservar los tiempos de inicio`, activado al principio, los tiempos de inicio se reflejan y las notas conservan su duración. `Invertir verticalmente` refleja las teclas alrededor del centro de su rango |
| Randomize | `Alt+R` | Cambios aleatorios de velocity, pan, afinación fina, tiempo y duración, y de Mod X, Mod Y y release |
| Scale levels | `Alt+X` | Escala el nivel de una nota desde el inicio hasta el final de la selección, con `Desplazamiento`, `Centro` (el valor alrededor del que escala) y `Tensión` |
| LFO | `Alt+O` | Escribe una forma de LFO en el nivel de una nota. Haz clic derecho en un deslizador `Periodo` para ver una lista de 1 paso a 512 pasos |

![El Chopper del Piano Roll: un patrón de troceado, Time mul y los niveles que pone a las notas nuevas](/assets/img/wiki/chopper.webp)

## Acordes

- **Sello de acordes.** La casilla `Sello de acorde` de la barra de herramientas elige un acorde. Cada clic del Lápiz escribe entonces el acorde entero en la tecla pulsada. `Sello de acorde: la tecla pulsada es la nota superior`, en el menú del Piano roll, lo construye hacia abajo. `Shift+N` vuelve a notas sueltas.
- **Ayudante de acordes (LYNX).** Selecciona un acorde y elige `Herram. › Asistente de acordes...` en el menú del Piano roll. La ventana muestra la tonalidad que sugiere el acorde, las tonalidades relacionadas y los acordes que prestan, de los más comunes a los menos. Apunta a un acorde para oír el paso y haz clic en él para añadirlo después de la selección.
- **Carril de acordes (LYNX).** `Chord lane (LYNX)` en el menú `Ver` de la Playlist muestra los acordes de la canción sobre las pistas. Haz doble clic en el carril para añadir un acorde, o clic derecho para `Detectar acordes a partir de las notas` y `Detectar acordes del clip de audio seleccionado`. El menú de un clip de audio también tiene `Detectar acordes para la pista de acordes`.

## Herramientas MIDI y scripts

`Herram. › Herramientas MIDI...` en el menú del Piano Roll abre un panel con Arpeggiate, Chop, Connect, Ornament, Quantize, Recombine, Span, Strum, Time Warp y Velocity Shaper.

La columna `Scripts` del menú `Herram.` lista los scripts del Piano Roll: los propios de LYNX SHARE y los archivos `.pyscript`, incluidos los de las carpetas de scripts de FL Studio si FL Studio está instalado. `Abrir la carpeta de scripts...` abre la carpeta para tus propios scripts, y `Ejecutar de nuevo el último script` repite el último.

## Teclas

| Comando | Tecla | Qué hace |
|---|---|---|
| Seleccionar todo | `Ctrl+A` | Selecciona todas las notas |
| Deseleccionar | `Ctrl+D` o `Esc` | Borra la selección |
| Copiar, cortar, pegar | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copia, corta o pega notas |
| Duplicar | `Ctrl+B` | Duplica la selección |
| Eliminar | `Del` | Elimina la selección |
| Transponer | `Shift+Up` / `Shift+Down` | Mueve la selección un semitono |
| Transponer una octava | `Ctrl+Up` / `Ctrl+Down` | Mueve la selección una octava |
| Empujar | `Shift+Left` / `Shift+Right` | Mueve la selección un paso de la cuadrícula |
| Desplazar | `Up` / `Down` / `Left` / `Right` | Desplaza la vista. Con el extra de LYNX `Las flechas mueven la selección sin Mayús (LYNX)`, y en los diseños Clip-launch y Simple, mueven la selección |
| Cuantización rápida | `Ctrl+Q` (`⌥⌘Q` en macOS) | Cuantiza inicios y duraciones |
| Cuantizar inicios | `Shift+Q` | Cuantiza solo los inicios |
| Trocear | `Ctrl+U` | Trocea las notas según la cuadrícula |
| Unir | `Ctrl+G` | Une notas que se tocan |
| Legato | `Ctrl+L` | Hace que cada nota dure hasta la siguiente |
| Silenciar, reactivar | `Alt+M` / `Shift+Alt+M` | Silencia o reactiva la selección |
| Importar MIDI | `Ctrl+M` | Importa un archivo MIDI a este canal |
| Exportar MIDI | `Ctrl+Shift+M` | Exporta el patrón como archivo MIDI |
| Zoom | `PageUp` / `PageDown` | Acerca o aleja |

Las herramientas de notas (Arpeggiate, Strum, Flip, Randomize, Quantize, Chop y otras) abren diálogos. Sus teclas están en la página [Atajos](/wiki/shortcuts/).

## Conviene saber

- El Piano Roll muestra un canal en un patrón. Si cambias el patrón actual, muestra las notas de ese patrón.
- Las letras de herramienta no hacen nada mientras el piano del teclado del ordenador (`Ctrl+T`) está activado.
- El clic derecho elimina con cualquier herramienta, así que no hace falta cambiar al Borrador para una sola nota.
- Aquí `S` es el interruptor Slide. En la Playlist la misma letra es la herramienta Slip.
- Las notas que no son pasos simples (otras teclas, notas más largas, slides) hacen que la fila del canal en el Channel Rack muestre una miniatura en lugar de botones de paso.

## Relacionado

- [Channel Rack](/wiki/channel-rack/)
- [Playlist](/wiki/playlist/)
- [Atajos](/wiki/shortcuts/)
- [Formatos de archivo](/wiki/file-formats/)
