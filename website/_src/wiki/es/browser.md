---
source: 39fa82e8c1
---
![El Browser a la izquierda con sus tres pestañas, el cuadro de búsqueda, el árbol de carpetas y la tira de preescucha](/assets/img/wiki/browser-tree.webp)

El Browser muestra tus carpetas de samples, el contenido del proyecto actual y los plugins que conoce LYNX SHARE. Pulsa `Alt+F8` para mostrarlo u ocultarlo. `F8` solo abre el selector de plugins, una vista aparte a pantalla completa con todos los instrumentos y efectos.

## Cargar un sample en el proyecto

1. Pulsa `Alt+F8` para mostrar el Browser.
2. En la pestaña `TODO`, haz clic en una carpeta para abrirla.
3. Haz clic en un archivo de audio para oírlo. `Up` y `Down` recorren los archivos y preescuchan cada uno.
4. Arrastra el archivo al [Channel Rack](/wiki/channel-rack/) para crear un canal nuevo con el sample, o haz clic derecho en él y elige `Abrir en un canal nuevo`.
5. O arrastra el archivo a la [Playlist](/wiki/playlist/) para crear un clip de audio.

## Pestañas

| Pestaña | Muestra |
|---|---|
| TODO | El proyecto actual, la base de plugins y todas las carpetas de samples |
| PROYECTO | Solo lo que usa el proyecto actual: patrones, efectos, generadores, automatización, archivos de audio |
| FAVORITOS | Los archivos y carpetas que marcaste como favoritos (clic derecho y luego `Favoritos`) |

## Explorar y preescuchar

- Haz clic en una carpeta para abrirla o cerrarla. Con el clic derecho se abre un menú (contraer todo, mostrar en el explorador de archivos).
- Haz clic en un archivo de audio para oírlo. La tira de preescucha bajo la lista muestra su forma de onda. Haz clic en la tira para oír el archivo otra vez, o arrastra desde ella como si fuera el archivo.
- El panel sobre la tira de preescucha muestra la fecha, el tamaño y la ruta del archivo seleccionado.
- Se lista cada archivo de audio que LYNX SHARE puede cargar: WAV, AIFF, FLAC, OGG, Opus, audio WebM / Matroska, MP3, WavPack, M4A y AAC. El filtro `Audio` y el menú Tipos de archivo usan la misma lista.

## Usar un sample

| Acción | Qué hace |
|---|---|
| Doble clic | Vuelve a preescuchar el archivo, como en FL Studio. Con el extra de LYNX `Doble clic en un sample del Browser para añadirlo a un canal nuevo (LYNX)` añade un canal nuevo con el sample, y siempre en el diseño Clip-launch |
| Clic derecho › `Abrir en un canal nuevo` | Canal nuevo con el sample |
| Arrastrar al Channel Rack | Canal nuevo, o suéltalo sobre una fila para cargarlo ahí |
| Arrastrar a la Playlist | Clip de audio |
| `Enter` | Carga el archivo en el canal seleccionado |
| `Shift+Up` / `Shift+Down` | Pasa al archivo anterior o siguiente y lo carga en el canal seleccionado |

La última te permite probar distintos samples en el sitio mientras suena el patrón.

El menú de clic derecho de un sample también tiene `Enviar a la Playlist como clip de audio`, `Abrir en un canal Sampler nuevo`, `Abrir en un canal Fruity Granulizer nuevo`, `Abrir en un canal Fruity Slicer nuevo`, `Abrir en un canal Slicex nuevo` y `Analizar sample...` (abajo).

## Otros tipos de archivo

- **Proyecto**: el doble clic lo abre.
- **Archivo MIDI**: el doble clic lo abre como proyecto.
- **SoundFont o SFZ**: el clic lo preescucha, el doble clic crea un canal LYNX Soundfont (o lo carga en el seleccionado). Con un `.sf2` o `.sf3`, clic derecho › `Abrir en DirectWave` abre el preset como un canal de DirectWave nuevo y `Enviar al DirectWave seleccionado` lo carga en el canal de DirectWave seleccionado.
- **Instrumento de DirectWave, GigaStudio o Kontakt** (`.dwp`, `.dwb`, `.gig`, `.nki` sin protección): el doble clic, o clic derecho › `Abrir en un canal nuevo`, crea con él un canal de DirectWave, y `Enviar al canal seleccionado` lo carga en el canal de DirectWave seleccionado. Un `.gig` con varios instrumentos pregunta cuál quieres. Las librerías de Kontakt protegidas se rechazan.
- **Preset del Mixer**: el doble clic lo carga en los inserts del Mixer seleccionados, o arrástralo a un insert.
- **Preset de efecto**: arrástralo a un insert del Mixer.

