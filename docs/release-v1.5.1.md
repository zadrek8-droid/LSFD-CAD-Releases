# LSFD CAD V1.5.1

La corrección fija al chasis delantero las cortinas y sus molduras inferiores a ambos lados del tractor del Firetruck LA 544. En el modelo V1.5 esas caras estaban agrupadas en `lights_rear` bajo `tiller_body`. La inspección en Blender y DragonFF identificó tres lotes de material exclusivos de las cortinas delanteras. El DFF corregido conserva la transformación de reposo de los lotes y mantiene las luces y los compartimentos del remolque en su jerarquía.

Extrae la distribución con el juego cerrado. El paquete público incluye el ASI Release x86 y los recursos autorizados. Para recibir la corrección visual, instala además un Truck 11 actualizado desde una copia autorizada. Si ya tienes el modelo V1.5 autorizado, ejecuta Blender en segundo plano con `--python scripts/vehicle/apparatus/fix_tractor_shutters_544.py -- <carpeta V1.5> <carpeta de salida>`. Conserva un respaldo e instala el `firela.dff` de salida con el mismo `firela.txd`. La fuente `ladder.blend` se guarda en reposo y se conserva fuera de Mod Loader.

Se inspeccionaron las poses −31,5°, 0° y +31,5° en Blender. DragonFF verificó las 488 caras del tractor y las 5.314 caras que permanecen en el atomic de origen, con vértices, normales, UV y datos de colisión conservados. La corrección se validó fuera del juego. [Derechos de redistribución](REDISTRIBUTION.md)
