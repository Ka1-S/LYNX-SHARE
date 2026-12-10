---
source: 635e7ab650
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
FL Studio abre un proyecto a la vez. LYNX SHARE puede mantener varios abiertos uno al lado del otro, por ejemplo para copiar una parte de una canción antigua en una nueva. Cada proyecto tiene su propia ventana.

## Abrir un segundo proyecto

1. Elige `Archivo › Abrir en una ventana nueva`.
2. Elige `Abrir...` para un archivo, `Proyecto de inicio` para uno nuevo, o uno de tus proyectos recientes.
3. Se abre una segunda ventana de LYNX SHARE con ese proyecto. La primera se queda como está.

Cada ventana es un programa aparte. Si una de ellas falla, las demás siguen funcionando. Cerrar una no cierra las demás.

## Cambiar entre ventanas

Cuando hay más de una ventana abierta, aparece un menú `Ventana` antes de `Ayuda`. Lista las ventanas abiertas por nombre de proyecto, con `(this window)` en la actual. Haz clic en un nombre para traer esa ventana al frente. Un proyecto que está sonando por un dispositivo lo indica junto a su nombre.

`Abrir en una ventana nueva...` también está en este menú.

## Solo una ventana reproduce

Un dispositivo de audio solo puede usarlo un programa a la vez, así que solo una ventana reproduce. En las demás, una barra dice `<device> plays in another LYNX SHARE window (<project>): only one program can use this audio device at a time.`

Para oír otro proyecto:

1. Haz clic en `Hacer que esta ventana sea la que suena` en la barra, o elígelo en el menú `Ventana`.
2. La ventana que estaba reproduciendo suelta el dispositivo y esta lo toma.

Si la otra ventana está grabando o renderizando, se niega y una indicación lo dice. Inténtalo de nuevo cuando termine. Cuando se cierra la ventana que reproducía, la siguiente que quiera el dispositivo lo toma.

## Copiar entre ventanas

Copiar y pegar pasan por el portapapeles del sistema, así que puedes copiar notas, clips o canales en una ventana y pegarlos en la otra.

## Conviene saber

- No abras el mismo archivo de proyecto en dos ventanas. Ambas pueden guardar, y gana el último guardado.
- Hacer doble clic en un archivo `.lynx` en tu gestor de archivos mientras LYNX SHARE está en marcha abre otra ventana en Windows y Linux. En macOS, el archivo se abre en la ventana que ya está en marcha.

## Relacionado

- [Configuración de audio](/wiki/audio-setup/)
- [Instalar](/wiki/install/)
- [Sesiones en línea](/wiki/online-sessions/)
