---
source: d6e920a0fe
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![La ventana de exportación con WAV seleccionado: rango, cola y archivos a la izquierda, formato a la derecha, opciones de mezcla debajo](/assets/img/wiki/export.webp)

Todo lo que sale de LYNX SHARE pasa por `Archivo › Exportar`. Los formatos de audio (WAV, MP3, OGG, FLAC, AIFF y M4A) comparten una sola ventana de exportación. MIDI, proyectos de FL Studio, sets de Ableton Live, archivos DAWproject y proyectos comprimidos tienen sus propias entradas en el mismo menú. El formato `MID` de la ventana de exportación escribe las notas como archivo MIDI, solo o junto al audio (`Guardar también`), y `Archivo › Exportar › Archivo MIDI...` abre la ventana con `MID` elegido.

## Exportar la canción como WAV

1. Elige `Archivo › Exportar › Archivo WAV...`.
2. Deja `Rango` en `Canción (Playlist)` y `Archivos` en `Un archivo (la mezcla)`.
3. Elige un `Resolución`: 16 bits, 24 bits o 32 bits (float).
4. Pon `Cola` en `Dejar el resto` para que las reverbs y las liberaciones suenen hasta el final tras el último compás.
5. Haz clic en `Exportar...`, elige un nombre y una carpeta, y espera al render.
6. Al terminar, LYNX SHARE indica dónde quedó el archivo y su nivel de pico.

`Ctrl+R` abre la ventana con el formato que exportaste la última vez. `Ctrl+Shift+R` la abre en MP3.

## Qué renderizar

| Ajuste | Qué hace |
|---|---|
| `Rango` | `Canción (Playlist)`, `Patrón actual` o `Selección de la Playlist` |
| `Reproducir` | Cuántas veces suena el rango en el archivo, desde `Una vez` hasta 16 veces |
| `Cola` | `Cortar el resto` se detiene justo al final. `Dejar el resto` deja que el sonido se apague solo. `Envolver el resto` mezcla la cola con el inicio, para bucles |
| `Cola máx.` | 3, 6, 12 o 30 segundos. La cola termina antes si el sonido se ha apagado |
| `Archivos` | Un archivo, o stems (mira abajo) |

## Formato de salida

Los botones eligen el formato. M4A solo se ofrece donde el sistema tiene un codificador AAC: en Windows y macOS, no en Linux. `Guardar también` escribe otros formatos a partir del mismo render, con el mismo nombre.

| Formato | Opciones |
|---|---|
| WAV | `Resolución`: 16 bits, 24 bits o 32 bits (float). `Dither`: `Desact.`, `TPDF` o `TPDF + noise shaping` |
| MP3 | `Tasa de bits`, constante |
| OGG | Tasa de bits |
| FLAC | `Resolución`, `Compresión` de `0 (más rápida)` a `8 (más pequeña)`, `Dither`. Sin pérdida en todos los niveles |
| AIFF | `Resolución`: 16 bits o 24 bits. `Dither` |
| M4A | `Tasa de bits`: 96, 128, 160 o 192 kbps. AAC, escrito por el codificador del sistema |

`Frec. muestreo` y `Canales` valen para todos los formatos. `Canales` es `Estéreo`, `Mono (ambos lados mezclados)`, `Mono (solo izquierda)` o `Mono (solo derecha)`.

## Opciones de mezcla

| Ajuste | Qué hace |
|---|---|
| `Normalizar (pico a 0 dB)` | Sube o baja todo el archivo para que su pico más fuerte llegue a escala completa |
| `Efectos del Master` | Desactivado: se puentean los efectos del insert Master |
| `Efectos de las inserciones` | Desactivado: se puentean los efectos de los demás inserts |
| `HQ para todos los plugins` | Los plugins usan su calidad de render. Desactivado: la exportación usa la calidad de reproducción |
| `Calentamiento de plugins` | Los plugins de terceros procesan un instante de silencio antes de que empiece la exportación |
| `Sin polifonía máxima` | Quita el límite de voces de los canales, así no se corta ninguna nota |
| `Recortar silencio de compensación` | Quita el silencio que la compensación de latencia de los plugins añade al principio |
| `Información de tempo`, `Marcadores de bucle`, `Marcadores de la playlist` | Solo WAV: guardan en el archivo el tempo, el bucle y los marcadores de la Playlist |
| `Mostrar archivo(s) al terminar` | Abre el gestor de archivos en el resultado |

## Calidad de exportación: qué puede sonar distinto de la reproducción

Una exportación renderiza más rápido que en tiempo real y, con `HQ para todos los plugins` activado (por defecto), algunos plugins integrados pasan a un modo de render más fino, como hacen en FL Studio. El archivo puede entonces diferir un poco de lo que oíste al reproducir. Estos son los que cambian:

