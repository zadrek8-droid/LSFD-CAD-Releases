# LSFD CAD V1.4.1 · Acceso a MFC y diagnóstico local

El ASI crea `LSFD_CAD.log` junto a `LSFD_CAD.asi` al iniciar. En una instalación normal se encuentra en `modloader/LSFD CAD`. Si esa carpeta no permite escribir, busca en `%LOCALAPPDATA%\LSFD CAD`. El propio registro indica cuándo se utilizó la carpeta alternativa. Al iniciar una sesión nueva, la anterior pasa a `LSFD_CAD.previous.log`. Cada archivo está limitado a 5 MB. Si la sesión actual alcanza el límite, conserva las entradas más recientes.

## Instalación y autorización

1. Extrae el paquete público en la carpeta de GTA San Andreas de modo que el ASI quede en `modloader/LSFD CAD/LSFD_CAD.asi`.
2. Solicita a un administrador del LSFD un pase individual por un canal privado. En el Explorador, abre `%LOCALAPPDATA%`, crea la carpeta `LSFD CAD` y guarda allí el archivo como `member-pass.txt`. Activa la visualización de extensiones para comprobar el nombre.
3. Abre **Settings → API Diagnostics**. Pulsa **Connect** en Settings si el CAD ya estaba cargado. Tras instalar o renovar el pase se lee de nuevo al pulsar **Connect** estando desconectado. El pase permanece en tu perfil de Windows al actualizar el modloader.

Los archivos de acceso y la configuración ya instalados siguen siendo compatibles. Un pase en LocalAppData tiene prioridad sobre esas credenciales. Para renovar, reemplaza solo `member-pass.txt`. Para obtener privilegios Dispatcher, usa el PIN de Dispatcher asignado por el departamento.

La instalación limpia queda OFFLINE hasta que se instala un pase. Si MFC devuelve HTTP 401 o 403, el cliente pausa los reintentos y muestra cómo solicitar o renovar el acceso. Los fallos transitorios conservan la reconexión automática.

## Compartir un diagnóstico

1. Abre **Settings → API Diagnostics** en el CAD. La sección muestra el estado de MFC, el último error y código, el último intento, la versión y la ruta del registro.
2. Usa **Open Logs Folder** para localizar `LSFD_CAD.log`. Si el fallo ocurrió en el arranque anterior, adjunta `LSFD_CAD.previous.log`.
3. Usa **Copy Diagnostics** para copiar un resumen sin credenciales. Comparte ese resumen y el archivo de registro con quien mantenga el CAD por el canal que elijas.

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

V1.4.1 usa los pases individuales ya admitidos por MFC y conserva los modelos y recursos de V1.4. [Derechos y alcance](REDISTRIBUTION.md)
