---
source: 75dc973e74
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Cualquier teclado MIDI o controlador de pads funciona con LYNX SHARE. Algunos se configuran solos. Los demás necesitan unos pocos clics por mando o botón.

## 1. Actívalo

1. Enchufa el controlador y abre `Opciones › Configuración MIDI...` (`F10`).
2. Márcalo en `Dispositivos de entrada`. Si no aparece en la lista, haz clic en `Actualizar lista de dispositivos`.
3. Toca una tecla. Suena el canal seleccionado en el [Channel Rack](/wiki/channel-rack/).

Un controlador suele mostrar dos o más puertos. El primero suele llevar las teclas y los pads. Un segundo, a menudo con `DAW`, `MCU` o `MIDIIN2` en el nombre, lleva los botones de transporte, los faders y las luces. Marca los dos.

## 2. Mira si se configura solo

Mira `Tipo de controlador` junto a cada puerto.

- El nombre de un perfil entre paréntesis: los botones, faders, mandos, pads y luces ya están configurados. Ve al paso 5.
- `Controlador genérico`: tu controlador toca notas. Vincula sus otros controles como en los pasos 3 y 4.

Estos tienen un perfil. La mayoría funciona por un segundo puerto y algunos necesitan un ajuste en el aparato.

| Controlador | Qué hacer primero |
|---|---|
| Arturia MiniLab 3 | Activa su puerto `MiniLab 3 MCU` |
| Arturia KeyLab Essential mk3 | En el MIDI Control Center de Arturia, pon el modo DAW en Mackie Control y activa el puerto `MCU/HUI` |
| Novation Launchkey MK3 | Marca su segundo puerto (`DAW`) |
| Akai APC Key 25 mk2 | Marca su segundo puerto |
| Korg nanoKONTROL2 | Enciéndelo en un modo Mackie Control y luego elige su tipo a mano |
| Otro controlador con un modo Mackie Control | Ponlo en ese modo. Si no se reconoce por el nombre, elige `Mackie Control Universal` a mano |

Los perfiles se escribieron a partir de los documentos de los fabricantes. Todavía no se han probado en un aparato real, así que [cuéntanos](https://github.com/Ka1-S/LYNX-SHARE/issues) cómo funciona el tuyo.

El Akai MPK mini y el Akai Fire aún no tienen perfil. Vincúlalos como en los pasos 3 y 4.

## 3. Vincular un mando o un fader

1. Haz clic derecho en el mando o fader en LYNX SHARE.
2. Elige `Vínculo rápido: mueve un control del controlador (LYNX)`.
3. Mueve el mando o fader de tu controlador. Queda vinculado, y el vínculo se guarda con el proyecto.

Para los mandos de un instrumento, abre el instrumento y haz lo mismo en cada mando.

## 4. Vincular reproducir, detener, grabar y los clips

1. Elige `Opciones › Modo de asignación MIDI`. En el [diseño Clip-launch](/wiki/layouts/) pulsa `Ctrl+M`.
2. Todo lo que se puede asignar aparece coloreado. Haz clic en reproducir, detener o grabar. En el diseño Clip-launch también puedes hacer clic en un clip, una escena o `Grabación de sesión`.
3. Pulsa el botón o pad de tu controlador.
4. Desactiva `Modo de asignación MIDI` de la misma forma. Las asignaciones ya funcionan.

Si los botones de transporte de tu teclado pueden enviar MMC (MIDI Machine Control), elígelo en el teclado, con el número de dispositivo 127 (todos) o 0. Reproducir, detener y grabar funcionan entonces sin vincular nada, y rebobinar y avanzar se mueven un compás. Una pulsación que llega a la vez como MMC y como nota asignada cuenta una sola vez. Su interruptor es `Reproducir, detener y grabar con botones MMC (LYNX)` en los ajustes MIDI, activado de forma predeterminada.

## 5. Tocar clips con los pads

Elige `Ver › Diseño › Lanzamiento de clips (Ableton Live)` para ver la cuadrícula de clips. Con un Akai APC Key 25 mk2 o un Novation Launchkey MK3, los pads muestran una parte de ella. Con cualquier otro controlador, asigna los pads que quieras como en el paso 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Cambiar los pads de pasos a clips | Shift + Play | Device Lock |
| Tocar un clip, o grabar en una ranura vacía de una pista armada | Su pad | Su pad |
| Tocar una escena | Scene Launch, un botón por fila | El botón `>` toca la fila superior |
| Detener | Un botón de pista, o Stop All Clips | Stop / Solo / Mute detiene todos los clips |
| Ir a otras pistas y escenas | Shift + los botones de pista 1 a 4 | Los botones de pista y de escena |

Un pad encendido contiene un clip. Se pone verde mientras el clip suena, parpadea mientras el clip espera su turno y está rojo mientras graba.

## Si no pasa nada

- En Windows, muchos controladores solo los puede usar un programa a la vez. Cierra los demás programas de música y la aplicación del fabricante, y luego haz clic en `Actualizar lista de dispositivos`.
- Las luces siguen apagadas: lee la línea junto a `Tipo de controlador`. Indica el puerto al que se envían las luces.
- Un mando o fader de un perfil no hace nada al principio: toma el control cuando llega al valor de la pantalla, para que nada salte. Uno que vinculaste a mano mueve el valor al instante. Activa `Pickup (modo de recogida)` en los ajustes MIDI para que también espere.

¿Algo va mal en el tuyo? [Cuéntanoslo](https://github.com/Ka1-S/LYNX-SHARE/issues), por favor.

## Relacionado

- [Controladores MIDI](/wiki/midi-controllers/)
- [Disposiciones](/wiki/layouts/)
- [Grabación](/wiki/recording/)
- [Tocar un sintetizador de hardware](/wiki/hardware-synth/)
