---
source: a78af7eb3d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La Playlist con clips en pistas](/assets/img/playlist.webp)

La Playlist es donde los patrones se convierten en una canción. Contiene tres tipos de clips en sus pistas: clips de patrón, clips de audio y clips de automatización. Pulsa `F5` para mostrarla u ocultarla, y `Enter` para maximizarla o restaurarla.

El transporte tiene dos modos. El modo Patrón reproduce el patrón actual en bucle. El modo Canción reproduce la Playlist. Pulsa `L` para cambiar.

## Colocar un patrón en la canción

1. Pulsa `F5` para mostrar la Playlist.
2. En el panel Selector, haz clic en un patrón. El Selector lista los patrones, el audio y la automatización del proyecto, y el que pulses pasa a ser la fuente de clips.
3. Pulsa `P` para el Lápiz.
4. Haz clic en una pista para colocar el clip. Mantén el botón pulsado y arrastra para posicionarlo.
5. Pulsa `B` para el Pincel y arrastra a lo largo de una pista para pintar clips uno tras otro.
6. Pulsa `L` para el modo Canción y luego `Space` para reproducir.

Se pueden arrastrar archivos de audio desde el [Browser](/wiki/browser/) a la Playlist. `Ctrl+V` también pega archivos de audio o MIDI que copiaste en el Explorador, el Finder o un gestor de archivos de Linux, en el cursor de reproducción y en la pista seleccionada (`Ctrl+V pastes files copied in the file manager (LYNX)`, activado por defecto). `Archivo › Importar › Archivo de audio...` también coloca archivos ahí.

## Herramientas

![La barra de herramientas de la Playlist con el cuadro de arreglo, las herramientas y el cuadro de ajuste](/assets/img/wiki/playlist-tools.webp)

Las letras funcionan mientras el piano del teclado de escritura (`Ctrl+T`) está desactivado.

| Herramienta | Tecla | Qué hace |
|---|---|---|
| Lápiz | `P` | El clic coloca el clip del Selector |
| Pincel | `B` | Arrastrar pinta clips uno tras otro |
| Borrador | `D` | El clic o arrastrar elimina |
| Silenciar | `T` | El clic o arrastrar silencia o activa clips |
| Cuchilla | `C` | Arrastra una línea para cortar a través de los clips, el clic corta en ese punto |
| Lazo | `E` | Arrastrar dibuja un cuadro de selección. `Shift` añade, o quita cuando el primer clip que toca ya está seleccionado |
| Zoom | `Z` | El clic acerca, arrastrar un rango hace zoom a él, el clic derecho aleja |
| Escuchar | `Y` | El clic o arrastrar reproduce desde ese punto |
| Deslizar | `S` | Arrastrar desliza el contenido del clip dentro del clip |

## Trabajar con clips

