# LSFD CAD V1.3.1 · Corrección de estabilizadores

La instalación inspeccionada tenía el ASI V1.3 y un `firela.dff` de V1.2 en `Vehículos LSFD`. Ese modelo conserva `outrigger_pack` y `outrigger_feet` sin los cinco frames del rig. El ASI descartaba el vehículo para la interacción R y bloqueaba también la aeroescala. La comparación de SHA-256 identificó el DFF instalado como el original respaldado antes de V1.3.

Actualiza el ASI y sustituye el `firela.dff` activo por el de Apparatus base V1.3. Comprueba que solo una carpeta habilitada en modloader suministre Firetruck LA (544). Los dos DFF usan el mismo TXD. Conserva tu configuración y tu pase MFC aparte.

- **R** se evalúa por su estado físico en la zona de cada estabilizador. La captura de teclado existente sigue controlando el enrutamiento. Si pierdes el foco, abres el chat o sales de la zona, suelta R antes de reanudar. Cada vehículo conserva su recorrido.
- Los puntos de interacción se obtienen de la matriz mundial que utiliza RenderWare. El chequeo de velocidad tolera el asentamiento leve. La aeroescala se desbloquea al completar el despliegue en modelos con el rig. Los Firela anteriores recuperan sus mandos de aeroescala.
- El juego identifica el vehículo por su modelo 544. Los dummies operativos coinciden con `outrigger_base`, `outrigger_slide_l`, `outrigger_slide_r`, `outrigger_jack_l` y `outrigger_jack_r`. Las matrices de reposo del DFF verifican ±X para los brazos y −Z para los pistones, con 0,72 m y 0,42 m de recorrido respectivamente. La comprobación conserva unos 0,068 m de inserción vertical del pistón. [API RenderWare en Plugin-SDK](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/RenderWare.cpp)

## Diagnóstico

Establece `OutriggerDiagnostics=1` en `[Apparatus]` de `LSFD_CAD/config.ini`. El HUD muestra el modelo detectado, los frames presentes o ausentes, la distancia al punto de interacción, el estado físico y de captura de R, la condición de bloqueo y la posición y progreso de cada mecanismo. El valor por defecto es `0`.

## Verificación

Las vistas de Blender muestran el 0, 25, 50, 75 y 100 % del recorrido físico a partir de los mismos límites que usa el ASI. Se cotejaron el parentesco, los ejes, las escalas, la posición de reposo y el encastre contra el DFF. Se conservaron los tres archivos de modelo y la colisión. Las pruebas x86 comprueban la secuencia, las matrices, el umbral de velocidad, la pausa y el aislamiento entre vehículos. La verificación se realizó fuera del juego.

| DFF | SHA-256 |
| --- | --- |
| V1.2 encontrado en la instalación | f9f9a7160696487348c7f12f4be6fff64e7057872245cb1a99ebc8484323cba4 |
| Rig V1.3 usado por V1.3.1 | ceb0e9a2b5bbcff9a143fff383cbc00dc32626630a24882c744d6dd55994156d |

La distribución local contiene el modelo y los recursos necesarios para la aeroescala. La redistribución del Firela y los renders derivados requiere el permiso indicado en la documentación de derechos. [Derechos y alcance](REDISTRIBUTION.md)
