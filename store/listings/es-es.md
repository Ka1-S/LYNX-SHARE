# Store listing — Español (España) (es-es)

<!-- Format: see en-us.md.
     es-mx (and other Spanish locales) can reuse this file. -->

## Title

LYNX SHARE

## Short description

DAW gratuito y de código abierto con tres diseños en un solo programa: patrones al estilo de FL Studio (Channel Rack, Piano Roll, Playlist, Mixer), lanzamiento de clips al estilo de Ableton Live y un diseño sencillo de una sola ventana al estilo de BandLab y FL Studio Mobile. Abre proyectos .flp (también comprimidos), .als, .flm, .dawproject, .band de GarageBand y .blx de BandLab, módulos tracker y archivos MIDI, y exporta .flp, .als, .dawproject, .flm y archivos MIDI.

## Description

LYNX SHARE es una estación de trabajo de audio digital gratuita y de código abierto para crear beats y canciones. Tiene
tres diseños en un solo programa, y puedes cambiar entre ellos en cualquier momento sin modificar el proyecto:

• Patrones al estilo de FL Studio (el predeterminado): un Channel Rack con secuenciador por pasos, patrones, un Piano
Roll, una Playlist con arreglos y un Mixer con inserts, envíos y sidechain.
• Lanzamiento de clips al estilo de Ableton Live: una cuadrícula de clips y escenas, un mezclador de sesión y las vistas
de clip y de dispositivo.
• Un diseño simple que mezcla el estilo accesible de una sola ventana de BandLab con la forma de trabajar de FL Studio
Mobile: pistas y línea de tiempo, loops, pads y grabación rápida, con una primera canción guiada.

El primer inicio pregunta de dónde vienes y abre el diseño que corresponde.

Está hecho para seguir siendo ligero y rápido.

• Ligero: un motor de audio sin bloqueos (lock-free) que reparte los canales y las pistas del mixer entre los núcleos de tu CPU, se salta los canales inactivos y lee el audio largo directamente desde el disco.
• Completo: más de 100 instrumentos y efectos integrados —sintetizadores (wavetable, FM y los modelos físicos de instrumentos de láminas de LYNX Model), cajas de ritmos, samplers, ecualizadores, compresores, limitadores, reverbs, delays, corrección de afinación, visualizadores y mucho más, además de moduladores (LFO, seguidores de envolvente, secuenciadores por pasos y más) para cualquier mando.
• Tus plugins: carga instrumentos y efectos VST3, CLAP y VST2, cada uno opcionalmente en su propio proceso aislado (sandbox), para que un plugin que se cuelgue no tumbe tu sesión.
• Tus proyectos: abre proyectos de FL Studio (.flp, también comprimidos) con sus patrones, notas, mixer, automatización y samples; abre y guarda sets de Ableton Live 11/12 (.als), con los clips de Session; abre y guarda archivos DAWproject (.dawproject) para Bitwig, Studio One, Cubase y otras apps; exporta .flp de vuelta a FL Studio, guarda copias en .flm para FL Studio Mobile y exporta archivos MIDI; importa proyectos de FL Studio Mobile (.flm, parcial), de GarageBand (.band, parcial), de BandLab (.blx, parcial), de LMMS (.mmp, .mmpz, parcial) y archivos MIDI. Los instrumentos de DirectWave, SoundFont, GigaStudio (.gig), Kontakt sin protección (.nki), Decent Sampler (.dspreset) y Logic EXS24 (.exs) se abren como canales de DirectWave, y un archivo de vídeo puede ir a la Playlist y exportarse con la mezcla. LYNX SHARE no abre los archivos .bwproject propios de Bitwig: exporta un DAWproject desde Bitwig.
• Módulos de tracker: los archivos .mod, .xm, .s3m e .it se abren con sus samples, patrones y tempo, y un tracker
integrado edita las notas.
• Arregla más rápido: un carril de Secciones para partes enteras de la canción, clips de pista con sus propias notas, pistas que se ocultan o se desactivan para ahorrar CPU, una búsqueda de comandos para cada acción y dos proyectos abiertos lado a lado con copiar y pegar entre ellos.
• Haz música en compañía: envía un proyecto como un solo archivo, o edítalo en vivo con hasta tres amigos, con cifrado de extremo a extremo.
• Edición de audio: los plugins ARA 2, como Melodyne, trabajan directamente sobre los clips de audio, un editor de notas polifónico mueve y reafina notas sueltas dentro de los acordes, y el audio se convierte a MIDI.
• Baja latencia: ASIO (incluido el driver ASIO propio de LYNX SHARE, para cualquier dispositivo) y WASAPI en modo compartido y exclusivo.
• Graba audio y MIDI (también MPE), edita audio, automatiza cualquier parámetro y exporta a WAV, FLAC, MP3, OGG, AIFF, M4A o stems.
• Muestras y presets: WAV (con sus puntos de cue), AIFF, FLAC, OGG, MP3, M4A y SFZ; presets de plugins en .fst, .fxp, .fxb, .vstpreset y .lynxpreset.
• Funciona sin conexión: sin cuenta, y nada se conecta a internet hasta que tú lo dices.
• Interfaz en 15 idiomas, entre ellos español, inglés, portugués, francés, alemán, italiano, neerlandés, polaco, ruso, turco, japonés, coreano y chino.

Sin cuenta, sin suscripción, sin anuncios y sin telemetría. Un contador anónimo de sesiones existe solo como interruptor opcional, desactivado por defecto. LYNX SHARE es software libre (GNU AGPL-3.0); el código fuente está en GitHub.

