---
source: 46951eab95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Guardar como

![El proyecto guardado como My beat](/assets/img/learn/save-backups-1.webp)

1. Elige `Archivo › Guardar como...` y ponle un nombre al proyecto. Un proyecto de LYNX (.lynx) guarda los patrones, el Mixer, los plugins y sus ajustes, y apunta a sus samples y grabaciones, que siguen siendo archivos aparte.
2. A partir de ahí `Archivo › Guardar` (`Ctrl+S`) guarda encima. El archivo reemplazado va a las copias de seguridad.

## Guardar versión nueva

![Guardado como versión nueva](/assets/img/learn/save-backups-2.webp)

1. ¿Probando una idea? `Archivo › Guardar nueva versión` (`Ctrl+N` en el Diseño Pattern, como en FL Studio; `Ctrl+Alt+S` en todos los diseños) guarda el proyecto como My beat_2, junto al primero, y sigues trabajando en él.
2. LYNX también hace copias de seguridad mientras trabajas, así que un fallo o un error cuesta poco.

## Versiones y copias de seguridad

![La ventana Versiones](/assets/img/learn/save-backups-3.webp)

1. `Archivo › Versiones...` lista las versiones guardadas y las copias de seguridad de este proyecto, de la más nueva a la más antigua.
2. Elige una y pulsa `Abrir como copia`: se abre como un proyecto nuevo sin guardar, y los archivos se quedan como están. `Etiqueta...` le añade una nota.
3. `Archivo › Revertir a la última copia de seguridad...` reemplaza el proyecto abierto por su copia de seguridad más reciente. El archivo del proyecto solo cambia cuando guardas.

## Guarda una copia para un LYNX más antiguo

Un amigo con una versión anterior de LYNX SHARE no siempre puede abrir un proyecto de una versión más nueva, y un proyecto guardado por una versión más nueva puede no abrirse si vuelves atrás. En ambos casos, haz una copia para la versión anterior.

1. Abre el proyecto y elige `Archivo › Guardar una copia para un LYNX anterior...`.
2. En `Para`, elige la versión, por ejemplo `LYNX SHARE 0.1.33`. La ventana lista lo que esa versión no puede conservar. Los cambios de sonido aparecen primero en `Puede sonar distinto allí:`, y luego `Omitido (el sonido se mantiene):`. Si dice `No se pierde nada`, la copia contiene todo el proyecto.
3. Haz clic en `Guardar copia...` y elige dónde guardarla.

El proyecto abierto y su archivo no cambian. La copia es un archivo `.lynx` normal. Un efecto o instrumento que la versión antigua no tiene se convierte en su lugar en un sustituto desactivado o sencillo, de modo que las ranuras siguientes conservan su orden. La lista muestra estos casos.

La ventana ofrece las versiones que cambiaron el formato del proyecto: 0.1.33, 0.1.32, 0.1.31, 0.1.30, 0.1.28 y 0.1.27. Las versiones que no están en la lista (0.1.29 y cualquiera anterior a 0.1.27) no se ofrecen.

## Lleva un proyecto a otro ordenador

1. Los samples y las grabaciones son archivos junto al `.lynx`, no dentro de él. `Archivo › Reunir todo y guardar` copia a la carpeta del proyecto los que están fuera de ella y guarda; marca `Archivo › Reunir y guardar siempre` para hacerlo en cada guardado.
2. `Archivo › Exportar › Paquete de loops comprimido...` escribe un solo `.zip` con el proyecto y todos los archivos que usa: copia ese archivo al otro ordenador.
3. `Archivo › Abrir la carpeta del proyecto` muestra dónde están el proyecto y sus archivos.

Mira también [Deshacer e historial](/wiki/undo-history/).
