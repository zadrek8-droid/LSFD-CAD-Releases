# LSFD CAD V1.4.3 · Control público del Tiller

Extrae `LSFD-CAD-V1.4.3.7z` en la carpeta de GTA San Andreas con el juego cerrado. El ASI queda en `modloader/LSFD CAD/LSFD_CAD.asi`. El Tiller personalizado requiere los modelos compatibles de una instalación autorizada. La descarga incluye Engine 11, las consolas y los recursos de la distribución aprobada.

La sesión pública de MFC puede controlar temporalmente un Tiller compatible. Abre la aeroescala con **E** o mantén pulsada **R** en la zona de los estabilizadores. Si otra sesión opera ese vehículo, el ASI indica que está ocupado. Si MFC rechaza la solicitud, el ASI muestra el motivo. Si la respuesta tarda más de 1,8 segundos, el ASI presenta el aviso y permite reintentar. [Protocolo y límites](APPARATUS_SYNC.md)

## Causa confirmada

MFC 1.0.4 aceptaba el WebSocket público, pero `apparatus-sync.js` reservaba las concesiones y el alta del primer observador a sesiones privadas. Aun si se eliminaba ese filtro, la lista de eventos públicos de `server.js` descartaba las confirmaciones al operador. El ASI V1.4.2 solo distinguía el rechazo `busy` y reemitía la solicitud sin una espera acotada. [Servidor anterior](https://github.com/zadrek8-droid/LSFD-CAD-Releases/blob/v1.4.2/server/src/apparatus-sync.js) · [Eventos públicos anteriores](https://github.com/zadrek8-droid/LSFD-CAD-Releases/blob/v1.4.2/server/src/server.js) · [Cliente anterior](https://github.com/zadrek8-droid/LSFD-CAD-Releases/blob/v1.4.2/client/apparatus/sync_544.h)

## Validación automatizada

Dos clientes WebSocket sin credenciales obtuvieron HTTP 101 y abrieron una instancia sintética del Tiller. El segundo recibió el despliegue de estabilizadores y el giro de la aeroescala. MFC bloqueó sus intentos de adquirir, renovar, liberar, sobrescribir o reiniciar el aparato del primer operador, incluso con el token de la concesión ajena. Al liberarlo, el segundo obtuvo una concesión nueva y continuó desde la pose actual. La suite verificó interbloqueos, secuencias, límites, caducidad, pérdida de observación y acceso Dispatcher mediante PIN. La validación se hizo fuera del juego.
