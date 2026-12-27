# WebSocket Protocol

El transporte usa frames de texto UTF-8. Petición de resincronización de ejemplo:

```json
{"protocolVersion":1,"event":"resync","requestId":"sample-1","revision":0,"payload":{}}
```

| Mensaje | Uso |
| --- | --- |
| `session`, `snapshot` | Identidad de sesión y estado inicial. |
| `ack`, `error` | Resultado correlacionado por `requestId`. |
| `delta` | Cambios ordenados por revisión, con tripletas de colección, clave y valor. |
| `clock` | Referencia periódica del reloj del servidor. |
| `resync` | Solicitud de snapshot al detectar un salto. |

El servidor añade `timestamp` en milisegundos. Se limitan los payloads de entrada a 16 KiB. `client/network/network.h` aplica reconexión progresiva. Las operaciones sin confirmación requieren revisión del estado tras reconectar. `domain.js` y los manejadores de `server.js` describen los eventos CAD, IRI y Apparatus.
