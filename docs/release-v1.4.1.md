# LSFD CAD V1.4.1 · Diagnóstico local

El ASI crea `LSFD_CAD.log` junto a `LSFD_CAD.asi` al iniciar. En una instalación normal se encuentra en `modloader/LSFD CAD`. Si esa carpeta no permite escribir, busca en `%LOCALAPPDATA%\LSFD CAD`. El propio registro indica cuándo se utilizó la carpeta alternativa. Al iniciar una sesión nueva, la anterior pasa a `LSFD_CAD.previous.log`. Cada archivo está limitado a 5 MB. Si la sesión actual alcanza el límite, conserva las entradas más recientes.

## Compartir un diagnóstico

1. Abre **Settings → Diagnostics** en el CAD. La sección muestra el estado de MFC, el último error y código, el último intento, la versión y la ruta del registro.
2. Usa **Open logs folder** para localizar `LSFD_CAD.log`. Si el fallo ocurrió en el arranque anterior, adjunta `LSFD_CAD.previous.log`.
3. Usa **Copy diagnostics** para copiar un resumen sin credenciales. Comparte ese resumen y el archivo de registro con quien mantenga el CAD por el canal que elijas.

Si el CAD no abre, usa el Explorador para revisar las dos ubicaciones. Solo se registran datos de diagnóstico local. Los archivos de registro se conservan en el equipo y el resumen se copia únicamente al pulsar el botón. Conserva tu configuración instalada y el pase MFC en privado.

## Interpretar el fallo

| Evento | Qué confirma |
| --- | --- |
| `DNS lookup`, `TCP connect` | Notificaciones de WinHTTP durante el intento. Algunas no aparecen si el sistema reutiliza información de conexión. |
| `TLS secure failure flags` | Windows informó un fallo TLS. Las banderas indican el tipo de problema de certificado o de canal seguro cuando WinHTTP lo identifica. |
| `HTTP 401` o `HTTP 403` | El servidor rechazó el acceso. Una entrada anterior indica si se presentó una credencial. Los valores de las credenciales se omiten. |
| `HTTP 429` o `HTTP 5xx` | Respuesta de límite o disponibilidad del servicio. |
| `HTTP 101` y `WebSocket upgraded` | Se estableció el transporte. `Initial CAD snapshot received` confirma además la recepción del estado inicial. |
| `Protocol` o `WebSocket close` | Incompatibilidad del mensaje o cierre de la conexión. El log conserva el código y su significado estándar. Omite el texto libre del servidor, que puede incluir datos privados. |

Los tiempos de HTTP, actualización WebSocket y snapshot son tiempos transcurridos desde el comienzo del intento. Los errores de Windows y WinHTTP incluyen el código y su descripción cuando está disponible. El endpoint se registra como origen, sin usuario, contraseña, ruta ni parámetros. [Fases de WinHTTP](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nc-winhttp-winhttp_status_callback)

Para solicitar más detalle, establece `Enabled=true` en `[Debug]` dentro de tu `LSFD_CAD/config.ini`. INFO, WARNING, ERROR y FATAL se registran de forma predeterminada. DEBUG se desactiva de forma predeterminada.

V1.4.1 conserva los endpoints, la autenticación y los intervalos de reconexión de V1.4. El paquete usa los mismos modelos y recursos. [Derechos y alcance](REDISTRIBUTION.md)
