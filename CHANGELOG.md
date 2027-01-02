## LSFD CAD V1.10.7

- Evita recargar los atlas de WaterFX en cada equipamiento. Lee los archivos en segundo plano, reparte la carga DX9 y omite los pases de agua cuando el flujo está cerrado y ya no quedan partículas. [Notas](docs/release-v1.10.7.md).

## LSFD CAD V1.10.6

- Usa el mismo render remoto para `/waterfx` y `/manguera`. Oculta en cada receptor con ASI el pitón y los chorros de mano identificados del gamemode. [Notas](docs/release-v1.10.6.md).

## LSFD CAD V1.10.5

- Recupera el chorro de WaterFX al volver a GTA SA en `/waterfx` y `/manguera`. Conserva la manguera equipada y requiere un clic nuevo después de recuperar el foco. [Notas](docs/release-v1.10.5.md).
- Corrige el anclaje de las animaciones traseras del Firetruck 407 con el dummy `ped_backseat`. [Verificación del modelo](docs/FIRETRUCK_407_REAR_ACCESS.md).

## LSFD CAD V1.10.4

- WaterFX entra autom?ticamente en la sala de MFC sin esperar la capacidad espec?fica. Verifica en producci?n la entrega y los snapshots de /manguera y /waterfx. [Notas](docs/release-v1.10.4.md).

## LSFD CAD V1.10.3

- Prioriza el primer OnFootSync nativo despu?s de salir del Firetruck 407 desde el asiento del conductor o de pasajero. A?ade diagn?stico de la transici?n. [Notas](docs/release-v1.10.3.md).

## LSFD CAD V1.10.1

- Unifica la sincronizaci?n de WaterFX manual y del gamemode. Conserva la sesi?n al recrearse la manguera y publica desde el equipamiento confirmado.
- Carga los recursos de WaterFX desde el ASI mediante rutas Unicode y registra los diagn?sticos de sala y de recursos por separado. [Notas](docs/release-v1.10.1.md).

## LSFD CAD V1.10.0

- Habilita tres plazas de pasajero para el Firetruck 407 de cuatro puertas y registra las transiciones de salida para investigar el crash. Validaci?n ingame pendiente. [Notas](docs/release-v1.10.0.md).

## LSFD CAD V1.9.0

- Sincronización de WaterFX por MFC para los modos independiente e integrado, con snapshot y secuencias por sesión.
- Postura persistente compartida, efectos remotos con calidad local y audio posicional por boquilla. [Notas](docs/release-v1.9.0.md).

## LSFD CAD V1.8.1

- Agrupa recreaciones de la misma manguera y registra cinco segundos de diagnóstico por comando. [Notas](docs/release-v1.8.1.md).

## LSFD CAD V1.8.0

- WaterFX detecta automáticamente la manguera vinculada mediante /manguera y sustituye su render local cuando identifica un candidato único. [Notas](docs/release-v1.8.0.md).

## LSFD CAD V1.7.9

- WaterFX incorpora audio de emisi?n en bucle, volumen persistente y posicionamiento est?reo desde la boquilla. [Notas](docs/release-v1.7.9.md).

## LSFD CAD V1.7.8

- A?ade bloqueo de caudal configurable y recupera el renderizado y la entrada de WaterFX tras minimizar o restablecer DirectX 9. [Notas](docs/release-v1.7.8.md).

## LSFD CAD V1.7.7

- WaterFX guarda el perfil local con reemplazo at?mico, incorpora el nuevo montaje predeterminado y recupera la carga gr?fica tras fallos temporales. [Notas](docs/release-v1.7.7.md).

## LSFD CAD V1.7.6

- Alt izquierdo y raton orientan el chorro. El HUD aparece durante los ajustes de patron. [Notas](docs/release-v1.7.6.md).

## LSFD CAD V1.7.5

- Attachment Settings incorpora ajustes en vivo, campos numericos y escala uniforme. [Notas](docs/release-v1.7.5.md).

## LSFD CAD V1.7.4

- WaterFX añade apertura gradual, filamentos, fragmentación en vuelo, rebotes y regulación continua del alcance. El HUD de diagnóstico permite comprobar el emisor y los envíos DX9.
- El montaje conserva nueve valores locales. El editor nativo requiere una ranura de SA-MP y queda deshabilitado para el clump local. [Instalación, controles y verificaciones](docs/release-v1.7.4.md).

## LSFD CAD V1.7.3

- Conserva la pose parcial de la manguera a tiempo fijo y a?ade diagn?stico de asociaciones y movimiento. [Notas de versi?n](docs/release-v1.7.3.md).

## LSFD CAD V1.7.2

- Carga nativa del pit?n y acoplamiento tras el dibujo del personaje. A?ade cuatro pruebas y ajuste local de la transformaci?n. [Notas de versi?n](docs/release-v1.7.2.md).

