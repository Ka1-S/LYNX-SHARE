---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
El Editor de audio muestra un fragmento de audio como forma de onda o como espectrograma. Sus funciones siguen las de Edison de FL Studio. Seleccionas una parte, la editas y envías el resultado a la [Playlist](/wiki/playlist/) o a un canal Sampler. Tus ediciones permanecen en el editor hasta que las envías o las guardas.

## Ábrelo

| Dónde | Qué se abre |
|---|---|
| `Ver › Editor de audio` | El sample del canal Sampler seleccionado, o un editor vacío si no hay ningún canal de sample seleccionado. No tiene tecla por defecto; asigna una en el gestor de [Atajos](/wiki/shortcuts/) (`Abrir el editor de audio`) |
| `Editar › Editor de audio...` | Un editor vacío, para grabar en él o abrir un archivo |
| Channel rack, clic derecho en el nombre de un canal Sampler › `Editar el sample en el editor de audio...` | El sample de ese canal |
| Página del Sampler, clic derecho en la forma de onda › `Editar en el editor de audio` | El sample de ese canal. Ver [Ajustes del canal](/wiki/channel-settings/) |
| Playlist, menú de un clip de audio › `Editar muestra` | El sample del clip |
| Browser, menú de un sample › `Editar en el editor de audio...` | Ese archivo |
| Mixer, menú de un insert › `Editor de audio (grabar este insert)...` | Un editor preparado para grabar ese insert |
| Menú del botón de grabar › `Grabar en el editor de audio...` | Un editor vacío |

En el diseño de lanzamiento de clips, el botón `Editar` en la vista de clip de un clip de audio abre el sample en la ventana del editor.

## Selecciona

1. Arrastra sobre la forma de onda para seleccionar una parte.
2. `Shift`+clic mueve al punto del clic el borde más cercano de la selección.
3. `Ctrl`+clic coloca el cursor sin hacer una selección.
4. Doble clic selecciona la región bajo el ratón. Si no hay región, selecciona el tramo entre los marcadores que lo rodean, o todo.
5. `Ctrl+A` selecciona todo. `Esc` quita la selección.

Las herramientas actúan sobre la selección, o sobre todo el audio cuando no hay selección. `Cortar`, `Delete`, `Recortar` y `Silencio` necesitan una selección.

La rueda hace zoom alrededor del ratón y `Shift`+rueda desplaza. `Ver › La rueda desplaza (LYNX)` lo invierte: la rueda desplaza y `Ctrl`+rueda hace zoom.

## El menú Edit

El botón de menú del editor tiene `Archivo`, `Formato`, `Editar`, `Seleccionar`, `Herram.`, `Regiones`, `Ver`, `Ajuste` y `Grabar`. Haz clic derecho en la forma de onda para ver la mayoría de los elementos de Edit.

| Elemento | Qué hace |
|---|---|
| `Cortar`, `Copiar` | Corta o copia la selección |
| `Pegar insertando` | Inserta el portapapeles en el cursor |
| `Pegar reemplazando` | Reemplaza la selección con el portapapeles |
| `Pegar mezclando` | Mezcla el portapapeles con el audio |
| `Pegar estirado` | Ajusta el portapapeles a la duración de la selección |
| `Delete` | Elimina la selección |
| `Borrar (silencio)` | Silencia la selección |
| `Recortar (conservar la selección)` | Conserva solo la selección (`Ctrl+Del`, como en Edison) |
| `Insertar silencio...` | Añade silencio en el cursor (`Ins`, como en Edison) |
| `Edición sin clics (suave)` | Corta, elimina, recorta, pega y silencia sin clics en los bordes |

El menú también tiene `Pegar mezclando (envolvente)`, `Pegar mezclando (espectral)...`, `Pegar reemplazando (batería)`, `Enviar la selección a un canal Sampler nuevo` y `Eliminar la parte posterior al bucle`.

## Herramientas y barra de herramientas