| Plugin | En la exportación |
|---|---|
| Sampler, clips de audio, Slicex | Interpolación sinc de 32 puntos en lugar del ajuste `Calidad de remuestreo` (24 puntos por defecto) |
| Sytrus (también dentro de Vocodex) | El sobremuestreo de render del patch y tablas más finas: la mayoría de los patches van sobremuestreados 8 veces |
| 3x Osc | El render HQ de FL Studio: los osciladores antialias renderizan varias copias desfasadas |
| Fruity Granulizer | Sinc de 32 puntos en lugar de 24 |
| Wave Traveller | Un sinc de 256 taps en lugar de una curva de 6 puntos |
| Ogun | Calidad 4, sea cual sea la del patch |
| Love Philter | Sobremuestreo doble, con pasos más finos |
| Fast Dist, la distorsión de Fruit Kick, Fruity WaveShaper | La curva de modelado interpolada; el interruptor HQ de WaveShaper se fuerza a activado |

Con `HQ para todos los plugins` desactivado, la exportación usa la calidad de reproducción de todos ellos, así que el archivo coincide con lo que oíste. Una exportación en tiempo real (a través del hardware) siempre suena con la calidad de reproducción.

Algunas cosas cambian en toda exportación, diga lo que diga `HQ para todos los plugins`:

- Sawer, SimSynth, Drumaxx y PoiZone renderizan en los pasos propios de FL Studio, de un tick del PPQ del proyecto, como hace el render de FL Studio. Al reproducir, siguen el búfer de audio.
- LYNX SoundFont y el audio del video esperan a que sus archivos terminen de cargarse, para que no falte nada al principio.
- Los samplers que conservan el tono al estirarse reciben un pitch shifter para todas las voces a la vez, para que ninguna nota empiece tarde.

## Dither

`Dither` añade un ruido mínimo antes de redondear las muestras a 16 o 24 bits. Convierte el error de redondeo, que seguiría a la música y puede sonar como un zumbido granuloso en los fundidos suaves, en un siseo constante muy por debajo de la música.

| Opción | Qué hace |
|---|---|
| `Desact.` | Las muestras solo se redondean. Elígelo cuando el archivo pasa a otro programa que trabaja con más profundidad |
| `TPDF` | Ruido triangular de ±1 paso del último bit, el dither estándar. El siseo es plano en todo el espectro |
| `TPDF + noise shaping` | El mismo ruido, con el error de redondeo empujado hacia las frecuencias más altas, donde el oído es menos sensible. Es el valor por defecto |

El dither solo se aplica a WAV, FLAC y AIFF de 16 y 24 bits. Los archivos de 32 bits en coma flotante conservan cada valor exacto, y los codificadores MP3, OGG y M4A hacen su propio redondeo. El ruido del dither siempre empieza igual, así que dos exportaciones de la misma canción son idénticas.

## Calidad de remuestreo

Un sample reproducido a otro tono, o a una frecuencia de muestreo distinta de la suya, tiene que leerse entre sus valores guardados. `Configuración › Audio › Calidad de remuestreo` elige cómo, como el ajuste de FL Studio: `Lineal de 2 puntos` y `Hermite de 6 puntos` son los más baratos, las opciones `sinc` son más limpias y, cuantos más puntos, menos aliasing en tonos agudos pero más CPU. El valor por defecto, sinc de 24 puntos, es el de FL Studio. A partir de 64 puntos el coste de CPU crece mucho al reproducir.

El ajuste es para la reproducción. Con `HQ para todos los plugins` activado, una exportación usa sinc de 32 puntos, como el render de FL Studio. Desactivado, la exportación usa el ajuste.

## Stems y pistas

![La ventana de exportación en FLAC con un archivo por insert del mixer, nueve archivos en total](/assets/img/wiki/export-flac-stems.webp)

`Archivos` tiene tres modos de stems:

- `Uno por insert del Mixer (stems)`: un archivo por cada insert que recibe sonido.
- `Uno por canal (stems)`: un archivo por cada canal que suena.
- `Uno por canal, solo instrumentos (sin envíos ni buses)`.

Marca `Y la mezcla completa` para obtener la mezcla junto a los stems. La línea de abajo muestra cuántos archivos se escribirán.

Cuando la canción tiene secciones en el carril de secciones, `Un archivo por sección` la corta en las secciones y nombra cada archivo con el nombre de su sección. Con stems, cada sección recibe su propio juego. El botón de al lado (al principio, `Todos`) abre la lista de secciones: quita la marca de las que no quieras como archivo. Las marcas se guardan con el proyecto. Para elegir tú los nombres, pon `$section` en el nombre del archivo: `$section` solo da `Rain.wav` y `Door.wav`, y una segunda sección llamada Rain pasa a ser `Rain 2.wav`. Con `Video (MP4)` marcado, cada sección recibe además su propio video. Una sección sin clip de video no recibe ninguno, y el mensaje del final la nombra. Con `Cola` en `Dejar el resto`, el sonido de una sección sigue sonando después de su final y su video continúa el mismo tiempo, ya con la imagen de la sección siguiente. Elige `Cortar el resto` para un video que termine justo con su sección.