## LSFD CAD V1.7.1

- Corrige estados de dibujo y matrices de WaterFX. Studio incorpora controles de diagn?stico. [Notas de versi?n](docs/release-v1.7.1.md).

## LSFD CAD V1.7.0

- Añade el comando local `/waterfx`, el pitón acoplado a la mano derecha y la animación parcial en bucle `CHAINSAW:csaw_part`.
- Incorpora el chorro procedural en DirectX 9 con agua en coordenadas de mundo, fragmentación, niebla e impactos visuales.
- WaterFX Studio guarda ajustes JSON y ofrece cuatro niveles de calidad. El HUD indica la apertura y el estado de la descarga.
- [Instalación, controles y pruebas pendientes](docs/release-v1.7.0.md).

## LSFD CAD V1.6.0

- Integra Gemini Decisions en MFC con clasificación de varias intenciones, correlación global, caché y límites de cuota y tiempo.
- Mantiene el reconocedor C++ como respaldo y utiliza el catálogo de clips, unidades y canales de la radio.
- Añade diagnóstico de IRI y muestras sintéticas de prueba al panel del CAD. [Instalación y configuración](docs/release-v1.6.0.md)

## LSFD CAD V1.5.1

- Fija al chasis delantero las cortinas de los compartimentos del tractor del Firetruck LA. Las cortinas del remolque siguen al pivote. [Instalación y verificación](docs/release-v1.5.1.md)

## LSFD CAD V1.5

- Añade conducción articulada visual al Firetruck LA 544, con modo estándar inicial y selector por vehículo.
- Sincroniza el ángulo y modo mediante MFC y conserva el estado al detenerse y al desplegar los mecanismos.
- Adapta la jerarquía del Truck 11 y los puntos E y R para acompañar al remolque. [Instalación y compatibilidad](docs/release-v1.5.0.md)

## LSFD CAD V1.4.3

- E y R solicitan automáticamente la misma concesión exclusiva del Tiller por sesión pública de MFC.
- MFC confirma la concesión, la renovación y la liberación. El ASI muestra los rechazos y reintenta tras una espera acotada.
- Las operaciones de Dispatcher conservan sus permisos y su PIN. [Instalación y verificación](docs/release-v1.4.3.md)

## LSFD CAD V1.4.2

- Conexión automática a MFC como Observador desde una instalación limpia.
- Los observadores reciben la pose de Apparatus Sync con permisos de solo lectura y un estado inicial sin datos operativos.
- Los accesos existentes conservan la autorización de miembro y el PIN de Dispatcher. API Diagnostics muestra el rol de acceso público. [Instalación y diagnóstico](docs/release-v1.4.2.md)

## LSFD CAD V1.4.1

- Instalación pública con pase individual en LocalAppData y recarga manual con **Connect** al renovar.
- Los rechazos HTTP 401/403 detienen la reconexión automática. API Diagnostics reúne los estados de acceso, transporte y protocolo con el resumen sanitizado.
- Registro local automático desde la carga del ASI, con carpeta alternativa, rotación y límite de 5 MB.
- Diagnóstico de DNS, TCP, TLS, HTTP, autenticación y WebSocket, con códigos reales y sin credenciales.
- Sección API Diagnostics para localizar el log y copiar un resumen. [Localización e interpretación](docs/release-v1.4.1.md).

## LSFD CAD V1.4

- Sincronización del Tiller 544 por el WebSocket autenticado de MFC.
- Concesión exclusiva para E y R, estado inicial para observadores e interpolación del movimiento.
- La V1.3.1 se conserva como referencia estable. [Instalación y protocolo](docs/release-v1.4.md).

## LSFD CAD V1.3.1

- Corrección del acceso con R y del cálculo de la zona lateral con la matriz de RenderWare.
- Los Firela anteriores conservan la aeroescala. El diagnóstico opcional distingue un DFF antiguo de un bloqueo operativo.
- Verificación del rig en cinco poses. [Causa, instalación y diagnóstico](docs/release-v1.3.1.md).

## LSFD CAD V1.3

- Estabilizadores locales del Tiller 544 con despliegue y retracción por R, pausa al soltar y progreso físico en el HUD.
- Bloqueo de los mandos de la aeroescala hasta el despliegue completo y de la retracción hasta el regreso a reposo.
- Nuevo rig y tres vistas de Blender. [Uso, geometría y verificaciones](docs/release-v1.3.md).

## LSFD CAD V1.2.1

- Retorno gradual de la extensi?n, el giro y la elevaci?n mediante doble clic, con secuencia de retracci?n y alineaci?n.
- Minimizaci?n y restauraci?n del panel con E, conservando la sesi?n y usando la c?mara normal del juego.

