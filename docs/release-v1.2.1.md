# LSFD CAD V1.2.1 — Automatic Return & Free Camera

Abre el panel de la aeroescala manteniendo E en el puesto del operador.

- Haz doble clic en la palanca izquierda para retraer los tramos, en la central para orientar la plataforma como en el modelo original y en la derecha para bajar la escala a su ángulo de reposo. Pierce indica el movimiento y la posición durante el regreso. Aerial Speed ajusta la velocidad.
- El giro automático espera a que se retraigan los tramos. La bajada automática espera además a que la plataforma quede alineada. Si está girada, solicita el retorno con la palanca central o alinéala manualmente.
- Arrastra la palanca correspondiente para cancelar su retorno. Emergency Stop, minimizar, cerrar, perder el foco o perder el vehículo cancelan las órdenes activas.
- Pulsa el icono de minimizar arriba a la derecha para observar la escala con la cámara normal de GTA. Usa E al ver **E — RESTAURAR PANEL** dentro de la zona de operación. La sesión conserva sus ajustes y la pose alcanzada. ESC finaliza la interacción.

## Referencia y verificación

El usuario confirmó el funcionamiento de V1.2 dentro del juego. El commit privado de referencia es 45957d1. El retorno usa los límites, velocidades y transformaciones del rig documentados en [V1.2](release-v1.2.0.md). Los fixtures sintéticos de V1.2.1 comprueban velocidad, orden de los movimientos, cancelación y llegada a cero.

El Firela y los renders derivados siguen sujetos al permiso de distribución documentado en V1.2. El paquete local usa el Firela de esa versión. [Derechos y alcance](REDISTRIBUTION.md).

- Release x86 y fixtures sintéticos de colas, foco, aeroescala y MDT aprobados.
- DX9 sin juego, interacción MDT, radio, audio, WinHTTP y WebSocket aprobados. El servidor pasó sus 14 pruebas y sus verificaciones de compilación y sintaxis.
- MFC devolvió HTTP 200 con protocolo 1. El ASI extraído del paquete local recibió HTTP 401 sin pase y completó dos sesiones autenticadas con snapshot inicial al usar un pase privado aparte. No hubo redespliegue.
- GTA San Andreas y SA-MP permanecieron cerrados. La holgura del retorno en el juego queda sin verificar.
