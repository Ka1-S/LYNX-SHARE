---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Cada canal del [Channel rack](/wiki/channel-rack/) tiene una ventana de ajustes. Una franja en la parte superior contiene los controles propios del canal. Las pestañas a la izquierda de la franja eligen una página: la página del instrumento, `Ajustes de envolvente / instrumento` para el Sampler y el sintetizador, y `Funciones varias`, la página de la llave inglesa. Cada canal tiene una sola ventana. Su título es el nombre del canal con su insert del Mixer entre corchetes.

## Ábrela

- Haz clic en el botón con el nombre del canal en el Channel rack. Haz clic de nuevo para cerrar la ventana.
- Haz clic derecho en el nombre del canal. Un canal Sampler tiene `Configuración del sampler (tono, envolvente, reversa)...`, el sintetizador tiene `Configuración del sintetizador (osciladores, envolvente, filtro)...` y los demás canales con ventana tienen `Configuración del canal...`.
- `Funciones varias (polifonía, grupos de corte, arpegiador)...` en el mismo menú abre la ventana en su página `Funciones varias`. Funciona con todos los canales.
- Suelta un sample en el rack: se abre la ventana del nuevo canal. Mantén `Alt` al soltar para dejarla cerrada.

Un canal con un plugin alojado abre en su lugar la ventana propia del plugin. En un canal así, `Funciones varias...` abre una ventana con la página `Funciones varias` solamente.

`Ver › Alinear todos los editores de canal` (`Shift+F12`) mueve todas las ventanas de canal abiertas al lugar de la que tiene el foco. En los diseños de lanzamiento de clips y Simple, el elemento está en `Ver › Ventanas y herramientas`.

## La franja de cabecera

| Parte | Qué hace |
|---|---|
| `ACT.` | Activa o desactiva el canal (silencio) |
| `PAN` | El paneo del canal |
| `VOL` | El volumen del canal |
| `TONO` | Afina el canal dentro del rango que fija RANGE. El valor se muestra en cents |
| `RANGO` | Cuántos semitonos alcanza el mando PITCH en cada sentido, de 0 a 48. El valor por defecto es 2 |
| `TRACK` | El insert del Mixer por el que suena el canal. Arrástralo o usa la rueda para elegir otro. Doble clic muestra ese insert en el [Mixer](/wiki/mixer/). Su menú contextual tiene `Asignar a una pista libre del Mixer` |

Haz clic derecho en un mando para ver su menú de valores. PAN, VOL y PITCH se pueden automatizar. Mantén el ratón sobre una pestaña para ver su nombre.

## La barra de título de la ventana

Cuando la ventana está acoplada en la ventana principal, su barra de título tiene más botones:

| Parte | Qué hace |
|---|---|
| ▸ (`Menú del plugin`) | El menú del canal: `Piano roll`, `Reemplazar`, `Eliminar...`, los presets, `Renombrar, color e icono...`, `Cambiar color...`, `Color aleatorio`, `Escalado` y `Separado`. Los elementos que la ventana no puede hacer aparecen atenuados. Su columna `Canal` tiene `Guardar estado del canal como...`, `Explorar estados de canal` y `Enrutar a una pista del Mixer libre` (`Ctrl+L`) |
| Engranaje (`Mostrar / ocultar el encabezado`) | Oculta o muestra la franja de cabecera. La ventana de cada canal recuerda la elección |
| `-` (`Contraer a la barra de título`) | Reduce la ventana a su barra de título. Haz clic de nuevo para ver la ventana entera. La ventana se abrirá así la próxima vez |
| Nombre del preset y flechas | Se muestran en los instrumentos con presets. Haz clic en el nombre para ver la lista, o avanza con las flechas |

Haz clic derecho en la barra de título para renombrar el canal. `Escalado` fija el tamaño de la ventana: `Host` o un porcentaje. El tamaño se guarda con el proyecto.

`Separado` indica si la ventana flota por sí sola en lugar de estar acoplada. Lo establece `Separar todos los plugins nuevos` en [Ajustes](/wiki/settings/).

## Las páginas

| Pestaña | Se muestra para | Qué contiene |
|---|---|---|
| `Configuración del sample` | Canales Sampler y canales de clips de audio | El sample y cómo se reproduce (ver abajo) |
| `Editor del plugin` | Otros instrumentos integrados | Los ajustes propios del instrumento |
| `Ajustes de envolvente / instrumento` | El Sampler y el sintetizador | Los filtros, las envolventes de tono y los LFO |
| `Opciones del plugin` | Fruity Slicer y otros motores de FL, en lugar de `Ajustes de envolvente / instrumento` | Las envolventes y los LFO de la voz (Panning, Volume, Mod X, Mod Y, Pitch) y su filtro |
| `Matriz de modulación` | Braid | Qué envolvente, LFO o fuente MIDI mueve cada uno de los mandos de Braid, y cuánto |
| `Funciones varias` | Todos los canales | Niveles, polifonía, tiempo, seguimiento, grupos de corte, arpegiador, eco |

