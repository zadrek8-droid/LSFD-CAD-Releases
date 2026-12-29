# LSFD CAD V1.4.2 · Acceso público

1. Con GTA San Andreas y SA-MP cerrados, extrae `LSFD-CAD-V1.4.2.7z` en la carpeta de GTA San Andreas. El ASI debe quedar en `modloader/LSFD CAD/LSFD_CAD.asi`.
2. Al cargar, el CAD se conecta automáticamente a MFC como **Observer**. Los usuarios con acceso operativo vigente conservan su sesión de miembro y el PIN de Dispatcher.

El Observador recibe un estado inicial sin datos operativos y los movimientos del Tiller que tengan una sesión activa y un operador autorizado. El modelo personalizado del Tiller se usa desde una instalación con permiso de redistribución. Los pases rechazados en una instalación anterior dan paso a la conexión pública.

## Diagnóstico

Abre **Settings → API Diagnostics** para ver el acceso activo, el error HTTP o WinHTTP y la ruta del log. **Open Logs Folder** abre la carpeta y **Copy Diagnostics** copia el resumen sanitizado.

El archivo `LSFD_CAD.log` se genera al cargar el ASI. `LSFD_CAD.previous.log` conserva la sesión anterior. Se guardan junto al ASI o en `%LOCALAPPDATA%\LSFD CAD`. Cada archivo tiene un límite de 5 MB y DEBUG se desactiva de forma predeterminada. La conexión conserva la validación TLS de Windows.

## Validación automatizada

El servidor de prueba verificó el upgrade HTTP 101 y el snapshot público, bloqueó las operaciones de Dispatcher, SARP, IRI, MDT y el control de aparatos para Observador, y entregó la pose publicada por un operador autenticado. Los pases de miembros y el PIN Dispatcher se verificaron por separado. Las pruebas se ejecutaron con clientes simulados.
