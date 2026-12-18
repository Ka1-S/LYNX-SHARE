---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La página Audio de la ventana Configuración, sin ningún dispositivo de salida elegido todavía](/assets/img/wiki/settings-audio.webp)

La página Audio de la ventana Configuración elige adónde va el sonido y de dónde vienen las grabaciones. Ábrela con `Opciones › Configuración de audio...`. El asistente de configuración (`Opciones › Asistente de configuración (idioma, audio, carpetas de plugins)...`) también prueba la salida de audio.

## Sacar sonido

1. Abre `Opciones › Configuración de audio...`.
2. Elige un `Driver`. La nota bajo la caja dice para qué sirve ese driver.
3. Elige un `Dispositivo de salida`.
4. Haz clic en `Reproducir un sonido de prueba`.
5. Mira la sección `Estado`. Muestra el driver en marcha, la frecuencia de muestreo y la latencia de salida, o `No hay ningún dispositivo de audio abierto: elige un dispositivo de salida.`

## Drivers

La caja `Driver` lista los tipos de driver de tu sistema.

| Sistema | Driver | Qué hace |
|---|---|---|
| Windows | Windows Audio (shared) | Los demás programas conservan su sonido. Windows mezcla todos los programas en pasos fijos, así que el búfer no puede bajar de ese paso |
| Windows | Windows Audio (shared, low-latency period) | Compartido, pero pide a Windows un periodo de mezcla más corto. Solo algunos drivers lo admiten |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE usa el dispositivo en solitario. Los demás programas se quedan sin sonido mientras suena |
| Windows | DirectSound (legacy) | Vía de audio antigua de Windows, con latencia alta. Para cuando fallan las demás |
| Windows | ASIO | Drivers de baja latencia. El driver ASIO de un fabricante funciona con su propio dispositivo |
| Windows | LYNX ASIO (built in) | El driver ASIO propio de LYNX SHARE, para cualquier dispositivo, en reproducción y grabación. `Configuración del driver...` elige el modo compartido o exclusivo y los dispositivos |
| macOS | Core Audio | El audio propio del sistema, compartido con los demás programas |
| Linux | PipeWire (native) | LYNX SHARE habla con PipeWire directamente. `System default` sigue la salida elegida en los ajustes de sonido del sistema |
| Linux | JACK / PipeWire | Para un servidor JACK en marcha, o PipeWire con `pipewire-jack` |
| Linux | ALSA | Habla con la tarjeta de sonido. `default` o `pipewire` comparten el dispositivo, y un dispositivo `hw:` toma la tarjeta solo para LYNX SHARE |

En Linux, el primer arranque abre el primero de PipeWire, JACK y ALSA que tenga dispositivos. Una elección guardada se conserva.

`JACK / PipeWire` necesita un servidor JACK en marcha (jackd o jackdbus), o PipeWire con `pipewire-jack`. Elige `ALSA` y un dispositivo `hw:` para la latencia más baja directo a la tarjeta de sonido. La guía de Linux, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), tiene los detalles: la configuración de prioridad de tiempo real, la nota sobre Flatpak (no tiene cliente JACK independiente) y cómo aparece LYNX SHARE en las herramientas de PipeWire.

## Los ajustes de la página

| Ajuste | Qué hace |
|---|---|
| `Driver` | El tipo de driver, de la tabla de arriba |
| `Dispositivo de salida` | Dónde suena el Master |
| `Dispositivo de entrada` | La fuente para grabar audio y para las entradas de los inserts del Mixer. `(ninguno)` por defecto |
| `Frec. muestreo` | Las frecuencias que ofrece el dispositivo |
| `Tamaño del búfer` | Los tamaños que ofrece el dispositivo, cada uno con su latencia en milisegundos. Los búferes pequeños responden más rápido al tocar. Los grandes dan más margen a la CPU, con menos chasquidos |
| `Configuración del driver...` | Abre la ventana propia del driver (drivers ASIO) |
| `Reproducir un sonido de prueba` | Reproduce un sonido de prueba por el dispositivo de salida |
| `Grabar audio de entrada` | Graba los dos primeros canales de entrada en un nuevo insert cuando no hay ningún insert armado |
| `Formato de archivo` | Las grabaciones son WAV de 24 bits o WAV de 32 bits flotante, a la frecuencia de muestreo del dispositivo |
| `Medir la ida y vuelta` | Reproduce 8 clics desde el `Salida de ping` hasta el `Entrada de ping` por un cable o un loopback, y mide el retardo para que las tomas caigan donde las tocaste. Si los clics vuelven demasiado bajos (por ejemplo, con una salida de auriculares casi al mínimo), sigue un ruido suave durante 3 segundos y el retardo se calcula a partir de él |
| `Medir de nuevo cada vez que se abra el dispositivo` | Para un loopback que queda conectado: la ida y vuelta puede cambiar un poco cada vez que arranca un driver, así que la medición se repite un segundo después de que se abre el dispositivo. Desactivado por defecto, porque reproduce los clics en la salida de ping |
| `Ajuste fino (muestras)` | Mueve todas las tomas nuevas. Un valor positivo las adelanta en la Playlist |
| `Pista del metrónomo` | La pista del Mixer por la que suena el metrónomo. `---` es el Master. El clic nunca va en una exportación |
| `Reproducir notas truncadas en el transporte` | Reproduce las notas que cruzan la posición de inicio |
| `Reiniciar plugins en el transporte` | Borra las colas de los efectos cuando empieza o salta la reproducción |

