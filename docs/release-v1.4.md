# LSFD CAD V1.4 · Apparatus Sync

La aeroescala y los estabilizadores del Firetruck LA 544 con rig Tiller V1.3.1 comparten pose a través de MFC. Usa E y R como en V1.3.1. MFC concede un único control por vehículo. Si está ocupado, los demás jugadores ven el movimiento y reciben el aviso de control ocupado. La pérdida de sincronización detiene las órdenes y conserva la última pose mostrada hasta recibir un estado válido.

V1.4 usa los mismos DFF, TXD y BLEND que V1.3.1. Usa el Firela local con los frames del rig y una sola sustitución habilitada del 544. La distribución V1.3.1 se conserva como referencia estable. [Corrección y referencia del modelo](release-v1.3.1.md)

El MFC V1.0.3 anuncia la capacidad Apparatus Sync. El cliente V1.4 exige esa capacidad para autorizar el movimiento del Tiller compatible. Los clientes anteriores conservan las operaciones habituales de MFC. El servidor usa la autenticación y el WebSocket existentes. [Protocolo y ciclo de vida](APPARATUS_SYNC.md)

El Release x86, las pruebas de secuencia y las pruebas WebSocket con clientes simulados verifican las concesiones, el orden de mensajes, los dos vehículos independientes, la entrada tardía, las reconexiones y la autenticación. La verificación se realiza fuera del juego.

El Firela y los recursos derivados de la consola requieren permiso de redistribución para una release pública. [Derechos y alcance](REDISTRIBUTION.md)
