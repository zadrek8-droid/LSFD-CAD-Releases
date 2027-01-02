# LSFD CAD V1.10.7 · Rendimiento de WaterFX

Instala la carpeta `modloader` del 7z con el juego cerrado. La mejora se aplica a `/waterfx` y `/manguera` y conserva la calidad seleccionada, las animaciones, los controles y los mensajes de sincronización.

## Causa comprobada

Equipar o volver a equipar la manguera podía leer los DDS y crear los siete atlas en una sola llamada del hilo del juego, incluso con el chorro cerrado. Al desequipar se descartaban esos recursos. El pase del mundo también calculaba la cámara, actualizaba la simulación y publicaba audio silencioso sin chorro ni partículas pendientes. El procesamiento de paquetes y los mensajes nativos de SA-MP siguen intactos. WinHTTP y BASS ya se ejecutaban fuera del hilo de render.

Los archivos del pitón y los atlas se leen fuera del hilo del juego. DX9 crea y carga las texturas en ese hilo en pasos separados, con un máximo de 2 MiB de copia por paso, y conserva los atlas al desequipar. El pase del mundo se omite cuando no hay agua que simular o dibujar. Las actualizaciones idénticas de WaterFX se descartan antes de construir el JSON. Si la cola MFC está ocupada, el cliente reintenta el estado en el siguiente fotograma. La publicación de audio tampoco espera por su mutex. [Administración de recursos DX9](https://learn.microsoft.com/en-us/windows/win32/direct3d9/managing-resources)

## Medición

El fixture DX9 independiente `tests/waterfx_performance.cpp` midió, con calidad Alta, 96,45 ms para la preparación síncrona anterior y un máximo de 1,90 ms por llamada con la carga escalonada. En esa ejecución el chorro cerrado no hizo trazas ni dibujos de agua. La primera emisión pasó de 2,64 ms con los atlas fríos a 0,31 ms después de la precarga. El máximo de la secuencia de 120 cuadros de emisión fue de 9,31 ms en ambas rutas. Los píxeles de todos los niveles mip, los mapas del núcleo y los recuentos de dibujo coincidieron. Son tiempos del fixture local, sin GTA SA ni SA-MP.

Los fixtures de ambos comandos también probaron equipar, abrir, recibir el snapshot al entrar tarde, cerrar, desequipar y desconectar contra MFC de producción. El servidor MFC sigue en el mismo despliegue.

En juego, abre **WaterFX Studio → WaterFX Diagnostics → Measure WaterFX frame costs**. Observa primero el movimiento remoto sin equipo, luego equipa sin pulsar el ratón y por último abre el chorro. El panel separa los máximos y promedios de intervalo de fotograma, actualización, cola MFC, objetos del gamemode, recursos, pitón y pase de agua. Desactiva y vuelve a activar la medición para reiniciar los contadores. Repite con ambos comandos y con otro jugador sin manguera a la vista.
