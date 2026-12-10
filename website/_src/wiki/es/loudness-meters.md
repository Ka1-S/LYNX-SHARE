---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Un medidor de fader muestra lo fuerte que es un sonido en un instante. Para juzgar una canción entera también necesitas saber cuán fuerte se percibe a lo largo del tiempo. LYNX SHARE tiene ambas cosas: los medidores de picos del Mixer y un medidor de sonoridad que sigue el estándar que usan las emisoras y los servicios de streaming (ITU-R BS.1770-4, como en EBU R 128).

## Los términos

| Nombre | Qué significa |
|---|---|
| Peak | El nivel más alto de un solo sample. Los medidores del Mixer lo muestran, con una breve retención y una luz roja de clip |
| True peak (dBTP) | El nivel más alto que alcanza el sonido entre samples, hallado con sobremuestreo de 4 veces. Puede ser más alto que el pico de sample, y es en lo que un conversor o un codificador de MP3 puede saturar |
| LUFS | Unidades de sonoridad, relativas a la escala completa. El sonido se pondera como lo oye el oído, así que los graves cuentan menos. Más alto (más cerca de 0) es más fuerte |
| Momentary | Sonoridad de los últimos 0,4 segundos |
| Short-term (`S`) | Sonoridad de los últimos 3 segundos |
| Integrated (`I`) | Sonoridad de toda la canción desde el último reinicio. El silencio y las partes muy bajas se dejan fuera |
| LRA | Rango de sonoridad: cuánto se mueve la sonoridad a lo largo de la canción, en LU. Un máster pop plano tiene un rango pequeño, una mezcla de cine uno grande |
| Correlation | Cuánto coinciden el lado izquierdo y el derecho: +1 es mono, 0 es amplio, por debajo de 0 significa fuera de fase y una reproducción en mono pierde sonido |

## Medir el Master

1. Abre `Opciones › Mixer` y activa `Medidor de sonoridad junto al Master (LYNX)`. También está en el menú del Mixer.
2. Reproduce la canción entera, con el Master fuera del rojo.
3. Lee `S`, `I` y `TP` en el panel junto a la tira del Master. `S` es la sonoridad a corto plazo, `I` la sonoridad integrada desde el último reinicio y `TP` el true peak. Haz clic en `Reset` para empezar de nuevo.

El panel dibuja barras con una línea que las cruza para la sonoridad integrada. Un valor no muestra nada hasta que se ha medido suficiente sonido, al menos 3 segundos para el valor a corto plazo. El medidor está desactivado por defecto y no cuesta nada de CPU cuando lo está.

El menú `Ver` del Mixer también tiene `Valores de pico bajo los medidores (LYNX)`, que imprime el pico más alto bajo cada tira, y `Barras de correlación (LYNX)`. `Alt+click` en un medidor borra de una vez todas las luces de clip y retenciones de pico.

## El medidor completo en Apex Limiter

Haz clic en `LUFS` en Apex Limiter para ver la sonoridad momentary, short-term e integrated, el rango de sonoridad y el pico. Una caja `Objetivo de sonoridad` dibuja una línea en las barras. Sus opciones son `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` y `-9 LUFS`. Un interruptor elige entre pico de sample y true peak, y `Reset` vuelve a empezar la medición. Consulta [Plugins](/wiki/plugins/).

## A qué apuntar

| Dónde suena | Un objetivo habitual |
|---|---|
| Servicios de streaming | Alrededor de -14 LUFS integrados. Muchos bajan las canciones más fuertes hasta aproximadamente este nivel |
| Emisión, TV y radio en Europa | -23 LUFS integrados (EBU R 128) |
| Másters fuertes para club o descarga | De -11 a -9 LUFS, lo que deja poco rango dinámico |
| Cualquiera de ellos | True peak por debajo de -1 dBTP, para que el archivo convertido no sature |

Los objetivos son guías, no leyes. Los distintos servicios difieren, y los cambian. Comprueba el de aquel al que entregas. Un número más bajo no es una canción peor: si apuntas demasiado alto pierdes pegada, y el servicio la baja de todos modos.

Para alcanzar un objetivo, mezcla con el medidor en marcha y luego usa un limitador o `Archivo › Exportar › Masterizar...` (`Ctrl+Alt+M`). La exportación Master ofrece `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` y `-23 LUFS`. Mantiene los picos por debajo de -1 dB de true peak y te dice lo que hizo, por ejemplo `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Relacionado

- [Mixer](/wiki/mixer/)
- [Exportación](/wiki/exporting/)
- [Fundamentos de mezcla](/learn/mixing-basics/)