## Base de plugins

La entrada Base de plugins lista los instrumentos y efectos integrados de LYNX SHARE y los plugins instalados. `Shift+F8` salta a ella.

- Haz doble clic en un instrumento para añadirlo como canal nuevo, o arrástralo al Channel Rack.
- Haz doble clic en un efecto para añadirlo al insert del [Mixer](/wiki/mixer/) seleccionado, o arrástralo a un insert o a una ranura de efecto.
- Haz clic derecho en un plugin y elige `Renombrar...` para renombrarlo. No tiene tecla por defecto: `F2` es la tecla de FL Studio para la coincidencia anterior de la búsqueda.
- Haz clic derecho en un plugin y elige `Mover a carpeta` para ordenar los plugins en carpetas. El menú de ranuras del Mixer y el menú de añadir del Channel Rack listan entonces cada carpeta superior.
## Analizar un sample

![El panel Analizar sample: tempo, tonalidad, duración en compases y sonoridad de un loop, con botones para usarlos en el proyecto](/assets/img/wiki/analyse-sample.webp)

`Herram. › Analizar sample...` abre un panel que lee un archivo de audio y te dice cómo usarlo en el proyecto. También se abre desde el menú de clic derecho de un sample en el Browser, el menú de un clip de audio en la Playlist, el menú de un canal del Channel Rack y el botón `Analizar` de una descarga reciente. Suelta un archivo o un enlace en el panel, o haz clic en `Abrir archivo...`.

| Fila | Qué muestra |
|---|---|
| `Tempo` | El tempo en BPM y qué tan segura es la lectura, a partir de los datos de tempo del archivo, su nombre o su audio. ÷2 y ×2 corrigen una lectura a la mitad o al doble de velocidad |
| `Tonalidad` | La tonalidad con su código Camelot y su tonalidad relativa, y la tonalidad y la escala que hay que poner en NewTone o Auto-Tune |
| `Duración` | La duración en compases al tempo del proyecto y al tempo propio del archivo |
| `Sonoridad` | La sonoridad integrada (LUFS) y el true peak |

- `Usar en el proyecto` pone el tempo y la tonalidad del proyecto como los del sample (los marcados; un paso de deshacer cada uno).
- `Ajustar al tempo del proyecto` ajusta el clip al tempo del proyecto con su propio tono (Auto-warp). Un archivo se añade antes a la Playlist.
- Arrastra la forma de onda a la Playlist o al Channel Rack, o usa `Enviar a la Playlist`, `Editar en el editor de audio...`, `Notas...` (Convertir a MIDI) y, para un clip de la Playlist, `Stems...`.

El análisis se ejecuta en segundo plano y se recuerda para cada archivo, así que al abrirlo de nuevo los valores aparecen al instante.

## Descargas recientes

La entrada `Descargas recientes`, tras la Base de plugins, lista los archivos de audio que llegaron a tu carpeta Descargas en los últimos 30 días, los más nuevos primero, y los archivos guardados con `Obtener audio de un enlace...`. Las descargas sin terminar quedan fuera. Señala un archivo y haz clic en `Analizar` para abrirlo en el panel de análisis.

La carpeta solo se vigila después de que abras la entrada por primera vez, con las notificaciones de cambios del sistema. Cuando llega un archivo de audio nuevo, un aviso ofrece analizarlo. Haz clic derecho en la entrada para ver `Abrir la carpeta Descargas`, `Abrir la carpeta Downloaded de LYNX`, `Obtener audio de un enlace...` y `Hide Recent downloads (Settings › LYNX extras)`. El interruptor es `Descargas recientes en el Browser (LYNX)` en los extras de LYNX, activado por defecto.

## Obtener audio de un enlace

