# Apparatus

`client/apparatus/runtime.h` integra paneles y estados. `picking.h` resuelve selección sobre la vista y `panel_407.h` compone sus capas. `frames.inc` y `label_projection_407.inc` describen fotogramas y posiciones. El perfil `firetruck-407.json` describe el aparato Firetruck y el contenido Guide ofrece manual, diagramas y entrenamiento.

`server/src/apparatus.js` administra unidades, vínculos de vehículo y streams de sesión. El modelo de práctica se asocia a la conexión. El panel de bomba interactivo corresponde al Firetruck 407. El Tiller Truck usa un [panel local de aeroescala](release-v1.1.0.md), sin mensajes de aparato hacia MFC.
