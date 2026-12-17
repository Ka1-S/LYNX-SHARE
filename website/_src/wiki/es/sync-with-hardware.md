---
source: 133cd474e0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
La sincronización mantiene dos máquinas al mismo tempo y en el mismo punto de la canción. LYNX SHARE puede ser el líder (envía) o el seguidor (recibe un reloj). Ambas cosas están en la página MIDI: `Opciones › Configuración MIDI...` o `F10`.

## Ser el líder: enviar sincronización

1. Bajo `Dispositivos de salida`, busca tu dispositivo. Haz clic en `Actualizar lista de dispositivos` si no aparece.
2. Marca `Enviar sincronización maestra`.
3. Elige qué enviar en la caja de al lado:

| Opción | Qué envía |
|---|---|
| `MIDI clock` | 24 pulsos por negra, con Start, Continue, Stop y Song Position Pointer. Lo mejor para cajas de ritmos, secuenciadores y equipo modular |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code a velocidad de cine o PAL |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC a 30 fotogramas por segundo |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC a la velocidad NTSC |

MTC envía el tiempo de la canción como cuartos de fotograma, más un fotograma completo cuando la posición salta. Úsalo con grabadoras estilo cinta y software de video. Usa `MIDI clock` para cualquier cosa que trabaje a un tempo.

4. Pulsa reproducir. El otro dispositivo arranca con LYNX SHARE.

`Desplazamiento (ms)` desplaza la sincronización de -1000 a 1000 ms. Un valor positivo la envía más tarde, uno negativo más pronto. Úsalo cuando el equipo se retrasa. Cada salida tiene su propio desplazamiento.

`Enviar all notes off` envía un mensaje de all notes off al dispositivo cuando arranca LYNX SHARE y después de una exportación. Cuando saltas a otro punto con `Reiniciar plugins en el transporte` activado, también envía all notes off en todos los canales MIDI (CC 123), así que no se queda ninguna nota colgada.

## Ser el seguidor: reloj externo

Bajo `Sincronización externa`, elige una entrada en `Sincronizar con clock externo`. La entrada se activa por ti en `Dispositivos de entrada`.

LYNX SHARE sigue entonces el tempo, el Start, el Continue, el Stop y el Song Position Pointer del reloj. Promedia el tempo durante unos pocos tiempos para no saltar con cada pequeña oscilación, e ignora cambios por debajo de 0,1 BPM. Si se aleja del pulso, vuelve con un pequeño cambio de velocidad. Una diferencia grande lo hace saltar al punto correcto.

`Desplazamiento de la sincronización externa (milisegundos)` hace que LYNX SHARE suene más tarde con un valor positivo y más pronto con uno negativo. La línea de debajo muestra el estado: `Sin clock`, `Listo, sin clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM`, o `¡Clock demasiado rápido!`.

## Conviene saber

- LYNX SHARE también sigue el MIDI Time Code en la misma entrada cuando no llega MIDI clock: empieza en la posición del código de tiempo, toca al tempo propio del proyecto (el MTC no tiene tempo), se mantiene a menos de dos fotogramas y se detiene cuando el código se detiene. La línea de abajo muestra entonces `Siguiendo MIDI Time Code` y la posición.
- Un tempo fijado por el reloj no cambia el tamaño de los clips de audio. Fija el tempo final en el proyecto si necesitas que el audio encaje.
- Puedes enviar sincronización y además tocar notas en un sintetizador de hardware. Consulta [Tocar un sintetizador de hardware](/wiki/hardware-synth/).

## Relacionado

- [Controladores MIDI](/wiki/midi-controllers/)
- [Tocar un sintetizador de hardware](/wiki/hardware-synth/)
- [Configuración de audio](/wiki/audio-setup/)
