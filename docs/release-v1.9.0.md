# LSFD CAD V1.9.0

Instala el directorio `modloader` en la raíz de GTA San Andreas. En el cliente SA-MP 0.3.DL-R1, usa `/waterfx` para equipar un pitón independiente o `/manguera` para usar el sistema del gamemode. El modo independiente funciona sin conexión con MFC. La integración automática requiere identificar el objeto original de forma inequívoca.

En **Ctrl + O → Ajustes → WaterFX Studio**, **Multiplayer Sync** y **Remote WaterFX** se activan de fábrica. Ajusta el volumen y la distancia de las mangueras remotas en el mismo panel. La calidad Low, Medium, High o Ultra se aplica en el equipo de cada jugador.

## Sincronización

MFC anuncia `waterfxVersion: 1` en la sesión WebSocket existente. `waterfx.sync` acepta las acciones `join`, `state`, `pulse` y `leave`. El servidor asigna un identificador a cada participación y vincula las actualizaciones al socket. El primer socket que registra un Player ID en una sala conserva el puesto hasta salir, desconectarse o caducar. En el acceso público, el cliente declara el servidor y el Player ID de SA-MP.

El snapshot contiene las mangueras equipadas de la sala. Cada estado lleva secuencia, modo, flujo, ángulos, dispersión, velocidad y transformación del pitón. El cliente envía cambios de dirección hasta unas 15 veces por segundo y verifica la identidad y el streaming del personaje para generar los efectos. Un pulso mantiene viva la participación y caduca tras 12 segundos sin actividad. La simulación remota limita el render a 24 modelos, ocho chorros cercanos, 4096 partículas y seis fuentes sonoras.

## Postura y representación original

La postura conserva la primera clave parcial de `CHAINSAW:csaw_part`, con los mismos fundidos de WaterFX. La referencia de la postura es [V1.7.3](release-v1.7.3.md). El desensamblado local de `samp.dll` DL-R1 confirmó las entradas `CPed::PerformAnimation` y `CPlayerPool::Delete` del mapa de SAMP-API. Los clientes reconstruyen la postura y el emisor a partir de la mano del personaje en GTA.

Para el reemplazo local se usa la correlación existente de `/manguera`. La sustitución remota del objeto requiere una coincidencia única con un perfil aprendido en ese cliente. Ante una identificación ambigua se conserva el objeto original.

La emisión nativa del gamemode sigue pendiente de identificación y de una prueba ingame. Falta verificar con GTA la ruta efectiva de la reaplicación, la postura, el streaming, la recuperación de DirectX 9 y la eventual superposición de efectos nativos.

## Verificación local

Las 19 pruebas de MFC pasaron. Los clientes WebSocket sintéticos probaron HTTP 101 sin credencial, compatibilidad del protocolo anterior, equipamiento simultáneo, cambios independientes de flujo, dirección y dispersión, snapshot tardío, secuencias obsoletas, desconexión, reutilización de Player ID y cambio de sala.

La prueba independiente de WaterFX verificó la selección de objetos, la simulación, el audio, el flujo continuo, la persistencia y los cuatro niveles de calidad con reinicios de DirectX 9. Se ejecutó fuera de GTA y SA-MP.