LYNX SHARE es un proyecto independiente, sin afiliación ni respaldo de Image-Line ni de Ableton. FL Studio y FL Studio
Mobile son marcas de Image-Line Software; Ableton y Live son marcas de Ableton AG. Los demás nombres de productos son
marcas de sus respectivos propietarios.

LYNX SHARE está en fase beta: aún puede tener algunas asperezas; por favor, informa de cualquier problema en GitHub.

## What's new

LYNX SHARE 0.1.35 es más rápido que la 0.1.34 en cada prueba del motor (200 pistas: 17 a 20 % menos instrucciones por sample), y el silencio ahora casi no cuesta nada. Los proyectos de FL Studio suenan más cerca de FL: la automación de tempo queda a menos de un sample de FL y sus generadores nativos se renderizan como en FL. Novedades: un Master surround (5.1, 7.1, 7.1.4) con Surround Panner y exportación multicanal, ediciones razor al estilo de REAPER, las notas infinitas y Porta de FL Studio en el Piano Roll, escucha Delta por efecto, longitud de paso por fila del Channel Rack, automatización de volumen pre-FX, Suavizar sibilancias y Nivelar el clip, nuevos detectores de tonalidad, tempo y acordes, y un control remoto opcional para móviles y apps OSC. Las páginas Envolvente / instrumento y Funciones varias y las tres pestañas de la ventana del plugin son las de FL Studio. Un campo Búsqueda y un selector de diseño en la barra de herramientas, una paleta de comandos que encuentra plugins y Ayuda › Trabajar como ayudan a descubrir qué hace LYNX. Exportar a FL Studio escribe los efectos propios de FL con su automatización. Se abren instrumentos de Decent Sampler y EXS24, audio Opus y WebM y los grooves binarios de Live. Las ventanas de plugins abren al instante y se dibujan con menos trabajo; guardar ya no congela la ventana. Muchas correcciones de tus reportes, como Synth1 en Windows y el silencio y solo de pista mientras suena la canción y Sytrus sin FL Studio instalado.

LYNX SHARE 0.1.33 es una versión de funciones: los plugins nativos de FL Studio suenan sin FL Studio instalado, los efectos nativos reciben presets de fábrica, y la Playlist gana pistas fijadas y filas de Master y de retorno. Además: marcadores de stretch, samples M4A y AAC, instrumentos SoundFont, .gig y Kontakt .nki en DirectWave, la ventana Save as de FL Studio y su interruptor de efectos, y menos CPU en parada.

## Features

1. Tres diseños en un solo programa: patrones al estilo de FL Studio por defecto, lanzamiento de clips al estilo de Ableton Live o un diseño simple al estilo de BandLab y FL Studio Mobile
2. Abre FL Studio (.flp y comprimidos), Ableton Live (.als), FL Studio Mobile (.flm), DAWproject, GarageBand, BandLab, LMMS y MIDI; guarda .flp, .als, .dawproject, copias .flm y MIDI
3. Más de 100 instrumentos y efectos integrados
4. Carga plugins VST3, CLAP y VST2, opcionalmente aislados en su propio proceso
5. Audio de baja latencia: ASIO, WASAPI compartido y exclusivo
6. Motor multinúcleo que usa menos CPU y memoria que FL Studio en las canciones de demostración de FL Studio (medido en un PC)
7. Grabación de audio y MIDI, editor de audio, clips de automatización
8. Exporta a WAV, FLAC, MP3, OGG, AIFF, M4A y stems
9. Interfaz en 15 idiomas, incluido el español
10. Gratuito y de código abierto (AGPL-3.0): sin cuenta, sin anuncios, sin telemetría
11. Alojamiento de plugins ARA 2, editor de notas polifónico y conversión de audio a MIDI
12. Abre módulos de tracker (.mod, .xm, .s3m, .it) y edita las notas en un tracker integrado
13. LYNX Model: modelos físicos de marimba, vibráfono, xilófono, glockenspiel, campanas tubulares y kalimba
14. Moduladores para cualquier mando: LFO, seguidor de envolvente, ADSR, pasos, aleatorio, macro, keytrack y velocity
15. Carril de secciones, pistas que se ocultan y se desactivan, y una búsqueda que encuentra cada comando
16. Sesiones online: edita un proyecto en vivo con hasta tres amigos, con cifrado de extremo a extremo
17. Funciona sin conexión: sin cuenta y sin conexión hasta que la permitas

## Search terms

- DAW
- producción musical
- hacer beats
- estudio de música
- editor de audio
- secuenciador MIDI
- host VST

## Screenshot captions

- 01-workspace.png — El espacio de trabajo de LYNX SHARE: navegador, Playlist, Piano Roll, Channel Rack y Mixer
- 02-playlist.png — Organiza patrones, audio y automatización en la Playlist
- 03-piano-roll.png — Escribe melodías y acordes en el Piano Roll
- 04-mixer.png — Mezcla con inserts, envíos, sidechain y efectos integrados
- 05-instruments-effects.png — Secuenciador por pasos, sintetizadores integrados y el ecualizador paramétrico
- 06-audio-editing.png — Edita notas sueltas dentro de acordes en el editor de notas polifónico, o abre clips de audio en Melodyne y otros plugins ARA 2
- 07-chord-helper.png — El asistente de acordes sugiere tonalidades relacionadas y acordes prestados para el acorde seleccionado
- 08-drum-machine.png — Programa un ritmo en la caja de ritmos al estilo de BandLab del diseño simple
- 09-helix-plus.png — Helix, el sintetizador wavetable, con Helix+: un tercer oscilador, capas granular y espectral, 8 macros, LFO dibujados y efectos
- 10-song-lanes-tracker.png — El carril de secciones y la pista de acordes para las partes y los acordes de la canción, el tracker integrado y moduladores que mueven cualquier mando
