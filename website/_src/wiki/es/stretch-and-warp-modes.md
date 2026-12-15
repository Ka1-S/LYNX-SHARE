---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Para reproducir un sample a otro tempo sin cambiar su tono, LYNX SHARE lo estira. Hay varias formas de hacerlo y cada una va bien con un sonido distinto. El resultado se renderiza en segundo plano y se guarda en una caché, así que la primera reproducción tras un cambio puede necesitar un momento.

## Dónde elegir el modo

| Dónde | Qué modos lista |
|---|---|
| La ventana de ajustes del canal, sección `Estiramiento de tiempo`, la caja `Modo` | `Remuestrear`, `General`, `Batería / transitorios`, `Voz / mono`, `Tiempos`, `Tonos`, `Textura`, `Complejo` |
| La vista de clip de un clip de audio en el [diseño de lanzamiento de clips](/wiki/layouts/), la caja del modo de warp | `Tiempos`, `Tonos`, `Textura`, `Re-Pitch`, `Complejo`, `Complex Pro`, y debajo de una línea `General`, `Batería / transitorios`, `Voz / mono` |
| `Herram. › Macros › Cambiar todos los canales de clip de audio a` y `Cambiar los canales de clip de audio seleccionados a` | `Remuestrear`, `General`, `Batería / transitorios`, `Voz / mono`, `Tiempos`, `Tonos`, `Textura`, `Complejo` para todos los clips de audio o para los seleccionados |

En el diseño de lanzamiento de clips, el botón `Warp` activa o desactiva el seguimiento del tempo. Cuando está desactivado, el sample suena a su propia velocidad. Un cambio de modo ahí afecta solo a ese clip: si otros clips reproducen el mismo audio, este recibe su propia copia.

## Los modos

| Modo | Ideal para | Notas |
|---|---|---|
| `Remuestrear` (`Re-Pitch` en la vista de clip) | Sonidos en los que un cambio de tono no importa, como una ralentización estilo cinta, risers o efectos de sonido | La velocidad y el tono cambian juntos. Sin artefactos de estiramiento y es el más ligero para la CPU |
| `General` | Mezclas completas, acordes, pads, cualquier cosa con muchos sonidos a la vez | El modo polivalente de FL. Las canciones de FL importadas con un sample que conserva el tono suelen sonar en él |
| `Batería / transitorios` | Loops de batería y sonidos percusivos, plucks | Mantiene los ataques nítidos. Úsalo en lugar de `General` cuando aceleras mucho un loop de batería |
| `Voz / mono` | Una voz o un instrumento, como una línea cantada o un bajo | Suave para sonidos individuales. No sirve para mezclas completas |
| `Tiempos` | Loops rítmicos con golpes claros | Corta el audio en trozos y mueve los trozos. Ajustes: `Preservar` (dónde cortar: en los transitorios o en una cuadrícula de 1 compás a 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` para lo que llena el hueco al ralentizar, y `Envolvente de transitorios` (un fundido en cada trozo) |
| `Tonos` | Líneas melódicas sueltas, bajo, instrumentos solistas | Ajustado al sonido con tono. Ajuste: `Tamaño de grano` |
| `Textura` | Pads, ambiente, sonidos ruidosos o complejos, efectos creativos | Un estiramiento granular. Ajustes: `Tamaño de grano` y `Flux` (cuánto varía al azar el tiempo de los granos) |
| `Complejo` | Canciones completas y material mezclado | El modo general para mezclas enteras. Puede suavizar los golpes de batería en estiramientos grandes |
| `Complex Pro` | Canciones enteras cuando además las transportas | Añade `Formantes` (cuánto del carácter de la voz se conserva al transponer) y `Envolvente`. Solo en la vista de clip |

## Consejos

- Empieza con el modo que encaja con el sonido. Si el resultado se emborrona, prueba el siguiente de la tabla.
- Un cambio pequeño de tempo (de más o menos un 10 por ciento) funciona en casi todos los modos. Los estiramientos grandes muestran las diferencias.
- Para un loop de batería acelerado al doble de velocidad, `Batería / transitorios` o `Tiempos` aguantan mejor que `General`.
- `Re-Pitch` no tiene transposición propia, porque su tono sigue a su velocidad.
- `Textura` y `Complex Pro` tienen un ajuste `Clásico` y uno `Medido` para el comportamiento antiguo y el nuevo. Un proyecto guardado antes de la 0.1.30 conserva `Clásico`. El trabajo nuevo usa `Medido`.

## Cuando el tempo sale a la mitad o al doble

Un detector de tempo puede oír un loop a la mitad o al doble de su velocidad real: un beat de 140 BPM leído como 70 BPM, o un groove de 85 BPM leído como 170 BPM. El clip sigue entonces al proyecto a una velocidad equivocada, y sus golpes caen en una de cada dos líneas de la cuadrícula o entre ellas.

- En `Analizar sample` (`Herram. › Analizar sample...`), `÷2` y `×2` junto al tempo dividen o duplican la lectura antes de usarla.
- `Detectar tempo` pregunta el rango de tempo en el que es más probable que esté el sample. Elige el rango que contiene el tempo real, o escribe el tempo.
- `Auto-warp` toma primero un tempo escrito en el nombre del archivo, como `loop 140 bpm`. Sin él, un loop de hasta un minuto se lee como 1, 2, 4, 8 o más tiempos, la cuenta que más se acerca al tempo del proyecto. Así que pon el tempo del proyecto cerca del del loop, o escribe el tempo en el nombre del archivo, antes de ejecutarlo. Si los marcadores siguen cayendo en uno de cada dos tiempos, deshaz con `Ctrl+Z`, corrige el tempo y vuelve a ejecutarlo.

## Modos de FL Studio y proyectos

FL Studio lista más modos de estiramiento que LYNX SHARE. En un proyecto de FL Studio, un clip de audio conserva el nombre de su modo y vuelve al `.flp` sin cambios, pero suena con el más cercano de los modos de LYNX SHARE: los generales como `General`, los de batería o transitorios como `Batería / transitorios`, los mono o de voz hablada como `Voz / mono`. Los modos de corte suenan como `Batería / transitorios`. El sonido no será idéntico al propio de FL Studio, porque el motor es distinto.

Los sets de Live conservan el modo de warp y los marcadores de warp de cada clip al importar y exportar `.als`, consulta [Si vienes de Ableton Live](/wiki/coming-from-ableton/) e [Importar proyectos](/wiki/importing-projects/).

## Relacionado

- [Playlist](/wiki/playlist/)
- [Channel Rack](/wiki/channel-rack/)
- [Si vienes de Ableton Live](/wiki/coming-from-ableton/)
