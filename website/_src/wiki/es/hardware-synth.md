---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Un canal `MIDI Out` no produce sonido por sí mismo. Envía MIDI a un teclado, módulo de sonido o caja de ritmos que conectas al ordenador. LYNX SHARE envía las notas en el momento en que las oirías, así que el hardware se mantiene a tiempo con el resto de la canción.

## Configurarlo

1. Conecta el sintetizador. Abre `Opciones › Configuración MIDI...` (`F10`). Bajo `Dispositivos de salida` debería aparecer tu dispositivo. Si no aparece, haz clic en `Actualizar lista de dispositivos`. La página dice `No se encontraron dispositivos de salida MIDI.` cuando no hay nada conectado.
2. Dale al dispositivo un número de `Puerto`, por ejemplo 1. El número es solo un nombre que vincula los canales con los dispositivos.
3. En el [Channel Rack](/wiki/channel-rack/), haz clic en la caja `+ añadir canal` y añade `MIDI Out`. Está en el menú de instrumentos, bajo `MIDI`.
4. Abre el canal. Pon su `Puerto` en el mismo número y elige el canal MIDI que escucha tu sintetizador (de 1 a 16).
5. Escribe notas para el canal en el [Piano Roll](/wiki/piano-roll/), o tócalo. El sintetizador las reproduce.

Un puerto puede tener varios dispositivos, y un dispositivo puede ser tocado por varios canales. Los plugins cuyo puerto de entrada MIDI es el mismo número también tocan el canal.

## Qué envía el canal

La ventana muestra 72 controles en 8 páginas, 9 potenciómetros por página.

| Elemento | Qué hace |
|---|---|
| Notas | Note on y note off. `Asignar el color de la nota al canal MIDI` envía cada nota por el canal de su color |
| Patch y `Bank MSB / LSB` | Program change, con un bank select opcional antes |
| Controles | Cada potenciómetro envía un controlador (CC), RPN, NRPN, aftertouch de canal o una nota. Haz clic derecho en un potenciómetro y elige `Configurar...` para fijar su `Tipo`, `Controlador`, `Rango` y `Canal forzado` |
| `Enviar panorama, volumen y tono` | El pan, el volumen y el tono propios del canal salen como CC 10, CC 7 y pitch bend |
| `Reset` | Envía all controllers off (CC 121) y el resto del reinicio |
| `Enviar ahora todos los valores de control` | En el menú `Opciones`. Vuelve a enviar el valor de cada control activo |

Los potenciómetros se mueven con clips de automatización y eventos de patrón, como cualquier otro potenciómetro. `Presets` carga y guarda un conjunto de controles como un preset `.fst` de FL Studio. Tus propios presets están en `Mis presets`.

## Tiempos

LYNX SHARE calcula cuándo oirías cada nota: el inicio del bloque, más el búfer, más la latencia de salida del dispositivo de audio, más el retardo de los plugins que van antes. Envía el mensaje en ese momento. Si el sonido de tu sintetizador también se reproduce por el dispositivo de audio, ambos se mantienen juntos.

Las notas que siguen sonando cuando detienes la reproducción se terminan, así que no se queda nada colgado.

## Lo que aún no funciona

- Los mensajes SysEx no se envían a puertos de hardware.
- En Linux un mensaje puede salir unos milisegundos tarde. Es más fiable con la prioridad de tiempo real configurada, como se explica en [Configuración de audio](/wiki/audio-setup/).
- No hay un instrumento combinado que envíe MIDI a un sintetizador y devuelva su audio con compensación de retardo. Conecta el audio del sintetizador a una entrada y úsalo en un insert del Mixer, o usa un [Hardware Insert](/wiki/hardware-outputs/).
- El camino se probó sin un puerto real, con un sustituto. Infórmalo si falla con tu dispositivo.

Para sincronizar también el reloj del sintetizador, consulta [Sincronizar con hardware](/wiki/sync-with-hardware/).

## Relacionado

- [Sincronizar con hardware](/wiki/sync-with-hardware/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Channel Rack](/wiki/channel-rack/)
- [Enviar a equipo externo](/wiki/hardware-outputs/)
