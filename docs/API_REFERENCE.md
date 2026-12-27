# Referencia de API

| Transporte | Ruta o evento | Resultado |
| --- | --- | --- |
| HTTP | `/health` | Producción devuelve `ok`, `protocolVersion` y `version`. Local devuelve `version`, `instance`, `revision` y `clients`. |
| HTTP | Otras rutas | 404. |
| WebSocket | Upgrade y protocolo 1 | Sesión y snapshot. Las operaciones CAD se envían como eventos. |

`server/src/server.js` implementa HTTP y el upgrade. `server/src/domain.js` es la referencia de validación. Para los campos del sobre, errores correlacionados y revisiones consulta [WebSocket Protocol](WEBSOCKET_PROTOCOL.md).
