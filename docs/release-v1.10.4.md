# LSFD CAD V1.10.4 · Sincronización automática de WaterFX

Instala la carpeta `modloader` del 7z con el juego cerrado. Equipa la manguera con `/manguera` o `/waterfx`. Ambos modos publican el equipamiento confirmado, la transformación de la boquilla, la apertura y cierre, la dirección, la dispersión y el flujo continuo. El receptor reproduce el modelo, la pose `csaw_part`, el chorro y el audio posicional desde el estado recibido aunque no lleve su propia manguera.

## Causa y cambio

El segundo cliente del registro V1.10.1 quedó en `Waiting for WaterFX protocol capability`. Con esa condición activa, el cliente retornaba antes de pedir el snapshot. El equipamiento local y la conexión CAD podían funcionar sin que el cliente entrara en la sala de WaterFX.

WaterFX reutiliza directamente las funciones del Tiller para resolver la conexión DL-R1 y el ámbito del servidor SA-MP. Usa el mismo WebSocket MFC, la misma cola y despacho de eventos, el mismo patrón de entrada con solicitud y snapshot, y limita las actualizaciones de movimiento a intervalos de 100 ms. En el relay se conserva el formato existente de WaterFX que distingue jugadores mediante Player ID. El relay del Tiller conserva su flujo de vehículos. WaterFX pide la sala en cuanto la conexión y el Player ID son válidos, sin esperar `waterfxVersion`. La respuesta de snapshot confirma la entrada. Se conservan los pulsos requeridos por el relay, la recuperación al reconectar y las preferencias visuales existentes.

El receptor aplica los mensajes antes de actualizar los efectos de la escena. La pérdida temporal del objeto de un peatón remoto se trata como streaming y su estado puede volver a aplicarse. El modelo original solo se oculta si el reemplazo se ha dibujado y coincide con el attachment identificado. El chorro y el audio no esperan a que se pueda identificar el modelo original.

## Verificación

El fixture x86 `tests/waterfx_sync.cpp` entra en la sala con una sesión que solo anuncia la capacidad del Tiller. También aplica el snapshot remoto con el equipo local apagado. `tests/waterfx_websocket.cjs` usa los mensajes de estado producidos por ese fixture para probar la entrega real en dos conexiones Observador a MFC de producción. Pasaron los dos modos, la entrada tardía con el chorro activo, el cierre, el desequipamiento y la retirada al desconectar. El endpoint de salud devolvió MFC 1.6.1. Esta versión modifica el cliente y conserva el MFC desplegado.

Queda pendiente probar en juego el modelo, la animación y los efectos entre dos instalaciones del paquete. No se ejecutaron GTA ni SA-MP durante la verificación.
