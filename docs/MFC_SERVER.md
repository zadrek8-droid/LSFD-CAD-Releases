# Servidor MFC

MFC es el servicio de despacho implementado en Node.js. `server/src/server.js` abre SQLite, aplica `server/migrations` y carga el estado y su revisión. `domain.js` define esquemas y operaciones. `network.js` selecciona el modo de escucha y `production.ts` aporta la configuración y autorización de producción. `connections.js` contiene diagnóstico de conexiones.

Al conectar, cada cliente recibe `session` y `snapshot`. Una mutación operativa válida comprueba la revisión, persiste el cambio y difunde un `delta`. El cliente originador recibe respuesta correlacionada por `requestId`. Una revisión antigua obliga a recargar o revisar antes de repetir la operación. El simulador de aparatos mantiene sus propias sesiones en `apparatus.js`.
