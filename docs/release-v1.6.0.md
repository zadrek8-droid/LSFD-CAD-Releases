# LSFD CAD 1.6.0

IRI 2.0 añade clasificación semántica opcional para el sistema de radio. El ASI utiliza el reconocedor C++ cuando MFC no ofrece una clasificación utilizable. El procesamiento en la nube viene desactivado en la configuración de ejemplo y admite una prueba sintética desde la interfaz.

## Instalación

1. Cierra GTA SA y SA-MP. Guarda tu configuración y credenciales locales fuera de la carpeta del mod.
2. Extrae el archivo 7z y copia su carpeta `modloader` al directorio de GTA SA.
3. Conserva el pase individual de MFC en `%LOCALAPPDATA%\LSFD CAD\member-pass.txt` si ya lo tienes. Una instalación limpia se conecta como Observador.
4. Consulta el panel de configuración de IRI desde el CAD para ver el modo activo. La configuración del proveedor corresponde al administrador de MFC. [Guía de IRI](IRI_SYSTEM.md)

La distribución pública incluye el Engine 11 aprobado. Para usar el Truck 11 articulado, conserva la pareja DFF/TXD de una instalación autorizada y compatible. [Preparación del Truck 11](release-v1.5.1.md)

Las verificaciones de esta entrega se ejecutaron fuera de GTA SA. En el corpus sintético, Decision 2 obtuvo 95,3 % de precisión por intención, 287 ms de media y 417 ms en el percentil 95. [Método y resultados completos](IRI_SYSTEM.md#evaluación-automatizada-de-160)
