---
source: fbeb7f84ed
---
![El diseño de lanzamiento de clips: una cuadrícula de clips y escenas a la izquierda, el Selector y la Playlist a la derecha](/assets/img/cliplaunch.webp)

Cambia con el botón de diseño junto a los menús o con `Ver › Diseño`, la primera fila del menú Ver, que muestra el diseño en uso (por ejemplo, `Diseño: Patrón`). Ambos ofrecen `Patrón (FL Studio)`, `Lanzamiento de clips (Ableton Live)` y `Simple (BandLab)`. La misma opción está en `Opciones › Configuración general`, bajo Diseño. La elección se conserva al cerrar el programa. La primera vez que arranca LYNX SHARE, una tarjeta de bienvenida pregunta de dónde vienes y elige el diseño que encaja.

El diseño Patrón, el predeterminado, funciona como FL Studio: el Channel Rack, los patrones, el Piano Roll, la Playlist y el Mixer. El diseño de lanzamiento de clips, al estilo de Ableton Live, añade una cuadrícula de clips con escenas junto a la Playlist, un mezclador de sesión y las vistas de clip y de dispositivo; los patrones y el Channel Rack siguen disponibles. El diseño simple mezcla el estilo accesible de una sola ventana de BandLab con la forma de trabajar de FL Studio Mobile: pistas y línea de tiempo, loops, pads y grabación rápida. Al cambiar solo se mueven las ventanas: el proyecto sigue siendo el mismo.

## Lanzar clips en la cuadrícula

1. Elige `Ver › Diseño › Lanzamiento de clips (Ableton Live)`. La cuadrícula de clips aparece junto a la Playlist.
2. Haz clic derecho en una ranura vacía, elige `Poner un patrón aquí` y selecciona un patrón. Con doble clic en una ranura vacía se pone allí el patrón actual.
3. Haz clic en el triángulo a la izquierda del clip para lanzarlo. Si el transporte está detenido, arranca.
4. Haz clic en el triángulo de una escena, en la columna `Escenas`, para lanzar todos los clips de esa fila.
5. Haz clic en `Detener todos los clips` para detenerlos.
6. Haz clic en `Volver a la Playlist` para que las pistas vuelvan a reproducir sus clips de la Playlist.

## Qué cambia en pantalla

- La cuadrícula de clips se muestra junto a la Playlist. Las pistas de la Playlist son las columnas y las escenas son las filas.
- La barra de título de la Playlist gana un selector `Ambos`, `Cuadrícula`, `Canción`. `Cuadrícula` muestra solo la cuadrícula, `Canción` solo la Playlist.
- La primera vez, el Channel Rack queda oculto. `F6` o su botón de la barra de herramientas lo muestra.
- Se activan los carriles de automatización de la Playlist.
- El diseño de la ventana se guarda por estilo, así que cada estilo vuelve como lo dejaste.
- Bajo la cuadrícula, el botón `Mixer` muestra u oculta el mixer de Session, como en Ableton Live: `Entrada/Salida` (`Audio desde`, `Monitor`, `Audio hacia`), `Envíos`, `Retardo de pista`, y el volumen de cada pista con su activador, solo, botón de armado y medidor, además de la tira `Principal`.
- `Grooves`, bajo la cuadrícula, muestra el Groove Pool. `Aplicar groove a las notas` escribe un groove en las notas de un clip MIDI.
- Los botones `MIDI` y `Tonalidad` inician el MIDI Map Mode y el Key Map Mode. Mira [Controladores MIDI](/wiki/midi-controllers/).

## La cuadrícula

Un clip lanzado no arranca de inmediato. Espera al siguiente punto de cuantización de lanzamiento, y su triángulo parpadea hasta entonces. La caja de abajo de la cuadrícula fija la cuantización de lanzamiento global, que usan todos los clips puestos en `Global`. Una detención espera de la misma manera.

Haz clic derecho en un clip para ver sus ajustes.

| Ajuste | Qué hace |
|---|---|
| `Cuantización de lanzamiento` | Cuándo arranca este clip: `Global`, `Ninguno`, `8 compases` hasta `1/32` |
| `Modo de lanzamiento` | `Disparo`, `Gate`, `Alternar` o `Repetir` |
| `Legato (mantener la posición)` | El clip toma la posición de reproducción del clip que sonaba antes en esa pista |
| `Bucle` | Activado: el clip se repite. Desactivado: suena una vez y luego la pista se detiene |
| `Acción de seguimiento` | Qué ocurre tras el clip: dos acciones con una probabilidad cada una, y el tiempo tras el cual actúan |
| `Crear cadena de acciones siguientes` | Con varios clips seleccionados: cada uno suena una vez y pasa al siguiente, y el último salta de nuevo al primero, como en Ableton Live |
| `Delete` | Vacía la ranura |