`Archivo › Exportar › Todas las pistas de la Playlist` y `Todos los grupos de pistas de la Playlist` escriben un archivo por pista de la Playlist o por grupo. En el menú del Mixer, `Grabación en disco › Renderizar las pistas armadas a archivo(s) WAV...` (`Alt+R`) abre la ventana de exportación solo para los inserts armados.

## Convertir muchos archivos a la vez

`Herram. › Convertir archivos de audio...` convierte archivos de audio o carpetas enteras a WAV, AIFF, FLAC, MP3, OGG o M4A, sin un proyecto. M4A solo está en Windows y macOS.

1. Suelta archivos o carpetas en la ventana, o usa `Añadir archivos...`.
2. Elige el formato en `Convertir a` y si los archivos nuevos van `Junto a cada archivo de origen` o `En una sola carpeta`.
3. Haz clic en `Convertir`.

Los archivos de origen nunca se modifican, y ningún archivo existente se reemplaza: en `Si ya existe` eliges entre `Añadir un número` y `Saltar el archivo`. `Conservar etiquetas, marcadores y loops` los lleva consigo cuando el formato nuevo puede guardarlos. `Nivel`, `Silencio en los extremos` y `Fundido entrada/salida` no cambian nada hasta que los ajustas.

Si un archivo no se puede convertir, la lista dice por qué. En el Browser, haz clic derecho en un archivo o una carpeta y elige `Convertir...`.

## Otras entradas del menú Exportar

| Comando | Tecla | Qué hace |
|---|---|---|
| `Archivo MIDI...` | `Ctrl+Shift+M` | Escribe las notas como archivo MIDI estándar (`.mid`) |
| `Masterizar...` | `Ctrl+Alt+M` | Renderiza el proyecto y lo masteriza a un objetivo de sonoridad en LUFS, en tu ordenador |
| `Paquete de loops comprimido...` | ninguna | El proyecto y todos los samples que usa en un solo `.zip`, como el paquete de loops comprimido de FL Studio |
| `Archivos de datos del proyecto...` | ninguna | Copia todos los archivos que usa el proyecto a una carpeta que eliges; el proyecto sigue usando sus propios archivos |
| `Proyecto de FL Studio...` | ninguna | Un `.flp`, o un paquete de loops comprimido con todos los samples |
| `Set de Ableton Live (.als)...` | ninguna | Un set para Live 12 o Live 11 |
| `DAWproject (.dawproject)...` | ninguna | Un proyecto para Bitwig Studio, Studio One, Cubase y otras apps que leen DAWproject |
| `Para otras apps...` | ninguna | Una carpeta con stems, archivos MIDI, un set de Live, un proyecto de FL Studio, la mezcla final y un README, comprimida si quieres |
| `Huesos del proyecto...` | ninguna | Presets y partituras de canales y efectos, en una carpeta |

## Exportar a FL Studio, Ableton Live y DAWproject

El `.flp` es un proyecto de FL Studio 2026. Los samplers, clips de audio, generadores y efectos propios de FL Studio, plugins de terceros, patrones, la Playlist, el Mixer y la automatización pasan con sus ajustes. Para lo que FL Studio no tiene, eliges entre `Renderizarlos a audio (suena igual)` y `Usar el plugin de FL más cercano (sigue editable, puede sonar distinto)`. Con la segunda opción, los instrumentos exclusivos de LYNX se dejan fuera. Los moduladores que siguen la posición de la canción pasan a ser clips de automatización: un LFO sincronizado pasa a ser el LFO de clip de FL Studio, y los pasos, las fuentes aleatorias y las macros pasan a ser puntos. Los seguidores, las envolventes, el keytrack y la velocity se dejan fuera. Un informe lista qué se renderizó, sustituyó o dejó fuera. Los detalles están en [Si vienes de FL Studio](/wiki/coming-from-fl-studio/).

El `.als` contiene una pista MIDI por canal, pistas de audio, grupos, retornos, envíos, racks y Drum Racks, plugins VST2 y VST3 con su estado, marcadores, y automatización de volumen, pan y tempo. Los instrumentos y efectos propios de LYNX SHARE no se convierten, aunque se conservan sus pistas y notas. Helix es la excepción: pasa a ser el Wavetable de Live. La automatización de parámetros de efectos y las rutas de insert a insert se descartan. Los detalles están en [Si vienes de Ableton Live](/wiki/coming-from-ableton/).

