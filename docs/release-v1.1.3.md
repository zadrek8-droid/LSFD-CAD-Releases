# LSFD CAD V1.1.3

Mant?n E en el punto de interacci?n del Tiller. Pulsa Esc para cerrar. Conserva el ajuste de fondo y opacidad de `[Apparatus]`.

## Mandos

- Mant?n clic sobre cualquier joystick y arrastra en dos ejes. X aumenta hacia la derecha e Y hacia delante. El recorrido tiene un l?mite circular y admite diagonales. Suelta para dejarlo en la posici?n elegida. Arrastra hacia el centro o haz doble clic para centrarlo.
- Haz clic en un interruptor para cambiarlo de posici?n o arr?stralo verticalmente hacia el extremo deseado. Emergency Hydraulic Power usa ON arriba y OFF abajo. Nozzle Control usa STREAM / FOG, RIGHT / LEFT y LOWER / RAISE, seg?n las inscripciones. Al abrir por primera vez, estos cuatro interruptores parten del extremo inferior.
- El cliente conserva los ajustes de cada veh?culo mientras dura la sesi?n del juego. Las posiciones retenidas son estados de la interfaz. Cualquier integraci?n f?sica futura debe exigir una orden de movimiento separada y expl?cita.

## Pantalla Pierce

Los cinco botones abren EXT, GIRO, ELEV, SIS y NOZ. Las tres primeras p?ginas presentan X e Y entre ?1 y +1, la direcci?n y el porcentaje radial de desplazamiento de cada joystick. SIS muestra Aerial Speed, Emergency Stop, Emergency Hydraulic Power, DC Lights y Ladder Illumination. NOZ muestra las posiciones de Nozzle Control y el estado del intercomunicador. Los valores identificados como mandos locales representan la posici?n de los controles. La escala f?sica no se mueve en esta simulaci?n.

## Recursos y procedencia

V1.1.2 reiniciaba los mandos centrados al soltar y creaba un estado nuevo al abrir el panel. La captura de arrastre usaba un solo eje por joystick. La implementaci?n de V1.1.2 es la referencia hist?rica. [C?digo V1.1.2](https://github.com/zadrek8-droid/LSFD-CAD-Releases/blob/c499e72/client/apparatus/panel_544.h).

V1.1.3 mantiene la base RGBA de 1824 ? 1984 y el atlas Modern Silver de 1024 ? 1024. El render de la base coincide p?xel a p?xel con V1.1.2. La geometr?a de empu?adura, eje y fuelle se posa en Blender sobre una cuadr?cula de 25 ? 25 limitada al c?rculo. El montaje permanece anclado. Los sprites se recortan por pose y conservan la oclusi?n por la estructura fija. El cliente interpola la proyecci?n con un solo sprite por joystick y guarda hasta doce poses recientes de cada uno. La base y los sprites cargados ocupan hasta unos 28,6 MiB de p?xeles BGRA, antes de la sobrecarga del dispositivo y copias del controlador.

El perfil visual Blender544 de esta entrega usa el esquema 3. Instala el ASI y la carpeta Blender544 de la misma versi?n. El comando de Blender y el origen de las texturas est?n en las notas de V1.1.2. Los renders derivados requieren permiso de redistribuci?n para el paquete p?blico. [Pipeline y textura](release-v1.1.2.md) ? [Derechos y alcance](REDISTRIBUTION.md).

## Verificaciones

Los fixtures fuera del juego comprueban la cuadr?cula y sus recursos en Direct3D 9, el arrastre en dos ejes a dos niveles de zoom, la retenci?n al soltar y al reabrir, la independencia entre veh?culos, el reciclado de la ranura, la vuelta manual al centro y el doble clic. Tambi?n comprueban los interruptores por clic y arrastre vertical, el rechazo de arrastre lateral y la renderizaci?n de las cinco p?ginas Pierce. Se ejecutaron las protecciones de teclado, MDT, radio, API WinHTTP, reconexi?n y snapshot WebSocket y las 14 pruebas del servidor. No se ejecut? GTA San Andreas ni SA-MP.
