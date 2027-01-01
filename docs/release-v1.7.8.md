# LSFD CAD V1.7.8 ? Continuous Flow Lock y recuperaci?n DX9

Mant?n pulsado el clic izquierdo durante cinco segundos para activar FLOW LOCKED. Puedes soltar el bot?n, caminar, orientar el chorro con Alt izquierdo y ajustar el patr?n. El siguiente clic muestra FLOW CLOSED y detiene la emisi?n hasta que sueltes y pulses otra vez. El agua ya emitida termina su trayectoria. Un clic breve conserva la descarga moment?nea. Los avisos usan las transiciones del HUD.

En Ctrl + O ? Settings ? WaterFX Studio, Continuous Flow Lock viene activado y Activation Time permite elegir entre 2 y 10 segundos. Save JSON conserva ambos valores en el perfil local. Desequipar, cambiar de personaje, morir, entrar en un veh?culo, desconectarse o perder el foco cancela el flujo. Las interfaces que capturan entrada tambi?n lo cierran. Tras volver al juego, inicia la descarga con un clic nuevo.

El Reset anterior liberaba tanto el b?fer din?mico y el bloque de estados como los atlas administrados, y depend?a de recargar WaterFX entero desde EndScene. El pase de agua tampoco verificaba el estado cooperativo antes de dibujar. Ahora se suspende el pase durante la p?rdida del dispositivo, se liberan el b?fer y el bloque de estados, se conservan los atlas y se recrean los objetos de dispositivo al recuperar DX9. LSFD_CAD.log registra la p?rdida, Reset y recuperaci?n. La ventana invalida el estado de entrada al perder el foco, incluso si la p?rdida y la recuperaci?n ocurren entre dos cuadros.

La prueba x86 cubre el umbral, cierre, rearmado, p?rdida de entrada, persistencia y cuatro Reset con atlas conservados. Las secuencias reales de Alt+Tab y cambios de resoluci?n quedan pendientes de verificaci?n en el juego.

Consulta la [persistencia y los ajustes predeterminados](release-v1.7.7.md).
