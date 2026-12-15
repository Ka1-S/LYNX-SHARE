---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## El Mixer

![El Mixer con una tira por pista](/assets/img/learn/mixing-basics-1.webp)

1. Abre el Mixer con `F9`. Cada pista tiene una tira: nombre, pan, fader, silencio, solo y medidor.
2. La tira Master, a la izquierda, es lo que oyes y lo que escribe una exportación.

## Nivel y pan

![Un fader bajado](/assets/img/learn/mixing-basics-2.webp)

1. Arrastra un fader para ajustar el nivel de la pista. Ajusta primero los niveles, antes de cualquier efecto.
2. El potenciómetro sobre el fader coloca la pista a la izquierda o a la derecha.

Cuando haces pan con un sonido, su nivel también cambia un poco. En LYNX SHARE, como en FL Studio, una pista con el pan en el centro suena a su nivel normal (0 dB). Cuanto más giras el potenciómetro, más fuerte se oye el lado hacia el que giras, hasta 3 dB más fuerte justo en el extremo, mientras el otro lado se desvanece hasta desaparecer. Así que un sonido con el pan totalmente a la izquierda o a la derecha suena un poco más fuerte que el mismo sonido en el centro. Tenlo en cuenta al ajustar los niveles, y vuelve a comprobar el equilibrio después de llevar algo muy lejos con el pan.

Esta es la ley de paneo `Circular` de FL Studio. Los proyectos pueden usar en su lugar la ley `Triangular`, en la que el lado más fuerte nunca recibe un aumento. La elección está en `Opciones › Configuración del proyecto (tempo, compás)...`, en `Ley de paneo`. Un proyecto de FL Studio trae su propio ajuste.

## Silencio, solo y el medidor

![Solo en una pista](/assets/img/learn/mixing-basics-3.webp)

1. El interruptor verde silencia una pista; púlsalo otra vez para recuperarla.
2. `S` pone la pista en solo: solo la oyes a ella. Púlsalo otra vez para oírlo todo.
3. Vigila el medidor del Master: mantén los picos más altos fuera del rojo.

## Margen dinámico

1. Dentro de LYNX SHARE una pista o el Master pueden pasar de 0 dB sin daño: la mezcla se calcula con mucho más margen del que tiene un archivo.
2. Lo que sale de LYNX SHARE tiene un techo. La tarjeta de sonido y las exportaciones de 16 o 24 bits, MP3, OGG y M4A recortan a escala completa cada muestra que la supere. No hay soft clipper en el Master, así que los excesos suenan ásperos. Un WAV de 32 bits en coma flotante los conserva.
3. Deja unos dB de margen: baja los faders en lugar de subir el Master, o pon un limitador al final del Master.

Consulta también [Mixer](/wiki/mixer/).
