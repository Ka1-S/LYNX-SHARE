---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE guarda texto e imagen con la canción: tus notas, la letra de la canción y un video sobre el que trabajar. Todo se guarda en el proyecto.

## Notas

Abre la ventana de notas desde el menú `Ver`. La casilla de arriba elige a qué pertenecen las notas: `Este proyecto`, la pista seleccionada de la Playlist, el insert seleccionado del Mixer, el último marcador en el cursor de reproducción o antes, o el clip seleccionado de la Playlist. El texto sigue a la selección, así que cada pista, insert, marcador y clip guarda sus propias notas.

- `Acoplar` pone la ventana junto a la Playlist, y `Separar` la vuelve a abrir en su propia ventana.
- Las notas del proyecto son el mismo texto que el panel de letras y los comentarios del proyecto. En un `.flp` son los comentarios de FL Studio.

## Letras

`Ver › Letra` abre un panel para la letra de la canción, con secciones y recuento de palabras. En el diseño Simple, el botón `Letra` de la barra de título de la línea de tiempo lo abre. Déjalo abierto mientras grabas para tener la letra delante.

## Video

1. Elige `Archivo › Importar › Archivo de video...`. El video va a una pista de video de la Playlist.
2. Haz clic derecho en la cabecera de la pista de video y elige `Abrir la ventana de video`, o elige `Ventana de video` en el menú `Ver`. La imagen se reproduce a tiempo con la canción y sigue la posición de reproducción cuando la arrastras.
3. Haz clic derecho en el clip de video para `Extraer el sonido a un clip de audio`, o arrastra sus bordes para recortarlo. `Alt` al arrastrar sale de la cuadrícula de fotogramas.

Debajo de la imagen están un fotograma atrás, reproducir / detener y un fotograma adelante, el timecode y el número del fotograma. Las flechas izquierda y derecha avanzan un fotograma mientras la ventana de video tiene el foco, y la barra espaciadora reproduce como en la ventana principal. El número cuenta los fotogramas desde el inicio de la canción a la velocidad de fotogramas del proyecto, también donde el timecode drop-frame se salta números.

Haz clic derecho en la ventana de video para `Mantener la proporción`, `Siempre visible`, `Pantalla completa` y `Timecode sobreimpreso`. La ventana vuelve con su tamaño y en su sitio cuando abres el proyecto otra vez.

La importación usa los decodificadores del sistema en Windows y macOS, y necesita FFmpeg en Linux. Para volver a escribir el video con tu mezcla, marca `Video (MP4)` bajo `Guardar también` en la ventana de exportación. Eso necesita FFmpeg en todos los sistemas. Consulta [Exportación](/wiki/exporting/) y [Solución de problemas](/wiki/troubleshooting/).

## Relacionado

- [Disposiciones](/wiki/layouts/)
- [Formatos de archivo](/wiki/file-formats/)
- [Si vienes de BandLab, FL Studio Mobile o GarageBand](/wiki/coming-from-bandlab/)