Haz clic derecho en una ranura vacía para ver `Botón de parada (una escena detiene esta pista aquí)`. Al hacer clic en el cuadrado a la izquierda de una ranura vacía, esa pista se detiene. Haz clic derecho en una escena para ver `Insertar escena`, `Añadir escena debajo`, `Eliminar escena`, `Renombrar escena...` y el tempo de la escena.

Los clips se pueden cortar, copiar, pegar y duplicar (`Ctrl+D`) desde su menú, y arrastrar entre ranuras y hacia o desde la Playlist. Un patrón o un sample arrastrado desde el Browser, o archivos de audio soltados desde fuera, rellenan la ranura en la que caen, y el audio soltado se ajusta al tempo del proyecto. El menú de una escena también tiene `Duplicar` y `Capturar e insertar escena`, que pone los clips que suenan ahora en una escena nueva. `Ver › Tempo y compás de las escenas` muestra un tempo y un compás para cada escena.

El menú de la ranura también tiene dos opciones para toda la cuadrícula: `Devolver las pistas a la Playlist al detener el transporte` y `Acciones siguientes en toda la cuadrícula`.

| Comando | Tecla | Qué hace |
|---|---|---|
| Mover | Teclas de flecha | Selecciona otra ranura |
| Lanzar clip | `Enter` | Lanza el clip seleccionado |
| Lanzar escena | `Ctrl+Enter` | Lanza la escena seleccionada |
| Crear cadena de acciones siguientes | `Ctrl+Shift+Enter` | Encadena los clips seleccionados |
| Borrar clip | `Del` | Vacía la ranura seleccionada |
| Draw Mode | `B` | Un arrastre en un carril de automatización dibuja pasos tan anchos como la cuadrícula, o a mano alzada con el ajuste desactivado o `Alt` pulsado, como en Ableton Live. También en `Opciones` |

## Sets de Ableton Live

Cuando abres un set de Live, sus clips y escenas de Session pasan a la cuadrícula de clips, con sus ajustes de lanzamiento. `Archivo › Exportar › Set de Ableton Live (.als)` escribe la cuadrícula de vuelta como clips de Session. `Opciones › Configuración general` tiene `Clips de sesión de sets de Live`, donde `Playlist, después del arreglo` los coloca en la Playlist.

## El diseño simple

`Ver › Diseño › Simple (BandLab)` es una sola ventana con las pistas y la línea de tiempo, al estilo de BandLab y FL Studio Mobile, y va bien para una primera canción. `Ver › Panel de la pista` muestra bajo la línea de tiempo un panel para la pista seleccionada, con las pestañas `Efectos`, `Instrumento`, `Teclado` y `Editor`. En este diseño, el menú `Ayuda` tiene `Tour de la primera canción` y `Pantalla de bienvenida...`, que ofrece una primera canción en siete pasos, una canción de demostración o un proyecto vacío. Mira [Diseño Simple](/wiki/simple-layout/).

`Letra`, `Notas` y `Igualar a la referencia...` en el menú `Ver`, y `Voz limpia` en el menú de un insert del Mixer, están en todos los diseños. En el diseño simple, `Voz limpia` también está en el menú de una pista.

## Volver atrás

Elige `Ver › Diseño › Patrón (FL Studio)`. Vuelve el diseño de ventana que tenías en el diseño Patrón, y los carriles de automatización recuperan el ajuste que tenían antes. Los clips de la cuadrícula se quedan en el proyecto.

## Conviene saber

- Una pista que lanzó un clip queda en silencio en la Playlist hasta que pulsas `Volver a la Playlist`. La opción `Devolver las pistas a la Playlist al detener el transporte` lo hace por ti en cada detención.
- Las teclas nuevas de la cuadrícula (`B`, `Q`, `Ctrl+M`, `Ctrl+K` y otras) actúan así solo en el diseño Clip-launch. En el diseño Patrón conservan el significado de FL Studio.
- Una escena en 6/8 toca un compás de tres tiempos, porque el metro cuenta negras.
- Las follow actions existen para clips, no para escenas.
- Los carriles de automatización activados a mano en el diseño de lanzamiento de clips no se conservan al volver.
- Con el diseño Patrón seleccionado, no se carga nada de la cuadrícula.
- En el diseño de lanzamiento de clips la canción sigue sonando más allá de su último clip, como el Arrangement de Ableton Live, así que los clips lanzados siguen sonando. Con la región de bucle activada, hace bucle. Los diseños Patrón y Simple vuelven al principio al final de la canción, como FL Studio.

## Relacionado

- [Playlist](/wiki/playlist/)
- [Si vienes de Ableton Live](/wiki/coming-from-ableton/)
- [Importar proyectos](/wiki/importing-projects/)
- [Lo que solo hace LYNX: diseños](/why/#workflows)

La tercera entrada es una ventana para una primera canción. Mira [Diseño sencillo](/wiki/simple-layout/).
