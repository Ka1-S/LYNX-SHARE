---
source: 7a067620a3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Hay dos formas de trabajar en un proyecto con otras personas, y las dos están en `Archivo › Sesión online`. Un paquete es un archivo que envías a un amigo, y él te devuelve una parte. No necesita red, cuenta ni servidor. Una sesión en vivo conecta a todos por internet a través del relay de LYNX SHARE, y cada cambio llega a todos. En un proyecto participan hasta 4 personas, tú incluido.

## Enviar un proyecto a un amigo

![Enviar proyecto](/assets/img/wiki/session-send.webp)

1. Abre el proyecto y elige `Archivo › Sesión online › Enviar proyecto...`.
2. Escribe tu nombre y el de tu amigo.
3. Elige qué se queda tu amigo cuando termina la sesión: `Solo su propia parte (recomendado)` o `Una copia completa del proyecto`.
4. Guarda el archivo `.lynxpack`.
5. Envía el archivo como quieras: correo, una carpeta compartida, una memoria USB.

El paquete contiene el proyecto, todos los samples y grabaciones que usa, y renders de audio ("stand-ins") de las partes que usan un plugin de terceros. Tu amigo oye esas partes sin tener tus plugins.

## Grabar una parte y devolverla

Esto lo hace el amigo:

1. Abre el `.lynxpack` con `Archivo › Abrir...`. Un resumen muestra quién lo envió y qué inserts del Mixer y pistas de la Playlist son tuyos. Haz clic en `Abrir`.
2. Añade tus propios canales, patrones y audio en tus inserts y pistas de la Playlist. El material del anfitrión se deja como está.
3. Elige `Archivo › Sesión online › Devolver mi parte...` y envía el nuevo paquete al anfitrión.

Cada invitado recibe un color, 20 inserts del Mixer y 16 pistas de la Playlist.

## Fusionar una parte

Esto lo hace el anfitrión:

1. Abre el proyecto que se envió.
2. Elige `Archivo › Sesión online › Fusionar una parte...` y selecciona el paquete que tu amigo te devolvió.
3. Los canales, patrones, notas, clips e inserts del amigo se añaden con su color. No se cambia nada tuyo.

Fusionar es un solo paso de deshacer. Una parte más reciente del mismo amigo reemplaza a la anterior.

## Iniciar o unirse a una sesión en vivo

![Iniciar sesión en vivo](/assets/img/wiki/session-start.webp)

El anfitrión inicia la sesión:

1. Abre el proyecto y elige `Archivo › Sesión online › Iniciar sesión en vivo...`.
2. Escribe tu nombre.
3. En `Quien entra puede editar`, elige `Solo sus propios canales, patrones, inserts y filas (recomendado)` o `Todo`. En `Cuando termine la sesión, quien entró conserva`, elige su propia parte o una copia completa.
4. Haz clic en `Inicio`, copia el código de invitación y envíalo a hasta 3 personas.
5. Cuando alguien pida unirse, haz clic en `Dejar entrar`.

Un invitado se une:

1. Elige `Archivo › Sesión online › Unirse a una sesión en vivo...`.
2. Escribe tu nombre, pega el código de invitación y haz clic en `Unirse`.
3. Espera a que el anfitrión te deje entrar. Se abre el proyecto del anfitrión.

## Durante una sesión en vivo

![Chat de la sesión](/assets/img/wiki/session-chat.webp)

El menú `Archivo › Sesión online` tiene estos comandos mientras hay una sesión en marcha:

| Comando | Qué hace |
|---|---|
| `Chat de la sesión...` | Abre el chat. El elemento del menú muestra el número de mensajes sin leer |
| `Seguir el transporte de quien creó la sesión` | Para invitados: reproducir, detener y la posición siguen al anfitrión |
| `Personas y permisos...` | Para el anfitrión: qué puede cambiar cada persona y qué se queda al final |
| `Compartir plugins con quien entre...` | Para el anfitrión: cuáles de tus plugins pueden usar los invitados. El elemento del menú muestra cuántos se comparten |
| `Mostrar código de invitación...` | Para el anfitrión: vuelve a mostrar el código, con un botón `Copiar` |
| `Terminar sesión en vivo` | Para el anfitrión. Todos salen y el código deja de funcionar |
| `Salir de la sesión en vivo` | Para un invitado. Tu parte del proyecto se queda contigo |

