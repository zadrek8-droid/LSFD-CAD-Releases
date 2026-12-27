# Pruebas de regresión

| Área | Verificación existente |
| --- | --- |
| Entrada | `queue.cpp`, `queue_win.cpp`, `input_focus.cpp` y las pruebas de entrada de `apparatus_dx9.cpp`. |
| WebSocket | `api_websocket.cpp` y su fixture local, más el gate WinHTTP del paquete. |
| Apparatus y MDT | `apparatus.cpp`, `apparatus_dx9.cpp`, `mdt_math.cpp` y `mdt_interaction.cpp`. |
| Radio e IRI | `radio06.cpp`, `server/test/iri.test.js`. |
| Backend | `npm test` en server, con tests de producción, SARP y entrenamiento. |
| Paquete | Inventario y test de integridad de 7-Zip, versión PE y recursos requeridos. |

Los workflows de CI cubren el subconjunto x86 y la validación de servidor. Un fixture Win32 o DX9 aislado verifica rutas específicas. La validación de campo registrada para V1.0.5.7 corresponde a la confirmación del usuario.