`Herram. › Obtener audio de un enlace...`, el campo `Obtener de un enlace` del panel de análisis o un enlace soltado en el panel guardan un archivo de la web en `Documents/LYNX/Downloaded`, lo listan en Descargas recientes y lo analizan.

- Acepta enlaces directos a archivos de audio (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` y los demás tipos de audio) y elementos de Internet Archive, de los que toma el primer archivo de audio original del elemento.
- Todo lo demás se rechaza: descárgalo con tu navegador y LYNX SHARE lo lista en Descargas recientes.
- Un archivo que resulta no ser audio se borra. En modo sin conexión no se descarga nada, y nunca se sobrescribe nada.

Descarga y usa solo audio sobre el que tengas derechos: eres responsable de ello y de cumplir los términos del sitio.


## La pestaña PROYECTO

Los patrones que aparecen aquí se pueden pulsar para convertirlos en el patrón actual, abrir con doble clic en el [Piano Roll](/wiki/piano-roll/) o arrastrar a la Playlist. La sección del proyecto actual también lista el historial de deshacer: haz clic en un paso para volver a él.

## Búsqueda

Pulsa `Ctrl+F` para poner el cursor en el cuadro de búsqueda. Busca en la carpeta seleccionada (o en todas) y por debajo. En la pestaña PROYECTO busca entre los elementos del proyecto.

Tienen que coincidir todas las palabras. El cuadro también admite `OR`, un signo menos para excluir una palabra y comodines `*`:

```
kick -loop
snare OR clap
hat*.wav
```

Las carpetas se indexan en segundo plano. `Actualizar índice de búsqueda` en el menú del Browser reconstruye el índice.

## Tus propias carpetas

Usa `Añadir carpeta` en la lista de carpetas del Browser para añadir una carpeta de samples, proyectos o SoundFonts. `Opciones › Configuración de archivos (carpetas de búsqueda)` tiene las carpetas de búsqueda.

## Teclas

Las flechas, `Enter`, `F2` y `F3` necesitan que el Browser tenga el foco.

| Comando | Tecla | Qué hace |
|---|---|---|
| Mostrar el Browser | `Alt+F8` | Muestra u oculta el Browser |
| Selector de plugins | `F8` | Abre el selector de plugins a pantalla completa |
| Base de plugins | `Shift+F8` | Salta a la entrada Base de plugins |
| Búsqueda | `Ctrl+F` | Pone el cursor en el cuadro de búsqueda |
| Recorrer y preescuchar | `Up` / `Down` | Selecciona el archivo anterior o siguiente y lo reproduce |
| Cerrar carpeta | `Left` | Cierra una carpeta o va a la carpeta superior |
| Abrir carpeta | `Right` | Abre una carpeta |
| Cargar | `Enter` | Carga el archivo en el canal seleccionado |
| Recorrer y cargar | `Shift+Up` / `Shift+Down` | Pasa al archivo anterior o siguiente y lo carga en el canal seleccionado |
| Coincidencia anterior | `F2` / `Shift+F3` | Selecciona el elemento anterior que coincide con la búsqueda |
| Coincidencia siguiente | `F3` | Selecciona el siguiente elemento que coincide con la búsqueda |
| Contraer estructura | `Ctrl+Up` | Cierra todas las carpetas |

## Conviene saber

- Quitar una carpeta de la lista no la borra del disco.
- `F8` y `Alt+F8` son cosas distintas. `F8` es el selector de plugins, `Alt+F8` es el Browser.
- Los resultados de la búsqueda salen de un índice que se construye en segundo plano. `Actualizar índice de búsqueda` en el menú del Browser lo reconstruye.
- `Enter` carga el archivo en el canal seleccionado. El doble clic en un sample solo lo preescucha, salvo que esté activado el extra de LYNX `Doble clic en un sample del Browser para añadirlo a un canal nuevo (LYNX)` (el diseño Clip-launch siempre lo añade).

## Relacionado

- [Channel Rack](/wiki/channel-rack/)
- [Plugins de terceros](/wiki/plugins/)
- [Formatos de archivo](/wiki/file-formats/)
- [Deshacer e historial](/wiki/undo-history/)
- [Instrumentos y efectos](/instruments-and-effects/)
