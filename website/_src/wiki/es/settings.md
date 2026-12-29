---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La página General de la ventana Configuración, con las pestañas de página arriba](/assets/img/wiki/settings-general.webp)

La ventana Configuración tiene nueve páginas: MIDI, Audio, General, Archivos, Tema, Proyecto e Información en el orden de FL Studio, y después las propias Ableton Link y LYNX extras. Una versión con el Downloader añade la página Downloader. Proyecto e Información pertenecen al proyecto abierto y se guardan con él; las demás páginas pertenecen al programa. Cada página tiene su propia entrada al principio del menú `Opciones`.

## Cambiar un ajuste

1. Abre el menú `Opciones` y elige una página, por ejemplo `Configuración general...`.
2. Haz clic en otra pestaña de arriba para pasar a otra página.
3. Cambia el ajuste. Se aplica al instante, salvo el idioma y la fuente de la interfaz, que se aplican cuando LYNX SHARE se reinicia.
4. Para empezar una página de nuevo, haz clic en `Restablecer esta página` en la parte inferior de la ventana y confirma. `Deshacer` lo revierte durante unos segundos. Lo que hace tuya la configuración se queda: el idioma y el estilo de diseño, los dispositivos de audio y MIDI, los enlaces de controladores y tus presets de tema guardados. Las páginas Proyecto, Información y Archivos no tienen restablecimiento.

`F10` abre la página MIDI y `F11` la página Información.

## Audio

`Opciones › Configuración de audio...`. Driver, dispositivos, frecuencia de muestreo, tamaño del búfer y grabación. [Configuración de audio](/wiki/audio-setup/) describe esta página. En `Grabación`, `Formato de archivo` ahora ofrece también `WAV de 16 bits (la frecuencia de muestreo del dispositivo)`.

## MIDI

![La página MIDI: dispositivos de entrada, dispositivos de salida con sincronización maestra y sincronización externa](/assets/img/wiki/settings-midi.webp)

`Opciones › Configuración MIDI...`

| Ajuste | Qué hace |
|---|---|
| Dispositivos de entrada | Cada dispositivo se puede desactivar, escuchar un solo canal MIDI y tocar un canal fijo del Channel Rack en lugar de los seleccionados |
| `Tipo de controlador` | Para cada dispositivo de entrada: `Detectar automáticamente`, `Controlador genérico` o un perfil de controlador, como Mackie Control. La línea de al lado nombra el puerto que recibe las luces y la pantalla |
| `Controlador MPE` | Al final de la lista de canales MIDI de un dispositivo. Cada nota llega con su propio bend, timbre y presión. Un segundo cuadro fija los canales miembro |
| `Actualizar lista de dispositivos` | Vuelve a buscar dispositivos y vuelve a leer tus perfiles de controlador |
| `Carpeta de perfiles de controlador` | Abre la carpeta para tus propios perfiles de controlador (`*.lynxctl`) |
| `Enviar sincronización maestra` | Envía MIDI clock con Song Position Pointer, o MIDI Time Code, a un dispositivo de salida. `Desplazamiento (ms)` lo envía más tarde o más pronto |
| `Enviar all notes off` | Envía all notes off al dispositivo al iniciar y después de una exportación |
| `Sincronizar con clock externo` | LYNX SHARE sigue el reloj MIDI de la entrada elegida: tempo, inicio, continuar, detener y posición |
| `Velocidad` | Para notas de dispositivos MIDI: tal como se tocan, suave, fuerte o fija |
| `Canal del modo performance` | Las notas de este canal lanzan clips de la Playlist en modo Performance |
| `Salto a marcador de la canción` | Las notas de este canal llevan la canción a un marcador en lugar de sonar |
| `Pickup (modo de recogida)` | Un controlador mueve un parámetro solo después de alcanzar su valor actual |
| `El pedal controla el final de las notas` | Activado por defecto: los pedales de sustain y sostenuto mantienen las notas. Desactivado, el pedal llega a los plugins |
| `Usar un mando de juego` | Un mando de juego controla el transporte y se puede vincular como un controlador MIDI. Desactivado por defecto |
| Vínculos | Los vínculos de controlador de este proyecto, luego los globales, con `Quitar vínculo` y `Quitar todo` |

## General

`Opciones › Configuración general...`

