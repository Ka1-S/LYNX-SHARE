---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
El medidor `CPU` de la barra de herramientas muestra cuánto de un núcleo del procesador usa el audio. 100 % significa que un núcleo está ocupado durante todo el tiempo que dura el audio. Cuando se acerca al tope, el sonido cruje. Los pasos siguientes van de lo más rápido a lo más grande.

## 1. Encuentra lo que pesa

1. Abre `Herram. › Monitor de rendimiento de plugins...` (un doble clic en el medidor `CPU` también lo abre).
2. Reproduce la canción. Cada plugin o efecto integrado es una fila, con `Ahora`, `Promedio`, `Pico`, `Más larga` y `Picos`.
3. Haz clic en una columna para ordenar. `Solo plugins` oculta los instrumentos y efectos propios de LYNX SHARE. `Congelar` detiene los números para que puedas leerlos, y `Reiniciar al reproducir` reinicia los promedios cada vez que pulsas play.
4. Mira `Más larga` y `Picos`. Un plugin cuya llamada individual tarda cerca de la mitad del tiempo del buffer es el que hace que el sonido se entrecorte, aunque su promedio sea bajo.

Cuando el sonido se corta, el aviso también nombra el canal o efecto más lento de ese bloque. Consulta [Solución de problemas](/wiki/troubleshooting/).

## 2. Smart disable

Un efecto o instrumento con Smart disable no se llama mientras no tiene nada que tocar, así que casi no cuesta nada cuando está en silencio. Viene activado por defecto.

- En `Opciones › Configuración de audio...`, la sección `CPU` tiene `Desactivación inteligente`. Si lo desactivas, todos los efectos se procesan todo el tiempo, diga lo que diga su propio interruptor.
- `Desactivación inteligente para nuevos plugins de instrumento` da el interruptor a cada canal de instrumento nuevo. Entonces un plugin no se llama mientras no recibe notas y su sonido lleva 4 segundos en silencio.
- El menú de la ranura del efecto y el menú de la ventana del plugin tienen `Desactivación inteligente` para un solo plugin.
- `Herram. › Macros › Alternar desactivación inteligente en todos los plugins` lo activa en todos a la vez. LYNX SHARE muestra un consejo con este elemento cuando está desactivado en muchos efectos.

Un plugin con una cola larga, como una reverb, sigue sonando hasta que su cola se apaga. Un plugin que produce sonido por sí mismo (un instrumento sin notas, un generador de ruido) no debería tenerlo activado.

## 3. Efectos pesados

La mayoría de los efectos propios de LYNX SHARE cuestan poco. Unos pocos son mucho más pesados que el resto, sobre todo los que modelan mucho o trabajan sobre todo el espectro: por ejemplo `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` y las reverbs largas. Varios instrumentos, como `Kepler`, `Morphine` y `Ogun`, también son pesados.

- Usa uno de ellos en un bus en vez de en cada canal.
- Baja la calidad o el oversampling de un efecto pesado mientras compones, y súbelos para la exportación.
- `Calidad de remuestreo` en `Opciones › Configuración de audio...` cuesta más a partir de 64 puntos. Una exportación siempre usa sinc de 32 puntos.
- Congela un canal pesado: haz clic derecho en él en el Channel rack y elige `Congelar`. Consulta [Channel rack](/wiki/channel-rack/).

## 4. Tamaño del buffer

En `Opciones › Configuración de audio...`, un `Tamaño del búfer` mayor da más margen a la CPU y menos crujidos, y uno menor responde más rápido cuando tocas un teclado. Súbelo mientras mezclas y bájalo mientras grabas. Consulta [Configuración de audio](/wiki/audio-setup/).

## 5. Render ahead

`Renderizar por adelantado (menos CPU con búferes pequeños)` está en la sección `CPU` de `Opciones › Configuración de audio...`. Viene activado por defecto. Las pistas que nadie toca en directo se renderizan un poco por adelantado en otro hilo, así que un proyecto pesado aguanta un buffer pequeño. Las entradas, los canales que tocas y todo lo que alimentan siguen en tiempo real. Una edición en una de las otras pistas puede oírse hasta unos 25 ms tarde. Si eso te molesta, desactívalo.

`Procesamiento multihilo de generadores` y `Procesamiento multihilo del mezclador` están en la misma sección. Pueden mejorar el rendimiento de la CPU en un ordenador con varios núcleos.

## ¿Qué diferencia hay?

En el ordenador del autor, los proyectos de demostración de FL Studio, Thief y Exoplanet, suenan con LYNX SHARE usando cerca de 0,4 veces la CPU que usan en FL Studio. Un set de Live con reverbs pesadas suena usando cerca de 0,6 veces su CPU en Live. Son mediciones de un solo ordenador, no una promesa, y tus plugins deciden el resto.

## Relacionado

- [Configura tu audio](/learn/audio-setup/)
- [Solución de problemas](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
