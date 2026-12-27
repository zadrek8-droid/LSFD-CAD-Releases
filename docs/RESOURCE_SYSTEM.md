# Recursos

El ASI localiza su carpeta vía `GetModuleFileNameA`. `LSFD_CAD` contiene la configuración, `lib`, cartografía y `Resources` con audio, MDT y Apparatus. El código fuente incluye los catálogos, guías y configuraciones de ejemplo. Parte de los recursos de ejecución viene del paquete estable o de una instalación autorizada. `package-modloader.ps1` copia estos insumos y `publish-cad-release.ps1` verifica recursos requeridos, inventario del 7z y SHA-256.