| Ajuste | Qué hace |
|---|---|
| `Estilo de diseño` | Diseño Patrón (por defecto), diseño de lanzamiento de clips o diseño simple |
| `Plantilla predeterminada`, `Proyecto al iniciar` | La plantilla que se abre con `Archivo › Nuevo`, y lo que se abre al iniciar: `Proyecto vacío`, `Plantilla predeterminada` o `Último proyecto usado`. `Archivo › Guardar como plantilla...` añade las tuyas |
| `Clips de sesión de sets de Live` | Adónde van los clips de Session de un set de Live importado: la cuadrícula de clips, o la Playlist tras el arreglo |
| `Idioma`, `Fuente de la interfaz` | Se aplican en el siguiente arranque. La lista de fuentes muestra cada fuente en su propio tipo de letra |
| `Tamaño de la interfaz`, `Espaciado de los menús` | Escala de toda la interfaz, y menús compactos o cómodos |
| `Formas de onda` | Limpias (el color del clip) o colores espectrales, opcionalmente con los canales estéreo por separado |
| `Nombres de notas`, `Teclas negras` | Nombres ingleses, germánicos o de solfeo, con sostenidos o bemoles |
| `Estilo de plugins` | El aspecto de las ventanas de los plugins integrados: automático, o un estilo para todos los plugins |
| `Animaciones`, `Frecuencia de animación` | Animaciones de la interfaz, y con qué frecuencia se mueven el cursor de reproducción y los medidores |
| `Animación más lenta mientras LYNX SHARE está en segundo plano` | Windows y macOS: mientras otro programa tiene el foco, el cursor de reproducción y los medidores se mueven como mucho 30 veces por segundo (activado por defecto; ahorra CPU) |
| `Dibujar con la GPU (Direct2D)` | Desactívalo si el driver gráfico falla o la pantalla parpadea |
| Inicio | Pantalla de inicio, sonido de inicio, y búsqueda de plugins nuevos en segundo plano en cada arranque |
| Edición | Teclado del ordenador como piano, mantener abiertos los editores de canal, recordar el tiempo de búsqueda, repetir en bucle los clips de patrón estirados |
| `Separar todos los plugins nuevos` | Activado: la ventana de un plugin que añades se abre separada, sobre los paneles. Desactivado (por defecto): se abre acoplada en la ventana principal |
| `Pintura monofónica en el piano roll` | Activado: la herramienta Pintar reemplaza las notas que hay bajo cada nota nueva, y Shift pinta sobre ellas. Desactivado: al revés |
| `Seleccionar automáticamente los módulos vinculados` | Al dar el foco a la ventana de un plugin se selecciona su pista del Mixer. Activado por defecto |
| `Desactivar por defecto la prioridad del teclado de escritura` | Para los plugins que añadas a partir de entonces. Desactivado por defecto |
| `Niveles máximos de deshacer` | De 25 a 1000 |
| `Gestionar mensajes` | En `Consejos y avisos`. Los mensajes marcados se muestran. Desmarca uno para saltarte su pregunta |
| Copia de seguridad | Con qué frecuencia se guarda una copia, cuántas se conservan por proyecto, y `Abrir carpeta de copias de seguridad`. `Pedir nombre y ubicación al guardar un proyecto nuevo (la ventana Guardar como de FL)` vuelve a activar la ventana Guardar como después de `No volver a mostrar esto` |
| `Ejecutar plugins en un proceso aparte` | Un plugin que falla no tumba LYNX SHARE. Desactivado por defecto |
| `Sustituir los plugins que faltan por equivalentes de LYNX SHARE` | Activado por defecto. Cuando un proyecto usa un plugin de terceros que no está instalado, se carga el sustituto de LYNX SHARE con ajustes equivalentes si tiene uno. El proyecto conserva el plugin original y lo vuelve a usar en cuanto se instala |
| `Limitar el número de editores de plugins abiertos` | Se quedan abiertas como máximo 25 ventanas de editor de plugin. Activado por defecto |
| `Informes de fallos` | Preguntar tras un fallo o cuelgue (por defecto), enviar siempre o no enviar nunca |
| `Buscar actualizaciones automáticamente` | La comprobación de actualizaciones al arrancar, con `Buscar ahora`. Cuando falló la última comprobación automática, una línea debajo dice cuándo y por qué |
| `Modo sin conexión (ninguna conexión de red)` | Sin comprobación de actualizaciones, envío de informes de fallos, descarga de modelos ni sesión en vivo, desde que lo activas y en cada arranque. El título de la ventana dice `(sin conexión)`, y los enlaces web se copian en lugar de abrir el navegador. `LYNX_OFFLINE=1` o `--offline` lo activan para una sola ejecución |

## Tema

`Opciones › Tema (colores, fondo)...`

