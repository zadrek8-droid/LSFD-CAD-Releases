# LSFD CAD V1.1

Extrae la carpeta modloader en la raíz de la instalación. Conserva el pase MFC y la configuración personal. El panel requiere un Truck 11 compatible en el slot 544, con la jerarquía cad_turn y cad_console. La instalación del camión se obtiene por separado. El cliente muestra **OPERAR AEROESCALA** cuando el jugador está de pie en el puesto de la consola. Mantén E para abrir, usa la rueda para acercar, arrastra con el botón central para mover la vista y pulsa Esc para salir.

Mantén y arrastra los mandos de la escala y del monitor. En Aerial Speed, el clic izquierdo avanza y el derecho retrocede por Slow, Normal y Fast. Los cinco botones inferiores del LCD abren las páginas Posición, Escala, Monitor, Intercom y Sistema. El estado dura durante la sesión del panel. El LCD indica **SIMULACIÓN** y muestra guiones para las magnitudes físicas. La información de Pierce consultada describe la supervisión de aparatos, pero no permite identificar la disposición de este firmware. [Soporte de Pierce](https://www.piercemfg.com/service/product-support).

## Modelo y recursos

- Donante local de Apparatus Pro Max en Apparatus base/ladder.blend. Se conservan malla, UV y atlas originales de ladder_control. El Blender de trabajo separa componentes por islas y renderiza su recorrido con los atlas originales en emisión y vista Standard, igual que el pase de tinta del Engine. El límite de resolución de las inscripciones está en el atlas de 256 × 256.
- La posición del operador se eligió delante de las palancas sobre el lateral izquierdo. En el donante, el rayo vertical sobre ladder_base en X = −1,015 e Y = −1,756 alcanza Z = 1,17132. En el Blender reimportado del Truck 11 544, la posición equivalente se comprobó por intersección sobre cad_base y se expresa como (−1,16, −0,15, 0,116025) en cad_turn. El cliente compone las matrices de la jerarquía del vehículo y comprueba el radio horizontal y la altura del jugador respecto a la plataforma. La colisión de la carrocería existente queda 0,347 m por debajo de esa superficie donde se para el operador. La tolerancia vertical admite ese apoyo dentro del radio del puesto.
- Regenera Blender544 con scripts/vehicle/apparatus/render_544.py siguiendo la invocación indicada en el script. El recurso contiene un fondo de 1824 × 1984, el perfil de proyección del LCD y las secuencias de poses que carga el ASI.

## Verificación

Se compiló el cliente Release x86. Las pruebas sin juego cubrieron captura de teclado en una ventana de prueba, reconexión WebSocket y snapshots, procesamiento de radio, posición de interacción en una matriz de vehículo rotada, rechazo desde debajo de la plataforma o desde la cabina e imágenes de Engine y Tiller dibujadas con Direct3D 9. La validación en juego queda fuera de esta fase.

El candidato local LSFD-CAD-V1.1.7z pasó la comparación del inventario y la prueba de integridad de 7-Zip. Su SHA-256 es 4EBF8DB3AD61B684353BE215C3570FA992FE384041AF46ADA143A07C9E7C028F. El ASI extraído obtuvo HTTP 401 sin pase y HTTP 101 con sesión y snapshot en dos conexiones autorizadas. MFC respondió al chequeo de salud con protocolo 1. Los SHA-256 de los DFF y TXD en FINAL/modloader coinciden con los de la entrega anterior.