El chat guarda los últimos 300 mensajes. Quien se une tarde, o vuelve tras perder la conexión, los recibe del anfitrión. El chat no se guarda con el proyecto: cuando la sesión termina desaparece, así que copia lo que quieras conservar antes.

En `Personas y permisos...`, cada persona recibe uno de cuatro roles: `Sus propios canales, patrones, inserts y filas`, `Sus propias partes + tempo y ajustes del proyecto`, `Todo` o `Solo escuchar (sin ediciones)`. Quitar un permiso nunca borra nada. La quinta opción, `Quitar de la sesión`, saca a la persona de la sesión. Por defecto, la sesión recibe entonces un código de invitación nuevo para quien se una de ahora en adelante, y quienes siguen dentro continúan; `Mantener el mismo código` conserva el anterior.

### Límites del chat

`Chat de la sesión...` es un chat de texto sencillo para las personas de la sesión. Sus límites:

- Un mensaje admite como máximo 600 bytes. El texto más largo se corta, nunca en mitad de un carácter. Letras como ä o 例 ocupan más de un byte, así que un mensaje en esas escrituras admite menos caracteres.
- Los caracteres de control se eliminan, y los espacios y las líneas vacías del principio y del final se descartan.
- Cada ordenador conserva las últimas 300 líneas. A un invitado que se une tarde se le dan las 60 más recientes.
- No se guarda nada. El chat no forma parte del proyecto y desaparece cuando termina la sesión o sales. Copia lo que quieras conservar.
- El mensaje de un invitado va primero al anfitrión y vuelve a todos en el orden del anfitrión. Si no estás conectado, el chat dice que el mensaje no se envió.

## Plugins que los demás no tienen

Un canal o insert cuyo plugin no está instalado en tu ordenador reproduce un stand-in, y muestra una insignia ámbar `R` en el Channel rack y el Mixer.

- En un paquete, los stand-ins son renders de audio hechos al guardar el paquete. Siguen a los clips que mueves, pero no las ediciones de las notas de un plugin que no tienes. Pide un paquete nuevo a su propietario.
- En una sesión en vivo, las partes que usan un plugin que alguien no tiene las renderiza la persona que lo tiene y se transmiten a los demás como audio.

## Comparte tus plugins con los invitados

En una sesión en vivo, el anfitrión puede dejar que los invitados usen plugins que solo tiene el anfitrión.

El anfitrión hace esto:

1. Elige `Archivo › Sesión online › Compartir plugins con quien entre...`.
2. Marca los plugins que quieras compartir. `Buscar en tus plugins` reduce la lista. No se comparte nada hasta que lo marcas.

Un invitado hace esto:

1. Abre el menú de plugins de uno de tus canales o ranuras de efecto. Los plugins compartidos aparecen primero, bajo `En el equipo de <host>`.
2. Elige uno. Su ventana lista los parámetros del plugin como deslizadores, con `Buscar parámetros`.
3. Añade notas y mueve los deslizadores. La ventana muestra `Actualizando...` mientras el ordenador del anfitrión renderiza, y luego `Al día`.

- El plugin se queda en el ordenador del anfitrión y funciona con la licencia del anfitrión. LYNX SHARE nunca envía el plugin, sus archivos, sus presets ni su licencia.
- El invitado oye un render que sigue las notas y los valores al cabo de un momento. No se toca en directo, y el invitado no recibe la ventana propia del plugin.
- Mientras el anfitrión no está, suena el último render. La compartición se detiene cuando termina la sesión, y el último render se queda.
- Un invitado con el rol `Solo escuchar (sin ediciones)` no puede usar plugins compartidos.
- Algunas licencias de plugins no permiten que otras personas manejen el plugin, ni siquiera de forma remota. Revisa cada licencia antes de compartir.

Coste y límites:

