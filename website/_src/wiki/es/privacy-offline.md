---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE no tiene telemetría, ni analíticas, ni publicidad, ni cuenta, ni comprobación de licencia. Casi todo se queda en tu ordenador. Esta página lista las pocas veces que se conecta y cómo detenerlas todas. La política completa es [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Con qué se conecta LYNX SHARE

| Qué | Dónde | Cuándo | Cómo desactivarlo |
|---|---|---|---|
| Comprobación de actualizaciones | La lista pública de releases de GitHub | Unos segundos tras el arranque, como mucho cada tres horas, y solo si la dejaste activada en la tarjeta de bienvenida | `Opciones › Configuración general...`, desmarca `Buscar actualizaciones automáticamente` |
| Descarga de actualización, `Go back to...` | Las releases del proyecto en GitHub | Solo cuando haces clic | No hagas clic |
| Informe de fallo | `lynx-share.com` | Solo cuando haces clic en `Enviar`, o elegiste `Enviar siempre` | `Opciones › Configuración general...`, `Informes de fallos`, `No enviar nunca` |
| Modelo de stems | Hugging Face | Una vez, solo después de elegir `Extraer stems del sample` y aceptar la descarga. Tu audio no se sube | No aceptes |
| Sesión en vivo | `relay.lynx-share.com` | Solo mientras estás en una sesión en vivo. Está cifrada de extremo a extremo, y el relay no puede leerla | Sal de la sesión |

Un paquete (`Enviar proyecto...`, `Fusionar una parte...`) es un archivo y no usa la red. La opción `Control remoto` escucha solo en tu propio ordenador (`127.0.0.1`), y el escaneo de plugins y el sandbox son locales.

Los enlaces del menú `Ayuda`, de la ventana Support, de `Información del proyecto` y el enlace de traducción abren tu navegador web solo cuando haces clic en ellos. Es entonces el navegador, no LYNX SHARE, quien hace la conexión.

Los plugins de terceros son otros programas. Pueden comprobar licencias o abrir tiendas de presets por su cuenta, también mientras se escanean. LYNX SHARE no puede impedirlo desde dentro.

## Trabajar sin conexión

Para un ordenador sin red, o el sandbox de un empaquetador, activa el modo sin conexión. Se mantiene activo diga lo que diga la configuración.

- Define la variable de entorno `LYNX_OFFLINE=1` (`true`, `yes` y `activado` también funcionan), o
- inicia el programa con `--offline`, por ejemplo `LYNX.exe --offline`.

Entonces LYNX SHARE no abre ninguna conexión de red por su cuenta:

- la comprobación de actualizaciones no se ejecuta, y `Actualizar` y `Go back to...` dicen que el programa está sin conexión;
- `Iniciar sesión en vivo...` y `Unirse a una sesión en vivo...` aparecen en gris con una nota;
- un informe de fallo nunca se envía. Espera en la carpeta de configuración y se envía más tarde, si el modo está desactivado y tú aceptas;
- el modelo de stems no se descarga. Si ya está instalado, funciona como siempre. Para usarlo sin conexión, copia el archivo en la carpeta de modelos.

`Enviar proyecto...` y `Fusionar una parte...` siguen funcionando. El modo no cambia ningún ajuste: sin la variable, la misma instalación se comporta como antes. No hay interruptor para él en Configuración. LYNX SHARE no lo inicia ni lo detiene por ti.

Sin el modo, LYNX SHARE también arranca y funciona por completo sin red. Nada la espera al arrancar, y una comprobación de actualizaciones fallida es silenciosa.

## Relacionado

- [Actualizaciones, canales y volver atrás](/wiki/updates/)
- [Sesiones en línea](/wiki/online-sessions/)
- [Línea de comandos](/wiki/command-line/)
- [Apoyar el proyecto](/wiki/support/)