## Render ahead

`Renderizar por adelantado (menos CPU con búferes pequeños)` está activado por defecto. Está en la sección `CPU` de la página Audio, junto con `Desactivación inteligente` y las opciones multihilo. Es un extra de LYNX SHARE, no un ajuste de FL Studio.

Un búfer pequeño es bueno para tocar, pero deja al ordenador muy poco tiempo para cada trozo de sonido. Un proyecto pesado puede entonces crepitar, aunque su carga media sea baja. Render ahead da más margen a las partes lentas.

Con él activado, las partes del proyecto que nadie toca en vivo se renderizan un poco antes, en otro hilo, y se ponen en una cola de espera. El callback de audio, el código al que llama el dispositivo de sonido, solo tiene entonces que reproducir la parte en vivo y mezclar lo que ya está listo. El sonido es idéntico bit a bit al de sin él. Solo cambia cuándo se hace el trabajo.

Algunas cosas siempre siguen en tiempo real, para que las oigas al instante:

- los inserts con una entrada de audio, una salida de hardware o un insert de hardware, y los inserts que están grabando
- los canales que estás tocando: los canales seleccionados, las notas de un teclado MIDI, todo lo que acabas de tocar
- el Master y todo lo que alimentan las partes en vivo, como los envíos
- el metrónomo y las ventanas de plugin que muestran medidores en vivo

Para el resto, un cambio hecho mientras suena se oye un poco tarde: mover un mando, mover un fader, editar una nota en un patrón o la propia ventana de un plugin. Como máximo unos 25 ms. Mientras sigues girando un mando, el retardo se reduce a aproximadamente un búfer, y vuelve a crecer un cuarto de segundo después de que paras.

Detener la reproducción o saltar por la canción descarta lo que se renderizó por adelantado. Las exportaciones offline nunca usan render ahead.

Desactívalo si necesitas oír una edición en el mismo instante con un búfer grande, o si quieres probar algo contra la vía normal en tiempo real. Si tu proyecto ya funciona bien con tu tamaño de búfer, no notarás diferencia.

Todavía no hay ninguna marca en pantalla que muestre cuándo está trabajando render ahead.

## Cuando no hay sonido

- Mira primero `Estado`. Si no hay ningún dispositivo abierto, elige un dispositivo de salida.
- Prueba otro driver. En Windows, `Windows Audio (compartido)` deja que los demás programas conserven su sonido, y `DirectSound (heredado)` está para cuando fallan los demás.
- Revisa el fader del Master en el [Mixer](/wiki/mixer/) y el mando `MASTER` de la barra de herramientas.
- En modo Patrón solo suena el patrón actual. Si está vacío, no oyes nada. Pulsa `L` para el modo Canción.
- En Linux, si el sonido se corta, `Estado` muestra si el hilo de audio obtuvo prioridad de tiempo real. [Solución de problemas](/wiki/troubleshooting/) tiene el arreglo.

## Si el dispositivo de audio se detiene

Una interfaz de audio puede desaparecer en mitad de una sesión: se suelta un cable USB, se reinicia un driver o el sistema retira el dispositivo. LYNX SHARE vigila esto y no te deja adivinando.

Lo que ocurre:

1. LYNX SHARE muestra un aviso, `The audio device {name} stopped`, con el nombre del dispositivo.
2. Si estabas grabando, la grabación se detiene y la toma se conserva. El aviso lo dice: `Recording stopped and the take is kept.` Lo que llegó al archivo antes de que el dispositivo desapareciera está en la toma.
3. Mientras tanto, el sistema puede cambiar a su salida predeterminada. LYNX SHARE no lo trata como una elección tuya.
4. Cuando el dispositivo vuelve a aparecer en la lista, LYNX SHARE lo abre de nuevo con el driver, la frecuencia de muestreo y el tamaño de búfer que tenía. Lo intenta cada 2 segundos aproximadamente y se rinde tras unos 20 segundos. Un segundo aviso dice `{name} is back: LYNX SHARE uses it again`.

Si eliges otro dispositivo tú mismo en `Opciones › Configuración de audio...` mientras el primero no está, esa elección se mantiene. LYNX SHARE no vuelve atrás por su cuenta.

Si no se reabre solo:

