# Sistema CAD

`client/cad/panel.h` presenta incidentes y unidades. `operations.h` organiza las acciones del cliente, `local.h` su estado y `dispatch_radio.h` su relación con avisos de radio. El backend usa catálogos de tipos, estados, plantillas y run cards.

| Operaciones | Datos principales |
| --- | --- |
| `create`, `edit` | Tipo, prioridad, dirección, área, punto opcional y notas. Alta admite unidades. |
| `assign`, `remark` | ID de incidente y unidades o notas, según operación. |
| `close`, `cancel` | ID y notas. El cierre admite estados de liberación por unidad. |
| `status`, `unit`, `person` | Estado, registro de unidad y personal. |

`domain.js` mantiene los esquemas exactos y el servidor aplica rol y revisión. Una llamada creada sin unidades queda pendiente. El mapa y los terminales reflejan las revisiones recibidas.