- Arrastra un clip para moverlo. `Shift`+arrastrar hace una copia.
- Arrastra el final de un clip para cambiar su tamaño. Arrastrar el inicio lo recorta mientras el contenido se queda en su sitio.
- El clic derecho elimina un clip. `Ctrl`+arrastrar selecciona. En el diseño Patrón, `Ctrl`+clic selecciona un clip solo y `Ctrl+Shift`+clic lo añade a la selección o lo quita, como en FL Studio 2026. Los diseños Clip-launch y Simple mantienen `Ctrl`+clic para eso.
- Haz doble clic en un clip para abrirlo.
- El botón de la esquina superior izquierda de un clip abre el menú del clip (hacer único, renombrar y colorear, trocear, y para audio: tono, ajustar al tempo, invertir).
- El menú de un clip de audio sigue la disposición de FL Studio en dos columnas. La columna izquierda tiene la sección `Clip de audio` (`Preescucha`, `Silenciado`, `Renombrar y colorear...`, `Cambiar color...`, `Color aleatorio`, `Cambiar icono...`, `Seleccionar canal de origen`, `Configuración del canal`, `Hacer único`, `Seleccionar todos los clips similares`, `Delete`, `Propiedades...`) y la sección `Región` (`Seleccionar región`, `Trocear`). La columna derecha tiene `Sample` (`Hacer único como muestra`, `Editar muestra`, `Extraer stems del sample`, `Detectar tempo`, `Ajustar al tempo`), `Automatización` (`Automatizar › Paneo` o `Volumen`, `Fundido cruzado con`) y `Fundidos` (`Restablecer fundidos`). Los elementos propios de LYNX SHARE, como `Dividir aquí`, `Reversa`, `Normalizar` y `Convertir a MIDI`, van al final, bajo una línea.
- `Automatizar › Paneo` o `Volumen` crea un clip de automatización tan largo como el clip de audio, en su pista, para el pan o el volumen del ajuste Levels del canal.
- Mantén `Alt` al arrastrar para ignorar el ajuste.
- Los clips de audio tienen tiradores de fundido y una ganancia de clip que se arrastra hacia arriba o abajo. Haz clic derecho en un tirador de fundido para ver su menú, con `Crear fundido cruzado`. Haz clic derecho en el tirador de ganancia para `Restablecer ganancia` y `Normalizar`.
- `Shift+M` activa Stretch: cambiar el tamaño de un clip de audio entonces estira el audio en lugar de cortarlo.
- Para mantener en su sitio un punto del audio mientras estiras, haz clic derecho en el botón STRETCH y activa `Estirar desde la posición de la canción (LYNX)`. Pon la posición de la canción dentro del clip: un alfiler la muestra en la franja bajo el título del clip. Arrastra un pulso de esa franja hasta la línea de la cuadrícula que quieras, a cualquier lado del alfiler, o gira la rueda sobre ella.
- Con tanto zoom que un clip de audio muestra sus muestras, la línea que cruza su centro se atenúa para que la onda se lea sola. `Playlist › Ver › Línea central sobre los clips de audio` ofrece también la línea de FL Studio y ninguna línea.
- `Shift+Left` y `Shift+Right` mueven los clips seleccionados un paso de ajuste, `Shift+Up` y `Shift+Down` una pista. `Alt+Left` y `Alt+Right` los mueven un píxel de pantalla con el zoom actual, sin ajuste. Sin ningún clip seleccionado, se mueven todos los clips.
- `Hacer único como muestra` en el menú de un clip de audio da al clip un archivo nuevo con lo que sonaba, con su tono, estiramiento e inversión ya aplicados al audio.
- Un clip de audio con marcadores de warp los muestra como pequeñas banderas en su borde superior. Arrastra una bandera hacia un lado para mover el marcador.

### Cuando Auto-warp elige el tempo equivocado

Auto-warp lee el tempo primero del nombre del archivo (`loop_140bpm.wav`) y, si no, del audio. Solo con el audio puede dar con un tempo relacionado en lugar del correcto: la mitad o el doble (70 en lugar de 140 BPM), o dos tercios o tres medios (un shuffle leído como recto). El clip suena entonces el doble de rápido, la mitad de rápido o descompasado. Para arreglarlo, abre el clip en el editor de audio (`Editar muestra` en el menú del clip), activa `Marcadores de warp › Mostrar marcadores de warp` en su menú y haz clic derecho en el carril de warp sobre la onda, en el primer tiempo fuerte. Los mismos comandos están en `Marcadores de warp`:

- `Warp from here (start at … BPM)` vuelve a hacer el warp empezando por el tempo del proyecto. Pon antes el tempo del proyecto en el tempo real del loop cuando lo sepas.
- `Warp … BPM from here` coloca los marcadores directamente al tempo del proyecto, sin análisis. Úsalo para un loop tocado con clic.
- `Warp as …-bar loop` ajusta todo el archivo a ese número de compases. Úsalo para un loop que dura exactamente 1, 2, 4 u 8 compases.
- `Fijar 1.1.1 aquí` mueve el inicio del compás al marcador cuando el tempo es correcto pero el clip empieza medio tiempo desplazado.

`Quitar todos los marcadores de warp` y `Ctrl+Z` devuelven el clip a como estaba.

## Menús Edit y Select

El menú de la Playlist tiene un submenú `Editar` y uno `Seleccionar`. `Editar` contiene los comandos de clips: cortar, copiar y pegar, `Desplazar a la izquierda`, `Desplazar a la derecha`, `Desplazar arriba`, `Desplazar abajo`, `Hacer único`, `Hacer único como muestra`, `Insertar espacio`, `Eliminar espacio`, los comandos de unión y las opciones de fundido. `Seleccionar` tiene `Seleccionar por la fuente seleccionada` (`Shift+C`), `Invertir selección` (`Shift+I`), `Deseleccionar` (`Ctrl+D`), los clips silenciados y los que se solapan, y `Lazo mágico`. Con `Lazo mágico` activado, mueve el ratón en un bucle alrededor de los clips, sin pulsar ningún botón, para seleccionarlos.

## Pistas

En la cabecera de una pista, el clic selecciona, `Ctrl`+clic añade o quita, `Shift`+clic selecciona un rango y el clic derecho abre el menú de la pista. `Shift`+rueda mueve la pista hacia arriba o abajo. La luz de la pista la silencia (clic) o la pone en solo (`Ctrl`+clic o clic derecho). Arrastra el separador entre dos pistas para cambiar el tamaño de una, o `Shift`+arrastrar para cambiar el de todas.

