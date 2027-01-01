# LSFD CAD

**Despacho, comunicaciones y simulación de aparatos para GTA San Andreas.**

[Descargar LSFD CAD](https://github.com/zadrek8-droid/LSFD-CAD-Releases/releases/latest) · [Documentación técnica](docs/INDEX.md) · [Compilación](docs/BUILD_GUIDE.md) · [Changelog](CHANGELOG.md)

![Guía interactiva de la bomba en LSFD CAD V1.0.5](docs/images/pump-hydraulic.png)

*Captura existente de la guía interactiva. Los valores mostrados pertenecen a la simulación.*

## Funciones disponibles

- [WaterFX Studio · V1.7.0](docs/release-v1.7.0.md). Usa `/waterfx` a pie, mantén el botón izquierdo para lanzar agua y regula la apertura con Alt y la rueda.

- CAD con despacho de incidentes, organización de unidades y sincronización vía MFC.
- MDC y MDT con incidentes, ACK, estados y navegación GPS.
- Radio con canales, reproducción de fragmentos, reconocimiento local e integración opcional con IRI.
- Paneles del Firetruck 407, simulación hidráulica, guía técnica y ejercicios.

El MDT depende de los perfiles de vehículo compatibles. EMER emite un tono de error en esta versión. El Tiller Truck incorpora [retorno autom?tico y minimizaci?n del panel](docs/release-v1.2.1.md).

## Instalación y controles

1. Usa GTA San Andreas para Windows, ASI Loader y Mod Loader con `std.asi`. La integración de entrada documentada corresponde a SA-MP DL-R1.
2. Extrae `modloader` en la raíz del juego y desactiva cualquier instalación duplicada del ASI.
3. Conserva tu `config.ini` y el pase autorizado del departamento. Para una instalación limpia coloca el pase de miembro en `modloader/LSFD CAD/LSFD_CAD`.

| Control | Acción |
| --- | --- |
| Ctrl+O | Alterna la captura del CAD y libera la entrada al cerrar. |
| F9 en el MDT | Modo nocturno. |
| Controles inferiores del MDT | Incidentes, navegación de interfaz, alimentación y brillo. |

## Código y arquitectura

El ASI C++ x86 se ejecuta en GTA y se conecta a MFC mediante WebSocket. MFC valida solicitudes, conserva el estado operativo en SQLite y difunde los cambios a los clientes. El servidor usa Node.js 24. Para compilar el cliente usa LLVM MinGW, ImGui, MinHook y nlohmann/json. [Arquitectura](docs/ARCHITECTURE.md) · [Guía de compilación](docs/BUILD_GUIDE.md)

## Créditos y derechos

ImGui, MinHook y nlohmann/json son dependencias externas. Los avisos de Inter y Share Tech Mono acompañan sus fuentes SIL OFL. Las referencias a ModelExtras conservan el [aviso MIT de Grinch_](docs/licenses/ModelExtras.txt). IRI 2.0 admite Gemini Decisions desde MFC y reconocimiento local desde el ASI. [Documentación de IRI](docs/IRI_SYSTEM.md)

La autorización documentada de los vehículos se limita al Engine 11 en la distribución aprobada. El snapshot conserva los avisos de terceros y el proyecto carece de una licencia general declarada en esta entrega. Consulta el [inventario de derechos](docs/REDISTRIBUTION.md) antes de reutilizar o redistribuir material.
