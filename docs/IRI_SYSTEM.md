# IRI

`server/src/iri.js` envía informes de radio al backend opcional de inferencia y valida los resultados contra `shared/radio/iri_catalog.json`. `iriRadio` e `iriStatus` entran por WebSocket. El resultado semántico se devuelve a la conexión solicitante. Los cambios de estado siguen la ruta separada de autorización de unidad. El cliente puede volver al reconocedor local.

`deploy/iri` contiene la configuración de llama.cpp b6201 y Qwen2.5-1.5B-Instruct Q4_K_M. El inicializador verifica el SHA-256 del GGUF. `scripts/generate-iri-catalog.py` reconstruye el inventario a partir del manifiesto autorizado de voces.