Un arrastre simple en la cabecera de una pista mueve la pista hacia arriba o abajo, con su grupo; arrastrada a la derecha o a la izquierda, entra en un grupo o sale de él. Es `Arrastrar la cabecera de una pista mueve la pista (LYNX)` en Settings › LYNX extras, activado por defecto. FL Studio no hace nada con ese arrastre, y con el extra desactivado solo `Alt`+arrastrar mueve una pista. `Alt+Up` y `Alt+Down` mueven las pistas seleccionadas.

Con `Vincular pistas de la Playlist a pistas del Mixer` activado, el silencio de una pista y el interruptor de su pista del mixer van juntos: silenciar uno silencia el otro, así que ambos muestran siempre el mismo estado.

`Ver` en el menú de la Playlist elige qué muestran los encabezados de pista: `Mostrar controles en las pistas de audio`, `Mostrar niveles en las pistas de audio` y `Mostrar niveles en las pistas de instrumento`.

`Modo de pista` en el menú de la pista convierte una pista en `Sin asignar`, `Pista de audio` o `Pista de instrumento`, como en FL Studio. `Pista de audio` lista primero `Nueva(s) pista(s) del Mixer` y luego cada insert del mixer por número y nombre. La elección se aplica a todas las pistas seleccionadas. `Pista de instrumento` tiene `Usar un canal existente`, `Más plugins...` y la lista de instrumentos del Channel rack.

El `+` de arriba a la izquierda de las cabeceras de pista abre las mismas opciones para una pista nueva: `Añadir pista de audio`, `Más plugins...` y los instrumentos. Un clic derecho en `+` añade de inmediato una pista de audio.

## Pattern Blocks

Con `Bloques de patrón (proyecto actual)` activado en el menú de la Playlist, una sección bajo las pistas tiene una fila por patrón. Ahí, el Lápiz coloca un bloque y lo arrastra a lo largo de su fila, el Pincel pinta bloques y el Borrador los elimina. El clic derecho borra con cualquier herramienta.

## Regla, bucle y marcadores

- Haz clic en la regla para fijar la posición de la canción.
- Arrastrar con el botón derecho, `Ctrl`+arrastrar o doble clic y arrastrar en la regla crea una selección de tiempo, que es también el bucle. `Shift`+arrastrar la mueve.
- `Ctrl+Ins` inserta la longitud de la selección de tiempo en todas las pistas, `Ctrl+Del` la quita.
- `Alt+T` añade un marcador. Haz clic en un marcador para saltar a él.
- `Ctrl`+rueda hace zoom, `Alt`+rueda cambia la altura de las pistas.
- La banda sobre la regla muestra toda la canción. Arrástrala para desplazarte, o arrastra los bordes de su ventana para hacer zoom. Un clic simple ahí no hace nada, así que un clic pensado para la regla no puede mover la vista.

### Marcadores de archivo en clips de audio

Un archivo WAV puede llevar marcadores que otro programa puso en él, como puntos de cue, regiones con nombre, un bucle e información de tempo. LYNX SHARE los lee cuando el archivo es un `.wav`:

- **Los puntos de cue** se muestran como pequeñas banderas en la parte superior del clip de audio con una línea fina a lo largo del clip: naranja para un marcador, azul para el inicio de una región y un azul más oscuro para su final. Sus nombres vienen del archivo. Apunta a una bandera y la barra de ayuda la nombra.
- **Las regiones** son puntos de cue con una duración. Haz clic derecho en el clip y abre `Región › Seleccionar región`: la lista tiene `Completo` y cada punto de cue por su nombre, y al elegir uno se selecciona esa parte del clip.
- `Copiar los marcadores del archivo a la Playlist` en el menú del clip añade los marcadores del archivo a los marcadores propios de la Playlist (`Alt+T` añade uno a mano).
- El **bucle** del archivo (el primero de su bloque `smpl`) se convierte en el bucle del sample. Su información de **tempo** (los tiempos `acid`) y el número de cortes de FL también se leen.

Cuando exportas un WAV, las casillas `Información de tempo`, `Marcadores de bucle` y `Marcadores de la playlist` de la ventana de exportación los escriben de vuelta en el archivo: los marcadores de la Playlist como puntos de cue con sus nombres, el bucle y el tempo. Mira [Exportación](/wiki/exporting/).

