---
source: 06619d7a27
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dos extras de LYNX SHARE hacen que la app se pueda tocar sin ratón ni teclado. Ambos están desactivados hasta que los activas, y ambos se pueden ignorar sin ningún coste.

## Pantalla táctil

El modo táctil está pensado para portátiles y tabletas con pantalla táctil. El ratón sigue funcionando como antes.

1. Cuando LYNX SHARE detecta un dedo por primera vez, ofrece `Activar el Modo táctil`. También puedes usar `Ver › Modo táctil` en el diseño simple, o el interruptor en `Opciones › Extras de LYNX...`.
2. Usa los dedos.

| Gesto | Qué hace |
|---|---|
| Toque | Un clic |
| Arrastrar | Un arrastre de ratón. El dedo puede moverse hasta unos 10 píxeles y seguir contando como un toque |
| Pulsación larga (aproximadamente medio segundo) | Un clic derecho en ese lugar: el menú de lo que hay bajo tu dedo. Funciona en todos los diseños |
| Pulsación larga en un potenciómetro | Abre una ventana emergente de valor con botones `-` y `+` |
| Dos dedos moviéndose juntos | Desplaza la línea de tiempo y el editor |
| Pellizco | Hace zoom en la línea de tiempo y el editor |

En el [diseño simple](/wiki/simple-layout/), el modo táctil también hace los controles del tamaño de un dedo (igual que `Controles grandes (tamaño táctil)` en el menú `Ver`). El desplazamiento con dos dedos y el pellizco funcionan solo en el diseño simple. En los demás diseños tienes toque, arrastrar y pulsación larga.

Para tocar notas con un dedo, consulta el teclado táctil en [Controladores MIDI](/wiki/midi-controllers/).

## Mando de juego

Un mando de juego controla el transporte y se puede vincular a cualquier control. Funciona en Windows con mandos de tipo Xbox. En otros sistemas, al marcarla aparece `Los mandos de juego aún no son compatibles con este sistema. Usa un controlador MIDI en su lugar.`

1. Conecta el mando.
2. Abre `Opciones › Configuración MIDI...` (`F10`) y marca `Usar un mando de juego`.
3. LYNX SHARE muestra `Mando de juego conectado`. Muestra `Mando de juego desconectado` cuando lo desconectas.

### El mapa por defecto

| Control | Qué hace |
|---|---|
| `A` | Reproducir / detener |
| `B` | Grabar |
| `X` | Deshacer |
| `Y` | Metrónomo |
| Cruceta arriba / abajo | Pista anterior / pista siguiente |
| Cruceta izquierda / derecha | Un compás atrás / un compás adelante |
| `LB` / `RB` | Patrón anterior / patrón siguiente |
| `Inicio` | La ventana de exportación |
| `Atrás` (mantener) | Muestra una imagen de todo el mapa |
| `LT` / `RT` | Baja / sube el volumen de la pista seleccionada mientras se mantiene, 12 dB por segundo a pulsación completa |
| Stick izquierdo, izquierda y derecha | El pan de la pista seleccionada |
| Stick derecho | Libre: vincúlalo a cualquier potenciómetro |

### Vincular un botón o stick a un control

Cada botón y stick también envía un controlador MIDI por el canal 16. Los botones envían 127 al pulsarlos y 0 al soltarlos. Los sticks y los gatillos envían de 0 a 127, con los sticks centrados en 64.

1. Haz clic derecho en un potenciómetro y elige `Vínculo rápido: mueve un control del controlador (LYNX)`.
2. Mueve el stick o pulsa el botón del mando.

El vínculo funciona como cualquier otro [vínculo de controlador MIDI](/wiki/midi-controllers/). Los controladores usados son del 102 al 115 para los 14 botones, 20 y 21 para los gatillos y del 116 al 119 para los ejes de los sticks.

## Relacionado

- [Diseño simple](/wiki/simple-layout/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Configuración](/wiki/settings/)
