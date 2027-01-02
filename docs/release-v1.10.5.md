# LSFD CAD V1.10.5 · Recuperación de WaterFX

Instala la carpeta `modloader` del 7z con el juego cerrado. Al volver a GTA SA, `/waterfx` y `/manguera` conservan la boquilla equipada, la pose y la configuración. Un clic izquierdo nuevo abre el chorro. Si el botón quedó presionado al cambiar de ventana, suéltalo antes de pulsarlo de nuevo. El bloqueo de flujo se cancela al perder el foco.

La ruta anterior difería la reconstrucción del buffer de vértices y del bloque de estados hasta un pase posterior. Un fallo de creación bloqueaba todos los reintentos hasta otro Reset. También volvía a consultar el botón al consumir la interrupción de foco, lo que podía confundir el primer clic nuevo con uno retenido. Ahora WaterFX libera sus objetos volátiles antes del Reset, los reconstruye al tener éxito y reintenta una reconstrucción fallida cuando el dispositivo está operativo. Las texturas del pool administrado de DX9 se conservan durante el Reset. [Dispositivos perdidos en Direct3D 9](https://learn.microsoft.com/en-us/windows/win32/direct3d9/lost-devices)

`WM_KILLFOCUS`, `WM_SETFOCUS` y `WM_ACTIVATEAPP` registran los botones y Alt retenidos en la transición. La lógica compartida cancela el flujo, el bloqueo y las entradas pendientes sin desequipar. La apertura y el cierre usan el canal de sincronización existente. El servidor MFC conserva su despliegue actual.

El paquete incluye también el anclaje trasero del Firetruck 407. [Verificación del modelo](FIRETRUCK_407_REAR_ACCESS.md)

## Verificación fuera del juego

`tests/waterfx_reset_dx9.cpp` comprobó diez ciclos consecutivos de Reset en un dispositivo DX9 independiente. Verificó la liberación repetida de los objetos volátiles, la conservación de las texturas administradas, la recreación idempotente y la liberación final del dispositivo. El fixture de entrada cubrió un clic nuevo antes del siguiente fotograma, botones y Alt retenidos, y la cancelación de un chorro bloqueado. La prueba en GTA SA y SA-MP queda pendiente.

## Prueba en juego

Con cada comando, equipa la manguera, emite agua y bloquea el flujo. Minimiza, vuelve y comprueba que la boquilla y su pose siguen visibles, el chorro permanece cerrado y el primer clic nuevo lo vuelve a abrir. Repite con el botón izquierdo o Alt retenidos y con ambos modos durante varios ciclos. Desde otro cliente, comprueba que se replica el cierre al minimizar y la siguiente apertura.