Lo que no se lee: los marcadores de otros tipos de archivo (AIFF, FLAC, MP3 y demás), de archivos WAV cuyo nombre no termina en `.wav`, o de archivos WAV de 64 bits (RF64); ni la referencia de tiempo de emisión ni los datos `iXML`. Esos archivos suenan, pero sin sus marcadores.

## Automatización

Haz clic derecho en un control o fader y elige `Crear clip de automatización`. El clip aparece en la Playlist. Con el Lápiz, arrastra sus puntos y haz clic en la curva para añadir uno. Los carriles de automatización bajo las pistas son opcionales y están desactivados por defecto. Consulta [Automatización](/wiki/automation/).

Haz clic derecho en un punto para ver su menú. Su lista `Modo` tiene los 13 modos de curva de FL Studio para el segmento que termina en ese punto: `Suavizar`, `Retención`, tres curvas simples, tres curvas dobles, `Media senoidal`, `Escalera`, `Escalera suave`, `Pulso` y `Onda`. Un punto nuevo toma el modo usado en último lugar. Los modos se leen y se escriben en los archivos .flp.

## Arreglos

El cuadro de arreglo de la barra de herramientas cambia entre arreglos. Un proyecto puede tener varios.

## Teclas

| Comando | Tecla | Qué hace |
|---|---|---|
| Seleccionar todo | `Ctrl+A` | Selecciona todos los clips |
| Copiar, cortar, pegar | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copia, corta o pega clips |
| Duplicar | `Ctrl+B` | Duplica la selección |
| Eliminar | `Del` | Elimina los clips seleccionados |
| Eliminar con desplazamiento | `Shift+Del` | Elimina los clips seleccionados y cierra los huecos |
| Edición con desplazamiento | `Shift+S` | Activa o desactiva la edición con desplazamiento |
| Silenciar, activar | `Alt+M` / `Shift+Alt+M` | Silencia o activa los clips seleccionados |
| Desplazar clips | `Shift+Left` / `Shift+Right` | Mueve los clips seleccionados un paso de ajuste |
| Desplazar a otra pista | `Shift+Up` / `Shift+Down` | Mueve los clips seleccionados una pista |
| Empujar clips | `Alt+Left` / `Alt+Right` | Mueve los clips seleccionados un píxel de pantalla, sin ajuste |
| Mover pistas | `Alt+Up` / `Alt+Down` | Mueve las pistas seleccionadas hacia arriba o abajo |
| Cortar | `Ins` | Corta el clip bajo el ratón en la línea de cuadrícula más cercana |
| Hacer único | `Ctrl+Shift+V` | Hace únicos los clips seleccionados |
| Fusionar | `Ctrl+G` | Fusiona clips de patrón |
| Stretch | `Shift+M` | Activa Stretch al cambiar el tamaño de clips de audio |
| Insertar tiempo | `Ctrl+Ins` | Inserta la longitud de la selección de tiempo en todas las pistas |
| Eliminar tiempo | `Ctrl+Del` | Quita la selección de tiempo en todas las pistas |
| Añadir marcador | `Alt+T` | Añade un marcador |
| Zoom | `PageUp` / `PageDown` | Acerca o aleja |
| Ajustar zoom | `Shift+4` | Hace zoom para mostrar todo |
| Maximizar | `Enter` | Maximiza o restaura la Playlist |

## Conviene saber

- La Playlist solo se oye en el modo Canción. En el modo Patrón, `Space` reproduce el patrón actual, sea lo que sea lo que haya en las pistas.
- `Ver › Diseño › Lanzamiento de clips (Ableton Live)` añade una cuadrícula de clips y escenas junto a la Playlist. Es opcional. Consulta [Disposiciones](/wiki/layouts/).
- Con varios clips de automatización superpuestos en un mismo control, la elección de cuál suena puede diferir de la de FL Studio (notas de la versión 0.1.25).
- Como en FL Studio, un patrón suena desde un solo clip a la vez. Cuando empieza un clip posterior del mismo patrón, en cualquier pista, el clip anterior deja de iniciar notas desde ahí. Los clips de patrones distintos suenan juntos. Esto vale en proyectos nuevos y en proyectos de FL Studio. Un proyecto .lynx guardado antes de la 0.1.27 sigue tocando cada clip completo.
- Un tempo movido por un controlador MIDI vinculado no cambia el tamaño de los clips de audio.
- En Linux, el video necesita FFmpeg.

## Relacionado

- [Channel Rack](/wiki/channel-rack/)
- [Automatización](/wiki/automation/)
- [Grabación](/wiki/recording/)
- [Exportación](/wiki/exporting/)
- [Disposiciones](/wiki/layouts/)
- [Modos de stretch y warp](/wiki/stretch-and-warp-modes/)
