---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
La Remote API es una pequeña interfaz local para scripts, editores y otros programas. Con ella, un programa de tu ordenador puede leer el proyecto abierto, reproducir y detener, cambiar el tempo, y editar patrones, canales, plugins y la Playlist. Está pensada para quienes escriben sus propias herramientas. No la necesitas para hacer música.

Está desactivada por defecto, y no es lo mismo que los [vínculos de controlador](/wiki/midi-controllers/) que atan un mando a un controlador MIDI.

## Activarla

1. Abre `Opciones › Configuración general...`.
2. En la sección `Control remoto`, marca `Permitir que otras apps de este PC controlen LYNX (API remota)`.
3. La línea de debajo dice `Control remoto activo — los clientes locales pueden leer y editar este proyecto.`

Desmarca la casilla para detenerla. El oyente se cierra entonces y se elimina el archivo que permite a los programas encontrarlo. Un programa que inicia LYNX SHARE por ti puede definir `LYNX_CONTROL_ENABLED=1` en su lugar.

## Qué la hace segura

- Escucha solo en `127.0.0.1`, tu propio ordenador. Nada de la red puede alcanzarla. Mira [Privacidad y modo sin conexión](/wiki/privacy-offline/).
- Un programa debe demostrar que conoce un secreto que LYNX SHARE escribe en un archivo privado de la carpeta de configuración (`control/connection.json`) cada vez que arranca el oyente. Solo tu propio usuario puede leer ese archivo. Trátalo como una contraseña: nunca lo pegues en un chat ni en un prompt.
- Un programa que edita el proyecto debe indicar qué proyecto y qué revisión leyó. Si cambiaste algo mientras tanto, la edición se rechaza con el código `changed` y no se escribe nada.
- Los cambios se rechazan mientras grabas o mantienes el ratón sobre un control. La mayoría de las ediciones de patrones, canales, plugins y la Playlist también necesitan que la reproducción esté detenida.
- Cada edición aceptada es un paso en el [historial de deshacer](/wiki/undo-history/), así que puedes deshacerla.

## Para desarrolladores

La descripción completa está en [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): el handshake, cada operación, los límites y los códigos de error. `examples/remote_control.py` en el código fuente es un cliente que usa solo la biblioteca estándar de Python. Por defecto solo lee el estado.

## Relacionado

- [Controladores MIDI](/wiki/midi-controllers/)
- [Configuración](/wiki/settings/)
- [Línea de comandos](/wiki/command-line/)
