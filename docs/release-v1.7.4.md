# LSFD CAD V1.7.4 · WaterFX

## Instalación y uso

Con el juego cerrado, respalda tus preferencias y extrae el 7z en la carpeta de GTA SA 1.0 US conservando la estructura de modloader y una sola copia del ASI. Requiere SA-MP 0.3.DL-R1, ASI Loader, Mod Loader, DirectX 9 y el anim.img original. Conserva tus recursos autorizados de Truck 11 por separado. El paquete incluye Engine 11.

| Acción | Control |
| --- | --- |
| Equipar o retirar a pie | /waterfx |
| Abrir y cerrar | Mantén el clic izquierdo y suéltalo para cerrar |
| Ajustar dispersión | Alt + rueda |
| Volver a Straight Stream | Alt + clic central |
| Caminar y orientar | WASD y ratón |

La descarga es local e ilimitada. Funciona sin MFC, vehículos ni suministro. El chat, los diálogos y las interfaces que capturan la entrada suspenden la descarga. El agua ya emitida sigue en el mundo al girar o soltar. La versión conserva el modelo y la animación de la entrega anterior. El DFF tiene un único marco y carece de palanca independiente.

En **Ctrl + O → Settings → WaterFX Studio** ajusta el efecto en tiempo real. La apertura interpola Straight Stream (2°), Narrow Fog (17°), Medium Fog (41°) y Wide Fog (82°). Low, Medium, High y Ultra permiten ajustar el presupuesto hasta 8192 partículas. **Save JSON** guarda el perfil en LSFD_CAD/waterfx.json.

## Montaje local y límite del editor nativo

**Edit Attachment** queda deshabilitado. El pitón se dibuja como un clump propio de RenderWare sobre la mano derecha. Carece de objeto y ranura de adjunto SA-MP. No se reservan ranuras, se envían RPC de edición ni se cambia la cámara.

La inspección estática de samp.dll DL-R1 con SHA-256 bccdb297464bd382625635be25585df07a8fa6668bc0015650708e3eb4ffcd4b muestra que la entrada RVA 0x71F80 recibe un índice. El dibujo del editor consulta el objeto y sus datos mediante 0x13580 y 0x715D0, que exigen una ranura activa entre 0 y 9. El cierre 0x72660 pasa tanto la aceptación como la cancelación al serializador 0x72560 del RPC 116. Estas rutas impiden usar directamente el editor para este modelo local sin intervenir en el estado de red. Referencias de la API [EditAttachedObject](https://open.mp/docs/scripting/functions/EditAttachedObject) y [OnPlayerEditAttachedObject](https://open.mp/docs/scripting/callbacks/OnPlayerEditAttachedObject).

El ajuste previo sigue en **WaterFX Diagnostics → Enable attachment tests → D - Complete Nozzle**. **Save Transform** guarda posición en metros, rotación en grados y escala XYZ relativas a la mano en LSFD_CAD/waterfx-transform.json. **Revert** recupera el último archivo o el montaje original si no existe. La escala uniforme de versiones previas sigue siendo válida.

## Renderizado y comprobaciones

El modelo y el marcador comparten el emisor de nozzle.wfx, medido sobre el borde frontal del DFF por scripts/waterfx_assets.py. El pase de mundo usa la pose de la mano tras dibujar al personaje. El núcleo incluye filamentos, relieve, reflejos y ruptura. Los tres atlas y cuatro flipbooks originales aportan gotas, estelas, niebla, fragmentación y salpicaduras. Las colisiones se aproximan con un rayo central y hasta cuatro muestras de sectores por pase. Los bordes finos o móviles pueden quedar fuera del muestreo.

Activa **WaterFX Diagnostics → Visibility diagnostics** para ver el origen, dirección, caudal y contadores en el HUD. Aísla cada capa o activa el marcador. El pase DX9 usa función fija, prueba de profundidad y mezcla de alfa. Los contadores indican envíos al dispositivo.

La prueba sintética x86 tests/waterfx.cpp verificó la transformación con escala desigual, la apertura, el giro, el cierre, los rebotes, los límites del pool, los interruptores de capa y cuatro Reset. Sin geometría del modelo, las combinaciones Low/Straight, Medium/Narrow, High/Medium y Ultra/Wide produjeron 233, 289, 2137 y 3323 píxeles con profundidad libre y cero tras la barrera en el banco de 384 × 256. Falta verificar en el juego la salida por la boca, el contraste, los impactos y la estabilidad al caminar, girar, reequipar y reiniciar.
