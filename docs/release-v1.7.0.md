# LSFD CAD V1.7.0 · WaterFX

Esta versión permite probar una manguera local con el personaje a pie. Otros jugadores no reciben el efecto. La descarga no consume agua, no causa daño y no interviene en la extinción, las bombas o las líneas del servidor.

## Instalación

1. Cierra el juego y guarda una copia de tu configuración local.
2. Extrae el 7z en la carpeta del juego conservando la jerarquía de `modloader`. Evita instalar dos copias del ASI.
3. Usa GTA SA 1.0 US, SA-MP 0.3.DL-R1, un cargador ASI, Mod Loader y DirectX 9. Conserva el archivo original `anim/anim.img` de tu instalación. El ASI lee la animación CHAINSAW desde el juego.
4. El paquete incluye Engine 11. Para el Truck 11 articulado conserva tu pareja autorizada `firela.dff` y `firela.txd`. Se mantiene el acceso Observador del CAD. No copies credenciales a la carpeta de distribución.

## Controles

| Acción | Control |
| --- | --- |
| Equipar o retirar a pie | `/waterfx` en el chat local |
| Descargar agua | Mantener el botón izquierdo |
| Abrir o cerrar el patrón | Alt + rueda, dos grados por paso completo |
| Volver a Straight Stream | Alt + clic central |
| Ajustar el efecto | Settings → WaterFX Studio |

El comando se registra en la tabla de comandos del cliente DL-R1 si el nombre está libre. Si otro complemento ocupa el nombre, WaterFX no lo sustituye. La descarga se suspende con el chat, los diálogos o las interfaces con control del cursor. Al morir, cambiar de personaje, entrar en un vehículo o desconectarte se retira el accesorio.

Studio permite ajustar la apertura total de 2° a 82°. Las referencias son Straight Stream (2°), Narrow Fog (17°), Medium Fog (41°) y Wide Fog (82°). La mezcla continua conserva los ajustes artísticos de velocidad, densidad, tamaño, núcleo, opacidad, turbulencia, gravedad, fragmentación, niebla, salpicaduras y distancia. Low, Medium, High y Ultra fijan inicialmente 1024, 2048, 4096 y 8192 partículas. Cada perfil ajusta además el detalle del núcleo, el nivel de los atlas y el muestreo de colisiones. Usa **Save JSON** para guardar `LSFD_CAD/waterfx.json` en una instalación con permiso de escritura. **Restore defaults** restaura High. Guarda después para hacerlo persistente.

## Implementación y verificación

La geometría usa escala unitaria, pivote HAnim 24 y el marcador de salida local (0,240958 / 0,079163 / 0,154791). El eje es (0,758804 / 0,554857 / 0,341101). La malla contiene 2734 vértices y 2277 triángulos. La conversión para el pase DX9 agrupa las caras por los cuatro materiales y conserva UV, normales y píxeles. No requiere un ID de modelo ni reemplaza un arma. La parte de línea incluida en el modelo acompaña al pitón como geometría rígida.

GTA Scout identificó `chainsaw.ifp` en el IMG local. El bloque `csaw_part` tiene 15 pistas de rotación, sin pistas de piernas. Se inspeccionaron cinco poses en Blender con la skin 277. Los extremos del ciclo coinciden. La asociación parcial local utiliza el sistema de [animación de GTA SA](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/CAnimManager.cpp) con fundidos de entrada y salida.

Las partículas nacen en espacio de mundo y conservan su velocidad al girar la mano. El módulo usa un paso de 1/120 s, un búfer dinámico y una muestra central más 1 a 4 rayos de sectores por pase. Las salpicaduras aproximan superficies mediante planos de contacto. Pueden perderse objetos finos o móviles entre muestras. La profundidad se comprueba contra la escena.

Pruebas automatizadas fuera del juego en x86 con `tests/waterfx.cpp` y los recursos de la entrega. Se comprobaron la curva de parámetros, el giro de 90°, los límites del pool, el impacto, la caducidad, la restauración de estados y cuatro Reset. Los cuatro perfiles produjeron cero píxeles visibles tras una barrera de profundidad y dibujaron con profundidad libre.

**Pendiente de prueba en juego.** Comprobar el agarre de ambas manos con distintas skins, el bucle al caminar y correr, el chat y los controles, el comportamiento al salir del vehículo, las paredes, el cambio de dispositivo y el coste de Ultra en equipos x86. Esta versión se preparó sin abrir GTA ni SA-MP.

## Recursos para compilación

Se pueden reutilizar los 16 archivos de `LSFD_CAD/Resources/WaterFX` de esta release con el parámetro `-WaterAssets` de `scripts/package-modloader.ps1`. El empaquetador valida cada SHA-256. Para convertir desde las fuentes autorizadas usa `python scripts/waterfx_assets.py <WaterFX> <GTA-Scout> <DragonFF> <salida>` con Node, Python, NumPy y Pillow. Los once DDS proceden directamente del maestro. Las fuentes originales y la escena de ajuste con contenido del juego no se distribuyen en el snapshot.
