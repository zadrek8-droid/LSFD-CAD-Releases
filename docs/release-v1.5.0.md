# LSFD CAD V1.5

Con el juego cerrado, extrae `LSFD-CAD-V1.5.7z` en la carpeta de GTA San Andreas. El ASI Release x86 queda en `modloader/LSFD CAD/LSFD_CAD.asi`. Conserva tu configuración personal y habilita una sola pareja `firela.dff` y `firela.txd` para el slot 544. La descarga pública requiere que instales aparte el Truck 11 compatible desde una copia autorizada. El DFF requiere que la aeroescala, los apoyos y las ruedas visibles traseras dependan de `tiller_kingpin`. Consulta la preparación y compatibilidad del modelo. [Documentación técnica](ARTICULATED_DRIVING.md)

Para actualizar una copia autorizada de la revisión V1.3, ejecuta con Blender en segundo plano `articulate_544.py` y después `split_rear_lamps_544.py` desde `scripts/vehicle/apparatus`. Cada script recibe por separado la carpeta fuente y la de salida tras `--`. Usa la salida del primero como fuente del segundo. Copia el DFF y el TXD finales a `modloader/LSFD Truck 11`. Conserva el BLEND y el respaldo fuera de Mod Loader.

En el asiento del conductor, detén el Firetruck LA y recoge la aeroescala y los apoyos. En configuración, abre **Interactive Apparatus Systems** y selecciona **Conducción articulada** o **Articulated Driving**. El modo inicial es **STANDARD MODE**. **ARTICULATED MODE** usa la trayectoria del tractor tanto hacia delante como en reversa, conserva el ángulo al detenerse y congela la articulación al operar los mecanismos.

El nuevo MFC retransmite la pose a otros clientes V1.5. El modelo, la física y la colisión siguen perteneciendo a un único vehículo del juego. La validación se hizo fuera de GTA SA y SA-MP.
