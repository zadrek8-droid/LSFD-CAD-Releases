# Cliente ASI

`client/main.cpp` compila un módulo x86 y coordina los hooks de Direct3D 9, el contexto ImGui y los módulos incluidos como headers. El contexto gráfico pertenece al proceso de GTA. `client/input/input.h` arbitra el foco, `client/cad/panel.h` contiene la interfaz de despacho y `client/network/network.h` gestiona el transporte. `client/network/api_manager.h` centraliza solicitudes y respuestas, y `client/input/queue.h` permite transferir trabajo hacia el hilo de interfaz. Los directorios `mdt`, `radio`, `gps` y `apparatus` consumen los recursos del ASI y los estados que les corresponden.

El archivo `version.h` define la etiqueta visible y la versión del recurso PE. Para reproducir la compilación sigue [Build Guide](BUILD_GUIDE.md).