- Comprueba que el dispositivo aparece en `Dispositivo de salida`. Elígelo de nuevo y haz clic en `Reproducir un sonido de prueba`.
- Prueba el cable y otro puerto USB, y luego `Actualizar lista de dispositivos` en la página MIDI para el equipo MIDI.
- Con un driver que necesita reiniciarse (tras una actualización, por ejemplo), elige el dispositivo de nuevo después de reiniciar el driver o el ordenador.

Los dispositivos MIDI siguen la misma idea. Un teclado que enchufas más tarde aparece en la lista `Dispositivos de entrada` sin reiniciar.

Si LYNX SHARE termina mientras abre un dispositivo, por ejemplo porque el driver se cuelga, el siguiente arranque lo anota después del mensaje sobre un final inesperado: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Elige de nuevo el dispositivo en `Opciones › Configuración de audio...` cuando su driver funcione. [Solución de problemas](/wiki/troubleshooting/) tiene más.

## Conviene saber

- ASIO solo existe en Windows.
- Con `Windows Audio (compartido)`, el búfer más pequeño es el paso de mezcla del sistema. La nota bajo la caja `Driver` da la cifra para tu dispositivo. Para menos latencia usa el modo exclusivo o un driver ASIO.
- Con PipeWire, el búfer va de 32 a 2048 muestras y la frecuencia de muestreo de 44,1 a 192 kHz. Si PipeWire mantiene su propia frecuencia, remuestrea el flujo de LYNX SHARE.
- Con PipeWire, cuando se desenchufa un dispositivo con nombre, LYNX SHARE vuelve a `System default` y conserva el tamaño del búfer.
- Si PipeWire abre el dispositivo pero nunca le pide audio a LYNX SHARE, un mensaje lo indica al cabo de un segundo y medio. Ocurre cuando no hay ningún gestor de sesiones (WirePlumber) en marcha que conecte los flujos. Inícialo, por ejemplo con `systemctl --user start wireplumber`, o elige ALSA.
- `Estado` también muestra la carga de CPU del audio y cuenta los cortes (buffer underruns). Con una entrada abierta muestra la latencia de entrada y la de ida y vuelta: la medida cuando `Medir la ida y vuelta` tiene un resultado para esta configuración y, si no, las cifras del driver.
- Los drivers suelen informar menos retardo del que hay en realidad. ASIO4ALL con una interfaz USB omite unos 4 ms, y `Windows Audio (compartido)` puede omitir mucho más. Sin una medición, las tomas caen entonces ese tiempo tarde. Mide la ida y vuelta una vez por driver, dispositivo, frecuencia de muestreo y tamaño de buffer, con un cable o un loopback de una salida a una entrada. Sin loopback nada puede medirla, y se usan las cifras del driver.
- ASIO4ALL guarda su elección de dispositivos para cada programa. Si LYNX SHARE no suena con ASIO4ALL, haz clic en `Configuración del driver...` y activa allí tu interfaz.
- En un Mac, para grabar desde un dispositivo y reproducir por otro (por ejemplo, un micrófono USB y los altavoces integrados), únelos en uno solo en Configuración de Audio MIDI: "+" › "Crear dispositivo agregado", marca los dos dispositivos y activa "Corrección de deriva" en el que no es la fuente de reloj. Luego elige el dispositivo agregado como `Dispositivo de salida` e `Dispositivo de entrada`. Dos dispositivos separados mantienen cada uno su propio reloj y en una toma larga se desfasan, lo que puede producir clics.
- Los auriculares y altavoces Bluetooth añaden un retardo propio, a menudo de 100 a 300 ms, que el controlador no informa, y muchos auriculares pasan a un modo de baja calidad mientras su micrófono está abierto. Graba y toca en directo con auriculares con cable o con la salida de tu interfaz; Bluetooth sirve para escuchar.
- Puedes listar los drivers y dispositivos sin abrir la ventana. Mira `--devices` en [Línea de comandos](/wiki/command-line/).

## Si vienes de FL Studio: sus opciones de búfer

Los ajustes de audio de FL Studio tienen cuatro interruptores de búfer. LYNX SHARE no tiene ninguno, por estos motivos:

| FL Studio | En LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Siempre activado: LYNX SHARE mezcla dentro del cambio de búfer del driver |
| `Triple buffer` (ASIO) | Usa `Renderizar por adelantado (menos CPU con búferes pequeños)` (activado por defecto) o un búfer mayor. Ambos evitan los clics cerca del máximo de CPU |
| `Use hardware buffer` (Primary Sound Driver) | Windows no mezcla DirectSound en el hardware desde Vista |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` y ASIO ya funcionan en 32 bits en coma flotante. `DirectSound (heredado)` sigue en 16 bits |

## Relacionado

- [Configuración](/wiki/settings/)
- [Grabación](/wiki/recording/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Solución de problemas](/wiki/troubleshooting/)
- [Consejos de rendimiento](/wiki/performance-tips/)
- [Enviar a equipo externo](/wiki/hardware-outputs/)