El menú `Herram.` está agrupado en `Envolvente`, `Amplitud`, `Forma de onda`, `Tiempo`, `Canales`, `Síntesis`, `Scripts`, `Gate de ruido`, `Espectral`, `Regiones` y `Análisis`. Tiene, entre otras, `Amplitud...`, `Normalizar`, `Fundido de entrada`, `Fundido de salida`, `Curva de fundido`, `Reversa`, `Time stretch / cambio de tono...`, `Remuestrear...`, `Limpiar (reducir ruido)...`, `Ecualizar...`, `Reverb por convolución...` y `Convertir a MIDI`.

La barra de herramientas tiene botones para las ediciones habituales: `Cortar`, `Copiar`, `Pegar`, `Delete`, `Recortar`, `Silencio`, `Fundido de entrada`, `Fundido de salida`, la curva de fundido, `Normalizar`, `Amplitud...`, `Reversa`, `Invertir`, `Centro`, `Stretch...`, `Remuestrear...`, `Marcador`, `Región` y `Definir bucle`.

Una herramienta con ajustes abre su propia ventana con `Reset`, `Preescucha`, `Aceptar` y `Cancelar`. `Aceptar` crea un paso de deshacer.

## Deshacer

El editor tiene su propia lista de deshacer, aparte de la del proyecto. `Ctrl+Z` deshace y `Ctrl+Y` rehace los pasos del editor. El botón `Historial de deshacer` los lista.

Si cierras un editor con ediciones que no has enviado, pregunta antes: `Enviar al canal` (o `Guardar como...`), `Descartar` o `Cancelar`.

## Envía el resultado

El botón `Enviar` tiene:

| Elemento | Qué hace |
|---|---|
| `Enviar a la Playlist como clip de audio` | Coloca el audio en la Playlist |
| `Enviar al canal seleccionado` | Da el audio al canal Sampler seleccionado |
| `Enviar a un canal Sampler nuevo` | Crea un canal nuevo con el audio |
| `Enviar la selección a un canal Sampler nuevo` | Lo mismo, solo con la selección |
| `Replace the sample of "..."` | Devuelve el audio al canal del que vino |

`Archivo › Guardar como WAV` lo guarda como archivo de 16 bits, 24 bits o 32 bits float. El botón de arrastre arrastra la selección, o todo el audio, a la Playlist o al Channel rack.

## Suelta un archivo

Suelta un archivo de audio desde el [Browser](/wiki/browser/) o desde tu sistema sobre el editor. Mientras lo mantienes sobre la forma de onda, esta se resalta con un contorno y dice qué hará el soltado.

- Un editor vacío abre el archivo.
- Sobre audio, el archivo lo reemplaza. Es un paso de deshacer, así que `Ctrl+Z` recupera el audio anterior.
- Mantén `Ctrl` al soltar para insertar el archivo en el cursor.

## Teclas

Funcionan mientras el editor tiene el foco.

| Tecla | Qué hace |
|---|---|
| `Space` | Reproducir o detener |
| `R` | Grabar |
| `Del` | Eliminar la selección |
| `Ctrl+Del` | Trim: conservar solo la selección |
| `Ins` | Insertar silencio en el cursor |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Cortar, copiar, pegar |
| `Ctrl+Z` / `Ctrl+Y` | Deshacer, rehacer |
| `Ctrl+S` | Guardar como WAV |
| `Home` / `End` | Cursor al inicio o al final |
| `M` | Añadir un marcador en el cursor |
| `L` | Reproducir en bucle |
| `S` | Forma de onda o espectrograma |
| `E` | Qué edita el ratón: la forma de onda o una envolvente |
| `C` | Edición sin clics activada o desactivada |
| `F` | Alejar el zoom por completo |
| `+` / `-` | Acercar o alejar el zoom |
| `1` a `5` | Modo de snap |
| `F2` | Propiedades del sample |

## Relacionado

- [Grabación](/wiki/recording/)
- [Ajustes del canal](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Historial de deshacer](/wiki/undo-history/)
