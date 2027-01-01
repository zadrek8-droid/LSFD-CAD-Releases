# LSFD CAD V1.7.1

WaterFX usa las matrices de c?mara de RenderWare en su pase de mundo y fija la m?scara de escritura de color antes de dibujar. El dispositivo recupera sus estados al acabar. La descarga depende del control y del emisor de la mano. La animaci?n parcial conserva su propio ciclo de carga.

Los DDS, el modelo y las texturas son los de V1.7.0. El programa dibuja la conversi?n autorizada `nozzle.wfx` de DFF/TXD mediante la tuber?a fija de DirectX 9.

Activa **Settings ? WaterFX Studio ? Visibility diagnostics** para inspeccionar la salida, su direcci?n, el n?cleo y las capas. Desactiva **Opaque particles** para ver cada capa con su material habitual. El panel muestra el pase, los recursos, la animaci?n, la descarga y los contadores. Las transiciones se registran en `LSFD_CAD.log`. El modo arranca desactivado.

La prueba externa reproduce una m?scara de escritura heredada que ocultaba todo el dibujo, verifica que el pase genere p?xeles visibles y comprueba la restauraci?n de esa m?scara. Est?n pendientes la reproducci?n del fallo original y la confirmaci?n de la visibilidad en GTA SA.

Consulta [instalaci?n y controles](release-v1.7.0.md). El paquete requiere GTA SA 1.0 US, SA-MP 0.3.DL-R1, un cargador ASI y Mod Loader.