## LSFD CAD V1.2

- Aeroescala local del Tiller con giro, elevación y extensión telescópica proporcional.
- Pantalla Pierce con longitud, extensión, ángulos, velocidad, parada y dirección de movimiento.
- Punto de operación ligado a la plataforma y poses independientes por vehículo.

## LSFD CAD V1.1.3

- Emergency Hydraulic Power y los tres selectores de Nozzle Control usan dos posiciones de palanca retenidas.
- Los tres joysticks se arrastran en dos ejes con l?mite circular. Conservan su posici?n por veh?culo y se centran manualmente o con doble clic.
- La pantalla Pierce muestra los valores y estados de los mandos en cinco p?ginas. [Controles, renders y verificaciones](docs/release-v1.1.3.md).

## LSFD CAD V1.1.2

- Fondo negro o entorno visible con la opacidad de `[Apparatus]`, transiciones suaves y ajuste desde la consola.
- Atlas original Modern Silver de 1024 ? 1024, capas fijas y m?viles separadas, y 65 poses por joystick.
- Interruptores de palanca con posiciones mantenidas o moment?neas seg?n el mando. [Controles, recursos y verificaciones](docs/release-v1.1.2.md).

## LSFD CAD V1.1.1

- Corrige el acceso al panel en el Firela original de Apparatus base y agrega un diagnostico local opcional. [Detalles y mediciones](docs/release-v1.1.1.md).

## LSFD CAD V1.1

- Panel local de aeroescala para el Tiller Truck en el slot 544, con punto de acceso medido en la plataforma giratoria.
- Consola original renderizada en Blender, movimientos de mando, tooltips, zoom y desplazamiento. Pantalla Pierce con cinco p?ginas de simulaci?n y mandos locales.
- [Instalación y verificaciones de V1.1](docs/release-v1.1.0.md).

## LSFD CAD V1.0.5.7 · Estable

- El lector de autorización local admite BOM UTF-8 y espacios exteriores. El gate de release exige HTTP 101, sesión autenticada y snapshot inicial en dos conexiones con el ASI del 7z.
- V1.0.5.6 separó `config.defaults.ini` de `config.ini` personal para conservar la autorización durante una actualización.
- V1.0.5.5 restauró las inscripciones fijas del TXD y calibró las once graduaciones de cada manómetro. V1.0.5.4 recuperó la tinta original de los mandos.
- V1.0.5.3 corrigió la captura de la tecla T en la entrada de SA-MP DL-R1. V1.0.5.2 limitó los modelos públicos al Engine 11 autorizado, añadió comprobaciones de recursos y comparó el inventario del 7z con la distribución.
- La entrega de mantenimiento publica el snapshot revisado, conserva el binario estable y añade la documentación técnica y el proceso de exportación.

## LSFD CAD V1.0.5

- Manual visual con 75 fichas, vocabulario de los dos paneles y renders Blender reutilizados.
- Estado de MFC, diagramas conceptuales y gr?ficas de hasta 60 segundos en memoria.
- Trece m?dulos de pr?ctica aislada con objetivos verificados y progreso local.

## LSFD CAD V1.0.4

- Renders del Firetruck 407 con iluminaci?n neutra y materiales originales.
- Recorridos de mando con m?s poses y lentes de nivel independientes en el DFF y el CAD.
- Tutorial hidr?ulico con lecturas de MFC y gu?a de la bomba en espa?ol.

## LSFD CAD V1.0.3

- Paneles ortogr?ficos del Firetruck 407 renderizados en Blender, con regiones de alta resoluci?n y capas m?viles vinculadas al estado hidr?ulico de MFC.
- Compilaci?n Release x86 y flujo independiente para publicar compilados en GitHub Releases tras revisar los derechos de redistribuci?n y las credenciales.

## LSFD CAD V0.9.2 ? MDC & Radio Hotfix

