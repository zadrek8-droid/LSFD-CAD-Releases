# LSFD CAD V1.1.1

El punto de interacción usa el Firela de Apparatus Pro Max/Apparatus base. La distribución local incluye copias de sus archivos firela.dff y firela.txd. Conserva tu pase y configuración personal. En el costado izquierdo de la plataforma, delante de la consola, mantén E para abrir el panel y pulsa Esc para cerrarlo.

## Causa y corrección

V1.1 rechazaba el Firela original aun en el slot 544. Su jerarquía tiene ladder_control, ladder_base, turntable y ladder_aereal. El filtro anterior exigía cad_console y cad_turn, nombres del Truck 11 preparado. En la variante separada del Truck 11, la consola existe en el remolque, por lo que filtrar por 544 podía descartarla antes de examinar la jerarquía. Además, el registro anterior dependía de que el vehículo se dibujara y el panel local quedaba detrás de la compatibilidad de bomba de MFC.

V1.1.1 consulta los vehículos activos del juego, incluso cuando el jugador está encima y la cámara deja de dibujarlos. Identifica el conjunto por los marcos y sus relaciones. Conserva la compatibilidad con las dos jerarquías CAD. La búsqueda del panel local prescinde de la versión del protocolo de bomba. [CPools en Plugin-SDK](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/CPools.cpp).

## Medición

En ladder.blend el rayo sobre ladder_base en X = -1,015, Y = -1,756 alcanza Z = 1,171317. La caja de apoyo del firela.dff exportado tiene su cara superior en Z = 1,17131746 y contiene ese XY. El punto relativo a ladder_base es (-1,032806, -0,134402, 0,102970). El ASI aplica las matrices padre hasta la raíz y después la matriz del vehículo. El menú calcula el desplazamiento y la altura del origen del personaje desde ese punto de apoyo. Rechaza la cabina y el espacio bajo el vehículo.

## Diagnóstico

Para una prueba, agrega esto a la sección existente de config.ini y vuelve a cargar el cliente. Retira la entrada o cámbiala a 0 para ocultarla.

```ini
[Apparatus]
TillerDiagnostics=1
```

El cuadro local muestra el índice de modelo GTA, el perfil, la posición local del jugador, el punto en el mundo, la distancia, la altura y el motivo de bloqueo. El cuadro no escribe archivos ni transmite datos a MFC.

## Pruebas

Se comprobó fuera del juego la jerarquía del Firela original, la transformación con vehículo girado, la entrada por la plataforma y el rechazo desde la cabina o debajo. Se verificaron los recursos con Direct3D 9, la captura de teclado, el WebSocket, el paquete completo y el ASI Release x86. No se inició GTA SA ni SA-MP.

SHA-256 del candidato LSFD-CAD-V1.1.1.7z: 09B2B975F39814B4E8158C96165A12CA28AABECD2B78ACC85342957CD72301BD. Los 246 archivos de Blender544 conservan su SHA-256 respecto de V1.1.
