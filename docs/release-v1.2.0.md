# LSFD CAD V1.2

Instala el modloader de V1.2 con el Firela actualizado de Apparatus base en el slot 544. Conserva tu configuración personal y tu pase MFC. Mantén E delante de la consola para abrir el panel y pulsa Esc para cerrarlo. El puesto acompaña a la plataforma.

- Arrastra el joystick izquierdo hacia delante o atrás para extender o retraer, el central a derecha o izquierda para girar y el derecho hacia delante o atrás para subir o bajar.
- La inclinación en el eje operativo determina la velocidad. Slow, Normal y Fast aplican factores de 0,5, 1 y 1,5. Al soltar, la escala se detiene en la pose alcanzada y el joystick conserva su posición visual.
- Emergency Stop bloquea el movimiento. Después de liberarlo, inicia un nuevo arrastre.
- El LCD Pierce muestra longitud desde el eje de elevación hasta la punta, porcentaje de extensión, giro relativo a la posición retraída y elevación respecto a la plataforma. Las páginas de movimiento indican la dirección efectiva o HOLD. SIS muestra velocidad y parada.

## Modelo y límites

El DFF actualizado confirma la cadena ladder_rotation → ladder_elevation → ladder_slide_02 → frame_2. La consola, la base de plataforma y el plato son hijos de ladder_rotation. Las mallas ladder_aereal, ladder_section_02 y forks siguen los tres tramos. El giro usa Z local, la elevación usa X local y los tramos deslizan por +Y local. La pose retraída tiene una elevación de 0,256°. Los topes del rig fuente son 68° de recorrido de elevación y −70° a +85° alrededor de Z local. La pantalla expresa el giro en sentido horario, entre −85° y +70°.

Los vértices de ladder.blend proyectados sobre Y de ladder_elevation dan una punta retraída a 9,304 m del pivote. El recorrido del rig es 5,15 m para el tramo intermedio y 5,32 m adicionales para la punta. Los intervalos de los rieles conservan 2,18 m y 1,73 m de solape respectivamente. Ambos superan dos veces la longitud de la guía (0,702 m). A máxima extensión el LCD indica 19,77 m. Los límites son de esta geometría y no representan una tabla de carga del fabricante.

## Verificación y procedencia

La versión V1.1.3 mostraba la inclinación de las palancas y retenía sus posiciones como estado visual. El código de V1.1.3 confirma que esas posiciones no se aplicaban al vehículo. [Código histórico](https://github.com/zadrek8-droid/LSFD-CAD-Releases/blob/4a86d99/client/apparatus/panel_544.h).

Las verificaciones se realizaron fuera del juego. Los modelos originales se abrieron en lectura y las copias de DFF y TXD se verificaron por SHA-256. El fixture x86 comprueba paso temporal, límites, solape, detención y pose compuesta. Las protecciones locales de entrada, DX9, MDT, radio, WinHTTP y WebSocket y las 14 pruebas del servidor pasaron. El endpoint de salud de MFC devolvió HTTP 200 con protocolo 1. Las cuatro vistas de Blender son retraída, elevada, girada y completamente extendida.

SHA-256 de los insumos de Apparatus base:

| Archivo | SHA-256 |
| --- | --- |
| ladder.blend | 790ab4a4586173a11a157c6d0ba5a7116bbe64d3edf5c19a178f05880de9c131 |
| firela.dff | f9f9a7160696487348c7f12f4be6fff64e7057872245cb1a99ebc8484323cba4 |
| firela.txd | d6cd1058e98dee353d4c9e2138cea55672a72557ab001421060efec05f172210 |

El movimiento es local y la plataforma giratoria conserva su punto de acceso visual. Esta versión carece de sincronización en red y colisión dinámica. El Firela y las vistas derivadas se preparan para uso local mientras se documenta el permiso de redistribución. [Derechos y alcance](REDISTRIBUTION.md).
