---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
MPE (MIDI Polyphonic Expression) permite que cada nota tenga su propio bend, slide y presión, como lo tocan un Seaboard, un Linnstrument o un Push 3. Es una adición de LYNX SHARE: FL Studio no tiene interruptor MPE. LYNX SHARE asigna MPE a las propiedades de nota que el Piano Roll ya tiene.

## En qué se convierte cada gesto

| En el controlador | Mensaje MIDI | Propiedad de la nota | Dónde lo ves |
|---|---|---|---|
| Deslizar el dedo hacia los lados o doblar la tecla | Pitch bend en el canal propio de la nota | `Afinación fina`, en cents | La caja de carriles del Piano Roll: `Afinación fina` |
| Deslizar el dedo arriba y abajo (slide, timbre) | CC 74 | `Mod X` | La caja de carriles: `Mod X` |
| Presionar más fuerte tras el toque | Presión de canal | `Mod Y` | La caja de carriles: `Mod Y` |

Las escalas:

- Pitch bend: el rango de bend del canal miembro es de 48 semitonos, el valor predeterminado de la especificación MPE. El fine pitch admite de -120 a +120 cents, así que un bend amplio se corta en 1,2 semitonos.
- CC 74: el centro (64) es `Mod X` 0,5, el centro. Los valores más bajos bajan hacia 0, los más altos suben hacia 1.
- Presión: sin presión es `Mod Y` 0,5, presión total es 1. Un `Mod Y` por debajo de 0,5 no envía presión.

## Activarlo

1. Abre `Opciones › Configuración MIDI...` (`F10`).
2. Busca el dispositivo. En la primera lista, que dice `Cualquier canal MIDI`, elige `Controlador MPE` (al final de la lista).
3. En el cuadro de al lado elige los canales miembro, de `Canal 2` a `Channels 2-16`. La zona inferior de MPE usa el canal MIDI 1 como canal maestro y los canales del 2 en adelante como una nota cada uno.
4. Toca. Selecciona un canal en el [Channel Rack](/wiki/channel-rack/) con un instrumento que siga los valores.

El Sampler y el sintetizador integrado de LYNX SHARE siguen fine pitch, `Mod X` y `Mod Y`. Un plugin de terceros recibe MPE cuando `MPE` está activado en `MIDI` dentro de `Configuración del wrapper` de la ventana del plugin. Cada nota sale entonces por su propio canal MIDI, del 2 al 16, con el fine pitch como pitch bend de ese canal, `Mod X` como CC 74 y `Mod Y` como presión. Los plugins que leen la afinación por nota de VST3 reciben el tono así.

## Grabar y editar

Las notas grabadas conservan un valor de cada uno de los tres por nota. Se muestran como notas normales en el [Piano Roll](/wiki/piano-roll/), y la caja de carriles las edita.

En la vista de clip del diseño de lanzamiento de clips, la pestaña `MPE` muestra las curvas de cada nota. Los sets de Live con expresión por nota se abren con sus curvas. La pestaña tiene carriles para `Slide`, `Presión`, `Velocidad` y `Velocidad de liberación`, elegidos en el menú `Mostrar carril:`. En un carril, haz clic en la línea para añadir un punto, arrastra un punto para moverlo y haz doble clic en él para borrarlo. `B` es el Draw Mode: arrastra para dibujar la curva. Las curvas cubren pitch bend, slide y presión.

## Límites

- Solo se admite la zona inferior.
- MPE va solo a fine pitch, `Mod X` y `Mod Y`. No es un enrutado general de modulación por voz.
- No se ha comparado con una referencia grabada de otro programa, ni se ha probado con un controlador MPE real en las propias pruebas de LYNX SHARE.

## Relacionado

- [Controladores MIDI](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Disposiciones](/wiki/layouts/)