El `.dawproject` contiene pistas, carpetas, clips, notas, audio con sus marcadores de warp, automatización, tempo, marcadores, el mezclador con envíos y plugins VST3, VST2 y CLAP con su estado. Los instrumentos y efectos propios de LYNX SHARE se escriben de forma que LYNX SHARE pueda volver a abrirlos. La cuadrícula de clips, otros arreglos y algunos detalles por nota se dejan fuera, y un informe los lista.

`Archivo › Guardar una copia como proyecto de FL Studio Mobile (.flm)...` escribe un `.flm` para FL Studio Mobile y copia los samples en una carpeta `<name> Samples` al lado. Antes de guardar, una ventana enumera lo que pierde la copia, como en `Archivo › Guardar una copia para un LYNX anterior...`. El `.flm` conserva las notas y los patrones (FL Studio Mobile tiene un patrón por pista), el tempo, los tiempos por compás, la tonalidad y el conjunto de acordes, los niveles, el panning, el silencio y el solo del mixer y los envíos a buses, los instrumentos propios de FL Studio Mobile (MiniSynth, SuperSaw, GMSynth y Transistor Bass, y el MiniSynth y el Transistor Bass de FL Studio), los samplers de batería como un drum kit, las Layers como un rack con varios instrumentos, cada efecto Pocket (FLM) con su mezcla y los clips de audio con su nivel, panning, tono e inversión. También escribe el DW Sampler (con sus zonas) y 3x Osc, y clips de automatización del nivel y el panning del mixer, de los efectos Pocket (FLM) y de los valores propios del DW Sampler y de GMSynth. Los demás instrumentos (por ahora también el Slicer y el SoundFont Player de FL Studio Mobile) conservan sus notas en el MiniSynth de FL Studio Mobile, y los efectos sin módulo FLM y la automatización de otros destinos, como los mandos propios de los sintetizadores y los plugins de terceros, se dejan fuera; todo se enumera.

## Conviene saber

- `Dither` aparece atenuado en MP3, OGG, M4A y WAV de 32 bits, y las opciones de tempo y marcadores aparecen atenuadas en todos los formatos salvo WAV.
- Con `Selección de la Playlist` y sin selección en la Playlist, se renderiza toda la canción. La ventana te avisa.
- Si el insert Master está silenciado, la ventana avisa de que el archivo quedará en silencio.
- `Video (MP4)` bajo `Guardar también` aparece solo cuando el proyecto tiene un video en una pista activada, y necesita FFmpeg. Escribe tus pistas de video tal como las muestra la ventana de video, con la mezcla como sonido: primero la pista de arriba, en negro donde no hay clip. El sonido de los propios archivos de video queda fuera, igual que cuando LYNX SHARE reproduce. Para usarlo, haz clic derecho en el clip y elige `Extraer el sonido a un clip de audio`. Con `Canción (Playlist)` el video sigue hasta el final de su último clip, en silencio cuando la música ya ha terminado. No se escribe con un solo patrón, con stems ni en una exportación en tiempo real; la ventana lo dice junto a la casilla.
- `Renderizar a través del hardware en tiempo real` aparece solo cuando el proyecto tiene un insert de hardware activo. Esa exportación dura tanto como la canción.
- Excesos: los archivos de 16 y 24 bits y MP3, OGG y M4A recortan a escala completa cualquier muestra por encima de ella (0 dBFS), lo que puede sonar áspero. Un WAV de 32 bits en coma flotante conserva los excesos, así que se puede bajar después sin daño. Mira [Margen y excesos](/wiki/mixer/#headroom-and-overs).
- Pruebas de nulo: dos exportaciones del mismo proyecto son idénticas, muestra a muestra. Fruity Reeverb 2 añade una constante de 10⁻²⁰ (unos −400 dB) dentro de su tanque para que su cola no ralentice la CPU (números desnormalizados), así que en una parte en silencio un nulo contra otro render puede mostrar un residuo así de pequeño. Está muy por debajo de lo que un archivo puede guardar.
- El render a audio, donde un insert se convierte en un clip de audio, suena unos 5 dB más fuerte que el insert que reemplaza en esta versión.
- Para llevar un proyecto a otro ordenador, `Archivo › Reunir todo y guardar` copia a la carpeta del proyecto los samples y grabaciones que están fuera de ella (`Archivo › Reunir y guardar siempre` lo hace en cada guardado), y `Archivo › Exportar › Paquete de loops comprimido...` pone el proyecto y todos los archivos que usa en un solo `.zip`.

## Relacionado

- [Formatos de archivo](/wiki/file-formats/)
- [Línea de comandos](/wiki/command-line/)
- [Si vienes de FL Studio](/wiki/coming-from-fl-studio/)
- [Si vienes de Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