- El MDC calcula el ?rea ?til desde el cursor real y omite el mapa interactivo cuando no cabe. Las teclas f?sicas y la pantalla procesan cada pulsaci?n por separado y las p?ginas cambian en l?mites seguros del frame.
- Mantener \`<\` abre la radio con cursor. Soltarla inicia la salida, libera la entrada del juego y descarta la activaci?n automática anterior. Una comunicaci?n nueva reactiva la vista semidesplegada durante 30 segundos.
- Pruebas fuera del juego con Dear ImGui, DirectX9 y la l?gica de activaci?n de radio.

## LSFD CAD V0.8.1 / MFC 0.8.1

## V0.9.1 ? Intelligent Radio & MDT Overhaul

- Terminal de despacho compacta con INC, MESSAGES, MAP, STATUS, FORMS y UTILS.
- Controles f?sicos inferiores, brillo persistente y compensaci?n del material MDT del Engine 11.
- ACK autenticado, direcci?n sin n?mero de propiedad y destino GPS manual.
- Int?rprete IRI servidor, secuencias de clips existentes y fallback local.
- Compose para Qwen2.5-1.5B-Instruct Q4_K_M mediante llama.cpp b6201.

## V0.9 ? Interactive Mobile Data Terminal

- Added the Engine 11 in-cab MDT, passenger-only local command, vehicle-anchored camera, RenderWare screen and physical key interaction.
- Added local road guidance and shared CAD map and incident state on the MDT.
- Added unit-scoped MDT status requests in MFC V0.8.2.
- Reorganized client sources by subsystem and packaged the MDT profile and original sound bank with Mod Loader.

## V0.8.1 ? Input capture and Mod Loader

- Centralized Win32 and GTA input capture for Ctrl+O and the portable radio.
- Added the Mod Loader packaging script and standalone input regression test.

- Recupera las posiciones oculta, intermedia y desplegada del Motorola APX 8000, con transiciones de 320 ms y captura del puntero durante el uso de los mandos.
- Muestra la radio en posicion intermedia al recibir trafico del canal sintonizado. La inactividad de 30 segundos oculta el HUD y conserva el audio.
- Aplica partes de radio inequivocos sobre los ocho estados existentes mediante MFC desde clientes CAD autenticados. MFC publica y persiste los cambios y suprime duplicados.
- Cerrar o cancelar un incidente libera las asignaciones y conserva el ultimo estado de la unidad por defecto.

## LSFD CAD V0.8 / MFC 0.8.0

- Motorola oculto al iniciar. Mantener la tecla de acceso muestra el cursor y soltarla inicia la espera de cinco segundos.
- Audio local con reintento de inicializacion, cola limitada, prioridad de urgencias y reduccion del ambiente durante voces y alertas.
- Telemetria autenticada por WebSocket con codigos predefinidos y lotes de contadores. Retencion de siete dias hasta 10.000 filas.
- GSW como incidente EMS por /r2. Entrada simplificada de direccion, selector de areas y despacho de una sola linea.
- Liberacion consistente de asignaciones y migracion SQLite 003.
- Reconocimiento local de estados. La automatizacion compartida queda pendiente de identificar de forma verificable al emisor de radio.

# Historial de cambios

## Cliente V0.7.1

- Unifica la version del cliente en la interfaz, registros y metadatos del ASI.

## En desarrollo

- Conexi?n automática a MFC desde el paquete privado LSFD con pase firmado de miembro. El PIN Dispatcher sigue siendo independiente.
- MFC 0.5.4 valida el pase firmado adem?s del acceso previo y conserva el protocolo CAD 1.

- Base V0.7 con diagn?stico SARP de solo lectura desde MFC y acceso limitado a Dispatcher.
- Versi?n del servidor visible en health y en la sesi?n CAD, con pruebas de sincronizaci?n y persistencia aisladas.
- Sincronizado el c?digo del ASI con las mejoras locales de radio V0.6 ya presentes en el cliente.

- MFC de producci?n como conexi?n CAD predeterminada y perfil independiente para desarrollo.
- Gestor HTTP WinHTTP con cola, l?mites, cancelaci?n, diagn?sticos y registro de servicios MFC y SARP.
- Validaci?n de salud MFC y pruebas de reconexión WebSocket fuera del juego.

- Documentado el flujo de instalación, compilación y configuración de servidor y cliente.
- Documentado el despliegue del servidor en [Dokploy](docs/DOKPLOY.md).
- Aclarados los requisitos de autenticación para WSS y la gestión local del PIN.
- Las versiones del cliente se publican con etiquetas `client-v*`.
## V1.0.0-rc.1 — Interactive Fire Apparatus Systems

- Integración experimental de Engine y Tiller con controles por proximidad, cámaras y captura del cursor dentro del ASI.
- Sesiones por vehículo DL, simulación a 20 Hz y deltas de MFC a 5 Hz. Se conserva el protocolo CAD 1 para clientes anteriores.
- Mantener E durante 800 ms, pulsar o arrastrar sobre el modelo y salir con ESC. No se requiere asignación MDT adicional. No se modifican las mangueras.
- La actualización requiere validación en SA-MP. Los parámetros son ficticios y sólo sirven para entretenimiento.

## V1.0.1 — Paneles de bombeo 2.5D

- Firetruck 407 con una vista ortográfica por lado, capas móviles y detección en el espacio local del vehículo.
- Indicador de pulsación sostenida y cursor de Windows. ESC cierra la sesión de operación.
- Las dos vistas mantienen una simulación y una autorización de operación en MFC. La operación experimental de la aeroescala queda deshabilitada en el cliente.
