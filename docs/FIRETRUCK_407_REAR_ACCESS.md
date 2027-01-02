# Acceso trasero del Firetruck 407

`Apparatus base/engine.blend`, el DFF de origen y la variante Engine 11 de Mod Loader tenían `ped_frontseat` y los cuatro pivotes de puerta. Faltaba `ped_backseat`. Para las puertas traseras, `CCarEnterExit::GetPositionToOpenCarDoor` toma la posición devuelta por `GetBackSeatPosn`, refleja X según el lado y aplica el desplazamiento nativo de la animación. Las bisagras controlan el giro de las puertas. [Implementación de CCarEnterExit](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/CarEnterExit.cpp)

| Índice GTA de pasajero | Puerta nativa | Frame de bisagra |
| --- | --- | --- |
| 0 | 8, delantera derecha | `door_rf_dummy` |
| 1 | 11, trasera izquierda | `door_lr_dummy` |
| 2 | 9, trasera derecha | `door_rr_dummy` |

El conductor usa la puerta 10. La tabla de `Firetruck407Fix` coincide con el flujo convencional. Sus hooks de salida registran la puerta y dejan que la tarea nativa la seleccione. El parche de capacidad y el envío de OnFootSync siguen el flujo documentado para [V1.10.0](release-v1.10.0.md) y [V1.10.3](release-v1.10.3.md).

Se añadió un Empty bajo `firetruk` en `(0.745621, 1.15, 0.519887)`. El vano de ambas puertas traseras abarca aproximadamente Y 0.98–1.87. Se eligió Y 1.15 dentro de la zona de los asientos traseros y se usaron X y Z del asiento delantero como referencia de la cabina. Ambos DFF incorporan el mismo frame. La exportación añade su registro y extensión al Frame List, conservando byte a byte los demás registros, geometrías, atomics, materiales y la colisión. El TXD sigue siendo el de cada variante.

Se reabrió el Blender guardado y se verificaron el nombre, padre y posición. DragonFF leyó ambos DFF con 193 frames y el dummy sin geometría. Estas comprobaciones son estáticas. El cliente necesita el DFF actualizado para usar el nuevo anclaje. La capacidad nativa del ID 407 sigue limitada a un pasajero en clientes sin un parche de capacidad, aunque tengan el DFF corregido. [Implementación de CVehicleModelInfo](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Models/VehicleModelInfo.cpp)