- El ordenador del anfitrión hace todo el trabajo. Toca las notas de cada invitado a través del plugin compartido y renderiza el sonido, y luego envía el audio al invitado. Un anfitrión lento o un plugin pesado ralentiza el render para todos los que lo usan, y consume CPU en el anfitrión mientras los invitados editan.
- Los movimientos de los deslizadores de un invitado se reúnen y se escriben unas cuantas veces por segundo, no con cada movimiento del ratón. El anfitrión acepta como máximo 40 cambios de parámetro por segundo de cada invitado, con una breve ráfaga de hasta 120. Pasado eso, los cambios se rechazan hasta que se recupera el margen, así que un barrido muy rápido puede llegar a saltos.
- El anfitrión puede compartir como máximo 32 plugins a la vez. Un plugin lista como máximo 1024 parámetros.
- Al anfitrión solo viajan notas, automatización y valores de parámetros de 0 a 1. El estado guardado del propio plugin, sus presets y sus archivos no.
- El invitado oye un render, así que un cambio se oye al cabo de un momento. El editor muestra `Tocado por <host>`, y su línea de estado muestra `Actualizando...` mientras el anfitrión renderiza.

## Qué pasa por la red

Los paquetes son archivos. No se sube nada a ningún sitio.

Una sesión en vivo se conecta solo mientras estás en una. Todo pasa por el relay `relay.lynx-share.com`, cifrado de extremo a extremo con una clave que sale del código de invitación. El relay transmite los datos sin poder leerlos. Ve tu dirección IP, cuándo estuviste conectado y cuántos bytes pasaron. Las demás personas de la sesión ven tu nombre, tus ediciones, los samples que usa tu parte y si estás reproduciendo o grabando. No ven tu dirección IP. Los detalles están en la [política de privacidad](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Conviene saber

- `Solo su propia parte` es una cortesía entre músicos, no una protección contra copias. El paquete es un zip normal.
- Todos los participantes de una sesión deberían usar LYNX SHARE 0.1.33. Un invitado con la 0.1.32 puede unirse y editar, pero reproduce con los efectos activados un insert cuyos efectos están desactivados, y no muestra las pistas fijadas ni las notas de pistas e inserts; el lado con la 0.1.33 muestra un aviso para actualizar. En una sesión alojada con la 0.1.32, el interruptor de efectos, las pistas fijadas y las notas de un invitado con la 0.1.33 no se conservan. Un invitado con la 0.1.31.x además conserva su propio tempo y ajustes de proyecto, y se avisa al anfitrión. El resumen del paquete avisa cuando las versiones difieren.
- Aún no se comparte en una sesión en vivo: los VCA, el volumen principal, los moduladores, la cuadrícula de clips, los grooves, las instantáneas de mezcla y el aspecto del Master. Un cambio en alguno de ellos se queda en tu ordenador, y un aviso lo dice la primera vez.
- Un invitado cuya conexión se corta se reconecta solo y conserva sus ediciones.
- Si LYNX SHARE del anfitrión se cierra durante una sesión, el siguiente arranque ofrece reanudarla, y los invitados se reconectan solos.
- Si el LYNX SHARE de un invitado se cierra durante una sesión, el siguiente inicio pregunta si quiere volver a entrar. `Volver a entrar` te devuelve como la misma persona, con tu parte y todo lo que habías cambiado. Esto funciona durante 12 horas.
- La versión de Linux puede alojar una sesión en vivo desde la 0.1.26.
- En una sesión en vivo, deshacer y rehacer solo recuperan tus propias ediciones.
- Cualquiera con el código de invitación puede pedir unirse, pero solo después de que el anfitrión lo deje entrar.
- En el modo sin conexión (`Opciones › Configuración general...`, `Modo sin conexión`) LYNX SHARE no se conecta, así que no puedes iniciar ni unirte a una sesión en vivo. Enviar un proyecto como paquete sigue funcionando.

## Relacionado

- [Lo que solo hace LYNX SHARE: sesiones online](/why/#online)
- [Formatos de archivo](/wiki/file-formats/)
- [Plugins](/wiki/plugins/)
- [Deshacer e historial](/wiki/undo-history/)
- [Solución de problemas](/wiki/troubleshooting/)
- [Varios proyectos a la vez](/wiki/multi-window/)
