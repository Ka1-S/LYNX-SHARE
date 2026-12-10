---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dos herramientas sacan el sonido de LYNX SHARE hacia hardware real. `Destino de salida de audio` envía un insert a las salidas de tu interfaz de audio. `Hardware Insert` es un efecto que envía el sonido fuera, lo recibe de vuelta y lo alinea con el resto de la mezcla.

Ambas necesitan un dispositivo de audio con más de una salida o entrada. Elígelo primero en [Configuración de audio](/wiki/audio-setup/).

## Enviar un insert a una salida

1. Abre el [Mixer](/wiki/mixer/) y selecciona un insert.
2. En el panel de efectos, haz clic en la caja de salida de abajo. Su menú se titula `Destino de salida de audio`.
3. Abre `Enviar a salida de hardware (opcional)`. En el Master se llama `Salida de hardware`.
4. Elige un `Par estéreo`, o una sola salida en `Mono (una salida)`.

El insert sigue sonando por el Master. La salida de hardware es una copia extra de su señal después del fader. Se retrasa para que se mantenga a tiempo con el Master.

Para una sola salida, cada canal tiene un pequeño menú:

| Opción | Qué sale |
|---|---|
| `Suma de I + D (mono)` | Izquierda y derecha mezcladas. Un sonido centrado conserva su nivel |
| `Solo lado izquierdo` | El lado izquierdo |
| `Solo lado derecho` | El lado derecho |

`Volver a solo Master` quita la salida extra. En el Master, `Volver a la salida predeterminada` vuelve al primer par, y `(ninguno)` apaga la salida propia del Master. Una opción que el dispositivo no tiene se muestra como `(no encontrado)`. La nota bajo la lista te lo recuerda cuando tu dispositivo tiene solo 2 salidas.

Úsalo para mezclas de auriculares, controladores de monitores y equipos en directo. `Archivo › Exportar` también puede escribir todas en un solo archivo: en la ventana de exportación pon `Canales` en `Salidas de hardware, un canal cada una (LYNX)`.

## Pasar una pista por equipo externo

`Hardware Insert` es un extra de LYNX SHARE. Añádelo a una ranura de efecto como cualquier efecto.

| Control | Qué hace |
|---|---|
| `Enviar`, `Return` | Nivel de salida y nivel de vuelta, 24 dB en cualquier sentido |
| `Dry/wet` | `Dry/wet` por defecto envía solo el retorno. Bájalo para mezclar el original |
| `Invertir` | Invierte la fase del retorno |
| `Salida`, `Output mono` | La salida del dispositivo a la que está enchufado tu equipo, como par o mono |
| `Entrada`, `Input stereo` | La entrada del dispositivo por la que vuelve el retorno, como par o un solo canal |
| `Ping` | Mide el viaje de ida y vuelta |

Haz esto una vez por configuración:

1. Conecta con cable la salida a tu equipo y el equipo de vuelta a una entrada.
2. Elige `Salida` e `Entrada`. Hasta que lo hagas, el editor dice `Elige la salida y la entrada a las que está conectado tu equipo`.
3. Haz clic en `Ping`. LYNX SHARE envía unos clics y escucha su llegada por el retorno. La ventana muestra el viaje de ida y vuelta en muestras y en milisegundos, y luego `Medido: retardo compensado`.

El viaje de ida y vuelta se informa como el retardo del plugin, así que las demás pistas se retrasan lo mismo y todo se mantiene a tiempo. Si un ping falla, la ventana dice por qué: no volvió ningún clic (revisa el cable y el nivel de retorno), faltaron clics, o el viaje de ida y vuelta no era estable.

Si cambias el dispositivo de audio o el tamaño del búfer, el tiempo medido ya no sirve. LYNX SHARE pregunta `Hacer ping ahora` o `Más tarde` cuando lo nota, y el insert dice `Medido para otra configuración de audio`.

## Exportaciones

El equipo no puede ir más rápido que la canción, así que una exportación normal pasa la señal seca por un Hardware Insert, retrasada igualmente para mantener la alineación. Para conservar el retorno en el archivo, marca `Renderizar a través del hardware en tiempo real` en la ventana de exportación. La exportación entonces dura lo que la canción y hay que dejar el transporte en paz. Mira [Exportación](/wiki/exporting/).

## Relacionado

- [Mixer](/wiki/mixer/)
- [Configuración de audio](/wiki/audio-setup/)
- [Grabación](/wiki/recording/)
