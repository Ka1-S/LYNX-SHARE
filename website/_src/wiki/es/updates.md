---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE se actualiza a menudo. Puede avisarte cuando sale una versión nueva, instalarla y devolver la anterior si la nueva no te convence. No hay cuenta ni servidor de LYNX en esto: la lista de versiones viene de la página pública de releases del proyecto en GitHub.

## Cómo funciona la comprobación

La primera vez que arrancas LYNX SHARE, la tarjeta de bienvenida muestra `Buscar actualizaciones automáticamente`, marcada. No se pregunta nada antes de que respondas a la tarjeta. Después, unos segundos tras cada arranque, LYNX SHARE lee la lista de versiones y compara el número más reciente con el suyo. La lista se guarda tres horas, así que la comprobación pregunta como mucho una vez en ese tiempo.

Cuando existe una versión más nueva, una barra bajo la barra de herramientas dice `LYNX SHARE <version> está disponible`. Tiene `Novedades`, un botón `Actualizar` (o `Descargar...`, ver abajo), `Omitir esta versión` y un botón de cierre que oculta la barra hasta el próximo arranque. `Ayuda › Novedades de esta versión...` abre las notas de la versión en el sitio web.

Para desactivar la comprobación automática, abre `Opciones › Configuración general...` y desmarca `Buscar actualizaciones automáticamente` en la sección `Actualizaciones`. `Buscar ahora` allí y `Ayuda › Buscar actualizaciones...` comprueban en cualquier momento. Si una comprobación falla, solo una comprobación manual te lo dice; la automática permanece callada.

## Canales

`Opciones › Configuración general...` tiene dos canales en `Actualizaciones`. `Estable (solo versiones finales)` ofrece solo versiones finales. `Beta (también versiones de prueba)` ofrece también versiones de prueba, que llegan antes y pueden tener más errores. Hasta que elijas, una versión de prueba sigue el canal Beta y una versión final el canal Estable. LYNX SHARE solo ofrece una versión con un número superior al tuyo. Una compilación y su propia release son la misma versión, así que a la 0.1.34 no se le ofrece la 0.1.34-beta.

## Qué hace `Actualizar`

| Tu compilación | Qué ocurre |
|---|---|
| Instalador de Windows | Descarga el instalador nuevo, pide guardar tu proyecto, lo instala y arranca de nuevo |
| Zip portátil de Windows | Desde la 0.1.36: descarga la versión nueva, pide guardar tu proyecto, sustituye los archivos del programa y arranca de nuevo. Tus propios archivos de la carpeta se quedan. Si no se puede escribir en la carpeta, el zip va a tu carpeta Descargas |
| macOS | Descarga la versión nueva, pide guardar tu proyecto, sustituye la app y arranca de nuevo. Si no se puede escribir en la carpeta de la app, el `.dmg` va a tu carpeta Descargas |
| AppImage de Linux | Actualiza el archivo AppImage en su sitio, descargando solo lo que cambió cuando puede |
| Linux `.tar.gz` | `Descargar...` abre la página de la release en tu navegador |
| Microsoft Store | La Store lo actualiza. Esta compilación no tiene comprobación ni barra de actualización |

Cada descarga se comprueba contra el `SHA256SUMS.txt` de su release antes de usarse. Un archivo dañado se rechaza. Tras una actualización de AppImage, la barra ofrece `Eliminar la copia antigua...` y pregunta antes.

## Volver a la versión anterior

`Ayuda › Volver a <version>...` (también `Opciones › Configuración general...`, `Actualizaciones`) instala la versión que tenías antes de la última actualización. Si LYNX SHARE no la conoce, el elemento dice `Volver a la versión anterior...` y elige la release más reciente anterior a la tuya.

1. Elige el elemento. LYNX SHARE dice qué versión va a instalar.
2. Haz clic en `Volver`. Tu proyecto se guarda primero y se abre de nuevo tras el reinicio.
3. Arranca la versión anterior. La comprobación automática no te vuelve a ofrecer enseguida la versión que dejaste. `Ayuda › Buscar actualizaciones...` sí lo hace.

Los proyectos guardados con la versión más nueva siguen abriéndose en la anterior. LYNX SHARE te avisa cuando un proyecto viene de una versión más nueva. Si algo en él no se conoce allí, usa `Archivo › Guardar una copia para un LYNX anterior...` antes de volver atrás (mira [Guardar, versiones y copias de seguridad](/learn/save-backups/)).

## Sin conexión

Con `LYNX_OFFLINE=1` o la opción `--offline`, no se comprueba ni se descarga nada. Mira [Privacidad y modo sin conexión](/wiki/privacy-offline/).

## Relacionado

- [Instalar y actualizar](/wiki/install/)
- [Privacidad y modo sin conexión](/wiki/privacy-offline/)
- [Actualizaciones](/updates/)
- [Solución de problemas](/wiki/troubleshooting/)