| Ajuste | Qué hace |
|---|---|
| Caja de tema | Elige un preset. `Importar...` y `Exportar...` leen y escriben archivos `.lynxtheme`, `Guardar preset...` guarda el tema actual, `Tema predeterminado` vuelve a poner el tema predeterminado |
| `Color de acento`, `Fondo`, `Espacio de trabajo` | Los tres colores de un tema. El color del espacio de trabajo puede seguir al fondo automáticamente |
| Imagen del espacio de trabajo | Un PNG, JPEG o GIF detrás de las ventanas, con `Ajuste de imagen`, `Opacidad de la imagen` y `Oscurecer la imagen` |
| Sonido de inicio | Un sonido tuyo de 30 segundos o menos, o el propio de LYNX SHARE (`Sonido predeterminado`) |

## Archivos

`Opciones › Configuración de archivos (carpetas de búsqueda)...`

| Ajuste | Qué hace |
|---|---|
| Carpetas de búsqueda de samples que faltan | La ventana Archivos que faltan busca por sí sola en estas carpetas y sus subcarpetas |
| Carpetas del Browser | Se muestran en la lista de carpetas del Browser, y también se buscan samples que faltan |
| Carpetas de plugins | `Opciones › Buscar plugins` las escanea en busca de plugins |

## LYNX extras

`Opciones › Extras de LYNX...`. Las incorporaciones propias de LYNX SHARE en un solo lugar. Algunas que solo cambian el aspecto están activadas por defecto, y también unas pocas incorporaciones pequeñas: los archivos MIDI soltados en la Playlist se convierten en clips de patrón, el control de ganancia del clip sigue a la vista, los proyectos nuevos del diseño Clip-launch tienen una pista de mezclador para cada pista, la lista Recientes y una fila por plugin en las listas de plugins, la vista previa de MIDI, el autocompletado con Tab y las Descargas recientes en el Browser, y, en el diseño Clip-launch, el audio soltado sigue el tempo. Dos de las activadas cambian el sonido: los clips de patrón estirados repiten su patrón y, en el diseño Simple, un loop soltado toma el tempo y la tonalidad hallados en su audio. Las demás están desactivadas. **FL-exact** desactiva todos los extras salvo dos que FL Studio también tiene: Esc cierra la ventana con el foco y la pantalla de inicio. **Recommended** devuelve cada uno a su valor por defecto. Cada interruptor es el mismo ajuste que el del menú o la página que nombra su línea, y la línea de cada uno activado por defecto lo dice.

