# LSFD CAD V1.10.3 · Visibilidad al salir del Firetruck 407

Extrae la carpeta `modloader` del 7z con el juego cerrado. El parche funciona en el perfil verificado de GTA SA 1.0 US x86 y SA-MP 0.3.DL-R1. Se instala automáticamente en el cliente que se baja del vehículo. Los observadores reciben la sincronización habitual de SA-MP.

## Transición a pie

El desensamblado de `gta_sa.exe` muestra que `CTaskSimpleCarSetPedOut::ProcessPed` en `0x647D10` desactiva `bInVehicle`, libera la plaza por la ruta de conductor o pasajero y pone al peatón en el estado 1. El cambio de capacidad del 407 y los hooks de diagnóstico existentes no escriben la visibilidad del CPed ni la sincronización de SA-MP.

En el `samp.dll` DL-R1 verificado, `CLocalPlayer::Process` pasa a la rama a pie en RVA `0x791A`. El filtro en `0x41C0` solo compara los controles con el último estado a pie. Un personaje que sale sin cambiar esos controles puede esperar la cadencia normal, compartida con el estado vehicular. Incluso cuando se alcanza `SendOnfootData` en `0x4DB0`, el cliente todavía puede omitir un estado a pie idéntico durante 500 ms. Las dos condiciones permiten retrasar el cambio que recibe el observador. La inspección estática confirma esa ventana. Hace falta una prueba con dos clientes para establecer si explica todo el tiempo de invisibilidad observado.

Para el conductor y los tres índices de pasajero válidos del 407, `Firetruck407Fix` arma la transición al completar la tarea de salida del peatón local, tras verificar la liberación de la plaza y la bandera de salida. Solo la llamada original del comparador a pie consume la transición, para el mismo jugador, peatón y sesión. Se invalida una vez la antigüedad de la comparación anterior y se concede el primer envío en la rama a pie. SA-MP construye, actualiza y transmite OnFootSync mediante su código habitual. El parche no cambia paquetes, posición, visibilidad, animaciones ni índices de asiento.

Los hooks se instalan únicamente si sus firmas y las instrucciones dependientes coinciden en memoria. `FIRETRUCK_407_FIX` registra la salida y la activación individual del cambio a pie. Si la instrucción no está disponible, conserva el flujo original.

## Verificación

Se cotejaron las firmas con los ejecutables locales mediante el desensamblador x86. El binario GTA tiene timestamp PE `427101CA`. DL-R1 tiene timestamp `5A6A3130`. Pasaron los fixtures x86 de plazas, elegibilidad de la transición, caducidad y aritmética del temporizador. No se ejecutaron GTA ni SA-MP.

La prueba pendiente en juego es salir sin mover los controles desde cada plaza del 407, con un segundo cliente que observe la transición. Conviene repetir con un cliente observador sin el ASI. Si se reproduce la invisibilidad, conserva las líneas `FIRETRUCK_407_FIX` y el asiento utilizado.

- Disposición de `CLocalPlayer` y funciones de sincronización DL-R1. [SAMP-API](https://github.com/BlastHackNet/SAMP-API/tree/multiver)
- Investigación previa de la capacidad y la salida del 407. [V1.10.0](release-v1.10.0.md)
