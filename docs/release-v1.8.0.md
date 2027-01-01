# LSFD CAD V1.8.0 — Integración automática de mangueras

En SA-MP 0.3.DL-R1, escribe `/manguera` como de costumbre. WaterFX compara los objetos vinculados al personaje antes del envío y durante los 2,2 segundos posteriores. Busca cambios en accesorios de mano y objetos del servidor acoplados al personaje cerca de una mano. Si la identificación es ambigua, se conserva la representación del servidor, salvo cuando una firma aprendida identifica un solo candidato. Un ciclo correlacionado de equipamiento y retirada guarda la firma por servidor en `%LOCALAPPDATA%/LSFD CAD/WaterFX/server-hoses.json`.

El cambio de modelo se aplica durante el renderizado local y requiere que la boquilla WaterFX haya podido dibujarse. La retirada del objeto, la muerte, la entrada al vehículo y la desconexión cierran el flujo y liberan la sustitución. Al volver a pie o después de reaparecer, usa el comando normal para iniciar otra detección. Al desactivar **Automatic Server Hose Replacement** en WaterFX Studio vuelve la representación original. `/waterfx` sigue disponible para pruebas independientes.

- Clic izquierdo para expulsar agua. Mantén cinco segundos para fijar el flujo si **Continuous Flow Lock** está activado. Otro clic lo cierra.
- Alt izquierdo y ratón orientan el chorro. Alt y rueda ajustan la dispersión.
- N sigue llegando al gamemode. El efecto que el servidor pueda activar con esa tecla queda pendiente de identificar mediante una señal específica del efecto.
- Busca `WaterFX hose` en `LSFD_CAD.log` para ver detección, candidatos, sustitución y retirada.

Verificación estática de DL-R1 a partir del binario local con marca PE `0x5a6a3130`. Se verificaron la ruta de envío de comandos, el RPC 113 de accesorios y el RPC 75 de vinculación de objetos al jugador. La selección del render y la estructura de acoplamiento físico se contrastaron con [CObject::Render](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Entity/Object/Object.cpp) y [CPhysical](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/CPhysical.h). La identificación del gamemode concreto queda pendiente de la prueba dentro del juego.

Las pruebas x86 con datos sintéticos verificaron el comando, los cambios de accesorio, la ambigüedad, las firmas aprendidas, la persistencia, el audio y la recuperación DirectX 9 en cuatro ciclos de Reset.

Copia la carpeta `modloader` al directorio de GTA San Andreas. El paquete incluye el ASI x86 y los recursos autorizados de las versiones anteriores. Consulta las [notas de audio](release-v1.7.9.md) para instalaciones con un bucle local autorizado.