La ventana del Sampler mantiene un solo tamaño en todas sus pestañas. Las demás ventanas toman el tamaño de la pestaña que muestran.

## La página Sample

| Parte | Qué hace |
|---|---|
| Fila `Archivo` | El botón Load (`Cargar archivo de sample... / Historial de samples`), `Localizar el sample en el Browser` y `Quitar el sample` |
| `Contenido` | Las opciones de carga de FL, conservadas para los proyectos de FL, y el `Modo de desclic` |
| `Reproducción` | `Desplazamiento de inicio`, el `Inicio` y el `End` del bucle, `Usar puntos de bucle` y `Bucle ping-pong` |
| `Estiramiento de tiempo` | `Tono`, `Mult`, `Tiempo` y la caja `Modo`. Ver [Modos de estiramiento y warp](/wiki/stretch-and-warp-modes/) |
| `Efectos precalculados` | `Quitar offset de DC`, `Normalizar`, `Reversa`, `Invertir polaridad`, `Fundido estéreo`, `Intercambiar estéreo` y los mandos `Inicio smp`, `Duración`, `Entrada`, `Salida`, `Crossfade` y `Recortar` |
| Forma de onda | Haz clic en ella para escuchar el sample. La rueda hace zoom. Arrastra el marcador de inicio y las líneas del bucle. Clic derecho para su menú, con `Recargar`, `Guardar como...`, `Localizar archivo` y `Editar en el editor de audio` |

Soltar un sample del [Browser](/wiki/browser/) sobre la forma de onda reemplaza el sample del canal.

### Extras de LYNX

Bajo la forma de onda, el grupo `Extras de LYNX` contiene los controles del Sampler para los que la página de FL Studio no tiene sitio: `Ganancia`, `Ataque`, `Decaimiento`, `Sostenido`, `Liberación`, `Corte`, `Resonancia`, el tipo de filtro (`Paso bajo`, `Pasa banda`, `Paso alto`, `Notch`), `Cortarse a sí mismo` (una nota nueva corta la anterior, bueno para hi-hats y 808), `Porta` y `Modulación (envolventes y LFO)...`.

El canal de un clip de audio no tiene el grupo `Reproducción` ni los extras de LYNX, porque un clip de la Playlist reproduce su sample entero.

## La página Misc

| Sección | Qué contiene |
|---|---|
| `Ajuste de niveles` | Desplazamientos sobre los valores de la cabecera: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polifonía` | `Máx` (el máximo de notas a la vez), `Slide` (el tiempo de glissando), `Porta` y `Mono` |
| `Tiempo` | `Gate` (las notas largas se cortan a esta duración), `Shift` (retrasa las notas, hasta un paso), `Swing` y `Porta completo` |
| `Seguimiento` | `Vol` o `Tonalidad`, luego `Pan`, `Mod X`, `Mod Y` y `Medios`: cómo la velocidad o la tecla de la nota mueve estos valores |
| `Grupo` | Dos casillas numéricas, `Corta` (el grupo al que corta este canal) y `Por` (el grupo que corta a este canal), y `Autocorte`. Una nota de este canal detiene los canales cuya casilla `Por` tiene el grupo de su casilla `Corta`. `Autocorte` es el mismo interruptor que `Cortarse a sí mismo` de la página Sample |
| `Arpegiador` | Seis botones de dirección en el título de la sección (`Desact.`, `Up`, `Down`, `Arriba y abajo`, `Arriba y abajo (pegajoso)`, `Aleatorio`), los mandos `Tiempo` (tiempo de paso) y `Gate`, las casillas numéricas `Rango` y `Repetir`, `Slide` y la lista `Acorde` |
| `Eco delay / modo fat` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Tono`, `Tiempo`, `Ecos`, `Ping pong` y `Modo fat` |
| `Nota raíz` | `Reset` (a C5), `Activar tono principal`, `Sumar a tecla`, el deslizador `Afinar` (desde el centro) y un teclado para elegir la nota raíz |

## Relacionado

- [Channel rack](/wiki/channel-rack/)
- [Modos de estiramiento y warp](/wiki/stretch-and-warp-modes/)
- [Editor de audio](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
