# LSFD CAD V1.10.6 · Reemplazo remoto de /manguera

Instala la carpeta `modloader` del 7z con GTA SA cerrado. En los clientes con el ASI, `/manguera` usa la misma boquilla, pose, dirección, patrones, partículas y audio posicional que `/waterfx`. Los cambios de flujo y el desequipamiento viajan por el mismo canal WaterFX. Los clientes sin ASI siguen viendo los objetos que les envía el gamemode.

## Causa y corrección

El receptor anterior podía descartar la boquilla WaterFX cuando la búsqueda del accesorio original devolvía varios candidatos de mano. La nueva ruta dibuja ambos modos con el mismo renderizador. La identificación del accesorio original se usa únicamente para decidir qué objeto omitir en el render local.

El código Pawn de SARP consultado, en `lsfd_pump_hose.inc` (`Hose_Jet`) y el catálogo de modelos `artconfig.txt`, confirma que los siete chorros del gamemode se montan como accesorios separados en la mano derecha y se registran sobre el modelo GTA 19840. El receptor comprueba el jugador, la ranura y la instancia del accesorio antes de ocultar la boquilla o un chorro identificado. La identificación ambigua conserva el objeto original. Al desequipar o salir de streaming se liberan la pose, las partículas y los datos de reemplazo. Los objetos del servidor y el tendido de la línea siguen su ciclo original.

## Verificación

El fixture x86 comprueba ambos comandos con los mismos mensajes de equipar, abrir, orientar, cerrar y desequipar. Cubre la selección de la boquilla, el chorro montado en la mano, la ambigüedad y la limpieza del receptor. La prueba de WebSocket contra MFC comprueba ambos modos con dos clientes Observador y un snapshot al incorporarse tarde. Se conserva el despliegue de MFC.

Para la prueba en juego, usa `/manguera` desde un cliente con ASI y observa desde otro que también lo tenga. Comprueba el cambio de patrón y dirección, la apertura, el cierre y la retirada, incluidos un stream-out y un nuevo equipamiento. Repite con un observador sin ASI para comprobar el comportamiento original. GTA SA y SA-MP quedaron cerrados durante la verificación.
