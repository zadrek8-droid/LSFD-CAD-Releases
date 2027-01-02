# LSFD CAD V1.10.1 · WaterFX multijugador

Instala la carpeta `modloader` del 7z con el juego cerrado. El paquete trae el ASI x86, el Engine 11 autorizado y los recursos de WaterFX. Los comandos existentes del gamemode y del ASI conservan sus controles. La publicación de WaterFX usa la conexión MFC existente y se habilita al identificar la sesión SA-MP y al jugador local.

## Equipamiento y sincronización

`/waterfx` activa el equipo manual. La integración con `/manguera` confirma el attachment vinculado a la mano. El observador del comando ayuda a identificar por primera vez un modelo desconocido. Una firma aprendida también permite detectar el equipo a partir del attachment. Ambas rutas pasan al mismo controlador de equipamiento y publican un primer estado con el agua cerrada. El modo manual o de gamemode identifica el origen. Los dos envían el mismo formato de transformación, apertura y cierre, dirección horizontal y vertical, dispersión, velocidad y bloqueo de flujo. El receptor usa ese estado para aplicar el modelo, la pose persistente `csaw_part`, el chorro y el audio posicional.

Una recreación con el mismo perfil conserva el equipamiento aunque cambie el puntero o la ranura. Una desaparición transitoria de hasta 1,5 segundos sin una retirada explícita se tolera. La retirada correlacionada usa el umbral existente de 600 ms. La conexión y la secuencia MFC pertenecen al jugador y a su servidor SA-MP. El ciclo del objeto solo cambia el estado del equipo cuando la desaparición se confirma.

El cliente remoto comprueba que el original pertenece al peatón sincronizado y coincide con la firma aprendida o con un candidato único y estable vinculado a la mano. Solo omite el dibujo del original si el reemplazo ya renderizó. Ante candidatos ambiguos conserva el original y difiere el modelo personalizado. La comprobación del attachment se repite al recrearlo. La pose se mantiene una sola vez por peatón y el audio calcula la posición a partir de la mano y la cámara. La recepción, publicación y emisión lógica funcionan aunque falle la carga gráfica.

## Investigación de V1.9.0

El 7z público V1.9.0 contiene 20 recursos aprobados de WaterFX, entre ellos `nozzle.wfx`, los DFF y TXD de la boquilla, los DDS con sus mipmaps, los manifiestos JSON y el WAV. Solo contiene una carpeta de datos `LSFD_CAD`. El ASI público tiene SHA-256 `1bc715b06d2a064329489fb97c4d1b41e9bafc0a969f0c85c0433c891d63fa68` y lleva el commit `a30350681078fb4407083396e6b1b526130288cc`. El registro del segundo jugador, con el hash Git de ceros, corresponde a otro binario. El origen concreto de ese binario no está identificado. [Publicación oficial V1.9.0](https://github.com/zadrek8-droid/LSFD-CAD-Releases/releases/tag/v1.9.0)

En V1.9.0, el ciclo de WaterFX retornaba antes de iniciar el transporte si faltaba un hook de render o de entrada. El estado integrado dependía además del puntero vivo del attachment, y los controles de emisión dependían del clump y de DX9. Estos acoplamientos podían impedir el envío o interrumpirlo. El log recibido no identifica cuál condición ocurrió en esa sesión. Una conexión Observador a MFC confirmó que anuncia `waterfxVersion: 1`. El cliente ahora registra la capacidad anunciada, la disponibilidad de identidad, el envío del join, el snapshot y los cambios de equipamiento. Un HTTP 101 y el snapshot CAD por sí solos no demuestran que WaterFX haya entrado en la sala.

Las rutas de WaterFX parten del directorio del módulo obtenido con Win32 Unicode y usan nombres fijos dentro del paquete. Los DFF y TXD se leen con rutas Unicode y se entregan a RenderWare en memoria. Los errores distinguen apertura, lectura y decodificación. El WAV y BASS usan la carpeta de datos del ASI. La referencia al IMG original se limita a la vista de diagnóstico del modelo de GTA y se resuelve desde el EXE del juego. El paquete exige el WAV aprobado y el manifiesto de transformación.

## Verificación

El fixture x86 `tests/waterfx_sync.cpp` ejecuta por separado las rutas manual y gamemode. Comprueba join y snapshot, publicación inicial sin flujo, entrega y recepción de parámetros, apertura, cierre, desequipamiento y continuidad de sesión durante una recreación. Las pruebas de WaterFX ejercitan los recursos DDS/WFX, audio, transformación y Reset de DirectX 9 fuera del juego. La instalación aislada valida los 20 recursos por SHA-256, el formato PE x86, el commit de la compilación y la coincidencia del ASI extraído con el compilado.

Quedan pendientes las pruebas ingame con dos jugadores, incluyendo el equipamiento desde el gamemode, la sustitución del objeto remoto, un ciclo de recreación y el sonido desde ambas cámaras. La corrección del límite de plazas del Firetruck 407 se conserva y el crash de salida sigue pendiente de confirmación. [V1.10.0](release-v1.10.0.md)
