# LSFD CAD V1.3 · Estabilizadores automáticos

En el Tiller Truck (Firetruck LA, modelo 544), sitúate junto a cualquiera de las dos carcasas y mantén **R**. Ambos brazos se extienden juntos y, al llegar al tope, bajan los dos pistones con sus zapatas. Mantén **R** otra vez para subir los pistones y retraer los brazos. Al soltar la tecla se conserva la posición. El círculo del HUD indica la distancia recorrida en el sentido de la operación.

Usa **E** en la consola para abrir el panel de la aeroescala. Sus mandos físicos requieren el despliegue completo de los estabilizadores. Antes de retraerlos, devuelve la escala a su posición original en los tres ejes. El despliegue requiere un vehículo detenido. Al perder el foco, abrir el chat o salir de la zona, vuelve a pulsar **R** desde una zona disponible para continuar.

## Geometría y recorrido

El rig de Apparatus base reutiliza las islas originales de `outrigger_pack` y `outrigger_feet`. El bastidor del Tiller aloja la guía fija. Bajo `outrigger_base`, los dummies `outrigger_slide_l/r` desplazan brazo y carcasa en −X/+X y sus hijos `outrigger_jack_l/r` bajan pistón y zapata en −Z. Cada brazo mide aproximadamente 1,104 m en X. El desplazamiento de 0,72 m conserva unos 0,38 m del brazo hacia el interior del bastidor. El pistón baja 0,42 m y queda unos 0,068 m dentro del extremo inferior de la carcasa según sus cotas verticales. La simulación es local y el chasis conserva su altura y suspensión.

El paquete local requiere el Firela actualizado. El modelo, la fuente Blender y sus vistas derivadas siguen sujetos al permiso de redistribución. [Derechos y alcance](REDISTRIBUTION.md).

## Verificación fuera del juego

- Release x86 y fixtures sintéticos de secuencia, progreso, pausa, independencia por vehículo, colas y selección. También pasaron las protecciones de MDT/DX9, radio, WinHTTP y WebSocket.
- Las 14 pruebas del servidor y sus verificaciones de compilación y sintaxis pasaron. El endpoint de MFC devolvió HTTP 200 con protocolo 1.
- Se renderizaron en Blender las poses retraída, parcial y desplegada. La exportación conservó 276 triángulos de brazos y carcasas y 848 de pistones y zapatas con sus materiales, UV, normales y orientación de las caras. Las geometrías ajenas al rig y la colisión original del DFF quedaron idénticas byte a byte.
- GTA San Andreas y SA-MP permanecieron cerrados. La comprobación de holgura se hizo con la geometría y las vistas de Blender.

| Archivo local | SHA-256 |
| --- | --- |
| ladder.blend | 10f77cd6cf9e63b2d0ec162d95dba4192edc1a7193195a9241d959e3ca7b4f36 |
| firela.dff | ceb0e9a2b5bbcff9a143fff383cbc00dc32626630a24882c744d6dd55994156d |
| firela.txd | d6cd1058e98dee353d4c9e2138cea55672a72557ab001421060efec05f172210 |