| Ajuste | Qué hace |
|---|---|
| `Medidor de sonoridad junto al Master (LYNX)` | Sonoridad a corto plazo e integrada (LUFS) y true peak del Master, con un botón Reset |
| `Mostrar solo los inserts usados` | Oculta los inserts del Mixer que nada usa |
| `Conservar enlaces a inserts eliminados, en gris (LYNX)` | Al eliminar un insert se conservan los vínculos que llegaban a él, para poder conectarlos de nuevo |
| `Los grupos del Mixer siguen la Playlist (LYNX)` | Los grupos del Mixer reflejan los grupos de pistas de la Playlist |
| `Carriles de automatización` | La automatización puede ir en carriles bajo una pista de la Playlist |
| `Regla: compases de la canción (LYNX)` | La regla del Piano Roll muestra los números de compás del lugar de la canción donde suena el patrón |
| `Mostrar el valor de un control junto al ratón al pasar sobre él (LYNX)` | El valor se muestra junto al cursor, no solo en la barra de sugerencias |
| `Tras grabar en bucle, solo suena la última pasada` | Las pasadas anteriores se quedan debajo, silenciadas |
| `W muestra u oculta la ventana del dispositivo seleccionado` | Una tecla para la vista Device |
| `Seleccionar un dispositivo selecciona su insert en el Mixer` | El Mixer sigue al dispositivo elegido en la vista Device |
| `Usar un mando de juego` | El mismo interruptor que en la página MIDI |
| `Arrastrar la cabecera de una pista mueve la pista (LYNX)` | Activado. Un arrastre simple en la cabecera de una pista de la Playlist mueve la pista. Desactivado, solo lo hace `Alt`+arrastrar, como en FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Activado. Los archivos de audio o MIDI copiados en tu gestor de archivos se pegan donde los colocaría al soltarlos: en la Playlist, el Channel Rack o el Browser |
| `Arrastrar un slot de efecto a otro insert para copiarlo (LYNX)` | Activado. El nombre de un slot arrastrado fuera del panel de efectos hasta una franja copia el efecto con sus ajustes |
| `Guardar como y Guardar en nueva carpeta de proyecto usan la ventana Guardar como (LYNX)` | Desactivado. En un proyecto ya guardado, Guardar como usa la ventana Guardar como en lugar del diálogo de archivos |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Activado. Con varios canales seleccionados en el Channel Rack, el control se mueve en cada uno de ellos |
| `Los knobs y los interruptores de silencio de un canal seleccionado cambian todos los canales seleccionados (LYNX)` | Desactivado. Lo mismo sin `Shift`, también para un restablecimiento y el interruptor de silencio, como en el mixer de Ableton Live |
| `Descargas recientes en el Browser (LYNX)` | Activado. El Browser lista los archivos de audio que llegan a tu carpeta Descargas, cada uno con un botón `Analizar`, y un aviso ofrece analizar uno nuevo. Consulta [Browser](/wiki/browser/#recent-downloads) |
| `El audio soltado en el diseño de lanzamiento de clips sigue el tempo` | Activado. El audio soltado en el diseño Clip-launch se ajusta al tempo del proyecto (Auto-warp), en el mismo paso de deshacer que la acción de soltar |
| `El audio soltado en la Playlist sigue el tempo (diseño Patrón, LYNX)` | Desactivado. Lo mismo en el diseño Pattern, donde FL Studio deja el clip soltado tal como está |

## Proyecto

![La página Proyecto: ajustes de tiempo, groove y afinación, base de tiempo y opciones de la Playlist](/assets/img/wiki/settings-project.webp)

`Opciones › Configuración del proyecto (tempo, compás)...`

| Ajuste | Qué hace |
|---|---|
| `Configuración de tiempo` | División del tiempo (tiempos por compás, pasos por tiempo) o un compás tradicional (numerador y denominador) |
| `Tempo`, `Tiempos por compás` | El tempo del proyecto y los tiempos de un compás |
| `Swing`, `Tono maestro` | La cantidad de swing global y el tono master en cents |
| `Fundidos cruzados automáticos` | Los clips de audio que se solapan en una pista hacen crossfade durante el solapamiento |
| `Fundido predeterminado`, `Crossfade predeterminado` | En `Fundidos y crossfades de clips`: la duración y la forma de los fundidos que añade LYNX SHARE (5 ms, curva en S o recta) y de sus crossfades (10 ms, curva en S o potencia constante). Son ajustes tuyos, no del proyecto |
| `Los clips de audio importados y soltados reciben un fundido de entrada y de salida (LYNX)`, `Los clips de audio grabados reciben un fundido de entrada y de salida (LYNX)`, `Un corte da a ambas partes un fundido en el corte (LYNX)` | Desactivados por defecto, ya que FL Studio no tiene ninguno de ellos. También están en LYNX extras |
| `Crossfade en un corte` | Sin crossfade, o uno a la izquierda del corte, a su derecha o centrado en él |
| `Los de FL (sin fundidos)` | Desactiva todos los interruptores y restablece las duraciones y las formas |
| `Fundido del comp` | La duración del crossfade al montar tomas, en milisegundos |
| `Reproducir notas truncadas en clips` | Una nota que empieza antes de un clip de patrón suena desde el inicio del clip |
| `Desclic rápido para grupos de corte` | Rampa más rápida cuando los cut groups cortan notas |
| `Ley de paneo` | Circular (centro a 0 dB, +3 dB en el lado al que se hace pan) o Triangular (el lado más fuerte conserva su nivel). Para inserts del Mixer y canales Sampler |

## Personalizar

La ventana `Personalizar` no es una página de Configuración. Haz clic derecho en la barra de herramientas y elige `Personalizar barra de herramientas...`, o haz clic derecho en la cabecera de una pista de la Playlist y elige `Elementos de la cabecera de pista...`.

| Pestaña | Qué hace |
|---|---|
| `Barra de herramientas` | Qué paneles de la barra de herramientas se muestran, su orden y su anchura, y tus propios presets de barra |
| `Acciones fijadas` | Los comandos que fijaste en la barra de herramientas desde la paleta de comandos |
| `Cabecera de pista` | Los controles que muestran las cabeceras enlazadas de las pistas de la Playlist, y el volumen como fader o como control giratorio |
| `Menús` | Elige un menú principal o un menú contextual, y luego oculta, mueve o colorea sus elementos y añade separadores. `Restablecer este menú` y `Restablecer todos los menús` lo devuelven a su estado original. Un elemento oculto sigue funcionando desde la paleta de comandos y con su atajo |

## Información

`Opciones › Información del proyecto...`. Título, autor, género, enlace web y comentarios del proyecto, y `Mostrar esta página al abrir el proyecto`. El pie muestra cuándo se creó el proyecto y el tiempo de trabajo.

## Dónde guarda LYNX las cachés

LYNX SHARE guarda parte del trabajo en disco para que la siguiente reproducción o apertura sea más rápida. Estos archivos se pueden borrar en cualquier momento. Se vuelven a crear cuando hacen falta y ningún proyecto depende de ellos, salvo un caso que se indica más abajo.

| Qué | Dónde | Tamaño |
|---|---|---|
| Copias estiradas de samples (se crean al cambiar el tempo o el tono) | Una carpeta llamada `LYNX-cache` en la carpeta temporal del sistema | Se recorta a 3/4 de 1 GB cuando supera 1 GB, empezando por las más antiguas |
| Copias decodificadas de samples que no son WAV, para una reproducción rápida | La misma carpeta `LYNX-cache` | Se recorta a 3/4 de 2 GB cuando supera 2 GB, empezando por las más antiguas |
| Imágenes de formas de onda (`wavecache`) | Carpeta de caché de LYNX SHARE (abajo) | Como máximo 600 archivos; los más antiguos se van primero |
| Imágenes de plugins para la lista de plugins (`plugin-thumbs`) | Carpeta de caché de LYNX SHARE | Pequeño |
| Sonido extraído de un video, M4A / AAC decodificado a WAV y pitidos de ADR (`video-audio`, `adr`) | Carpeta de caché de LYNX SHARE | Sin límite |

La carpeta de caché de LYNX SHARE es `~/.cache/LYNX` en Linux (o bajo `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` en macOS, y la carpeta de configuración `LYNX` en Windows (`%APPDATA%\LYNX`).

El recorte se ejecuta una vez por sesión, en segundo plano. También se eliminan los archivos temporales sobrantes de la caché de estiramiento que tengan más de una hora.

Ten cuidado con un caso: cuando envías el sonido de un video a la Playlist, el proyecto apunta al WAV extraído en `video-audio`. No vacíes esa carpeta mientras un proyecto la use. `Archivo › Reunir todo y guardar` copia esos archivos dentro del proyecto.

## Limpiar un proyecto

Estos comandos eliminan archivos de un proyecto y preguntan antes:

| Comando | Qué hace |
|---|---|
| `Archivo › Eliminar grabaciones sin usar y guardar...` | Elimina las tomas de este proyecto en su carpeta `Audio/Recorded` que ningún canal ni clip usa, y luego guarda. Van a la papelera cuando el sistema tiene una. Guarda antes el proyecto. Al cerrar un proyecto que tiene tomas que no usará, LYNX SHARE hace la misma pregunta |
| `Herram. › Macros › Purgar clips de audio no usados` | Elimina los clips de audio que no están colocados en ninguna pista de la Playlist |
| `Archivo › Reunir todo y guardar` | Copia dentro de la carpeta del proyecto los archivos que están fuera de ella, y guarda |

Las copias de seguridad y los autoguardados están en la carpeta `autosave` de la carpeta de configuración. LYNX SHARE los rota por sí solo.

Si un guardado se interrumpe, puede quedar junto al proyecto un archivo oculto con un nombre como `.<project>_temp<letters>.lynx`. Es una copia parcial. Si el proyecto en sí se abre bien, puedes borrarlo.

## Conviene saber

- La base de tiempo está fijada en 960 ticks por negra. Los proyectos de FL Studio se convierten a ella.
- Los cambios de compás a lo largo de la canción no están en la página Proyecto. Añade un marcador de compás en la regla de la Playlist.
- `Ejecutar plugins en un proceso aparte` se aplica a los plugins que se abran a partir de entonces. Reabre el proyecto para mover los demás.
- Los ajustes de actualización no aparecen en la versión de Microsoft Store, porque la Store la actualiza.
- Los atajos están en `Opciones › Gestionar atajos...`, no en una página de Configuración.
- Algunos interruptores están en menús, no en esta ventana. `Baja latencia al grabar` está en el menú de opciones de grabación junto al botón de grabar y en el menú `Grabación en disco` del Mixer. `Estilo del teclado` está en el menú View del Piano Roll.
- La base de datos de plugins es una carpeta, `Base de plugins`, en la carpeta `LYNX` de tus documentos. Puedes organizarla en el administrador de archivos.

## Relacionado

- [Configuración de audio](/wiki/audio-setup/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Atajos](/wiki/shortcuts/)
- [Plugins](/wiki/plugins/)
- [Disposiciones](/wiki/layouts/)
