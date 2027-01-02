# LSFD CAD V1.10.0 · Firetruck 407

Con el juego cerrado, extrae `modloader` en la raíz de GTA San Andreas y conserva una sola copia del ASI. El módulo se activa automáticamente en el perfil verificado de GTA SA 1.0 US x86 con SA-MP 0.3.DL-R1. Utiliza la entrada y salida habituales del juego. El paquete incluye el Engine 11 autorizado.

## Capacidad y tareas nativas

En la copia local de GTA, `CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors` en `0x4C89B0` toma en `0x4C8A15` la misma rama para Firetruck 407 y Journey 508. La rama fija dos puertas y el retorno de un automóvil sin asientos en tándem resta uno. `CVehicle::SetModelIndex` guarda ese resultado en el byte `+0x488`. El array físico tiene ocho punteros desde `+0x464`. La inserción por índice y la búsqueda de pasajeros de un automóvil convencional usan el límite lógico. Las dos plazas traseras quedan fuera de ese límite incluso cuando existen cuatro puertas.

`Firetruck407Fix` devuelve tres cuando la capacidad original es uno, el ID es 407, el tipo es automóvil y la información cargada tiene cuatro puertas. Con otra disposición conserva el retorno original. Requiere PE i386 y firmas verificadas en memoria en ambos módulos. Una firma incompatible impide instalar el hook dependiente. Los hooks de diagnóstico verifican individualmente sus entradas.

| Ocupante | Índice interno de pasajero | Puerta nativa | Asiento SA-MP |
| --- | ---: | ---: | ---: |
| Conductor | Puntero independiente | 10 | 0 |
| Copiloto | 0 | 8 | 1 |
| Trasero izquierdo | 1 | 11 | 2 |
| Trasero derecho | 2 | 9 | 3 |

Se verificaron sobre GTA las tres funciones `__cdecl` de `CCarEnterExit` en `0x64F110`, `0x64F190` y `0x64F1E0`. En el flujo convencional, su correspondencia ya es reversible. La búsqueda de puertas traseras de la tarea de entrada exige más de dos puertas cargadas y conserva los controles nativos de puerta y espacio. La tarea simple de entrada convierte la puerta a índice. La tarea simple de salida llama a `CVehicle::RemovePassenger` y actualiza el estado del peatón. No se sustituyen estas operaciones. El Sentinel 405 sirve como control de cuatro plazas. La tabla consultada de SA-MP Fixes indica una sola plaza de pasajero para Yosemite 554 y Firetruck 407.

En DL-R1, `CVehicle::GetMaxPassengers` (RVA `0xB7E70`) lee el byte `+0x488` del vehículo GTA. La sincronización de pasajeros representa el asiento por separado del estado de disparo. El ASI deja ese dato a SA-MP y no cambia el protocolo. Los clientes que deban representar los asientos traseros necesitan capacidad local coherente. Si el servidor usa el límite de fábrica, puede rechazar los asientos 2 y 3. Por ejemplo, con `FIX_OnPlayerEnterVehicle`, SA-MP Fixes bloquea las actualizaciones del pasajero cuando el asiento supera su tabla por modelo. La configuración efectiva del servidor debe confirmarse en juego.

## Diagnóstico y verificación

La causa confirmada del límite de plazas es la rama especial del 407. Sigue pendiente identificar la instrucción que provoca el crash reportado. Los hooks `CTaskComplexLeaveCar::CreateFirstSubTask`, `CreateNextSubTask` y `CTaskSimpleCarSetPedOut::ProcessPed` permiten observar la salida sin cambiar su resultado. El subsistema `FIRETRUCK_407_FIX` registra capacidad, índice, puerta, liberación de la plaza y estado del peatón. Para excepciones durante esas llamadas registra dirección, módulo, registros x86, marcos EBP disponibles y candidatos a retornos de llamada. El manejador devuelve el control al procesamiento habitual de excepciones. El registro no cubre fallos fuera de esas llamadas.

El análisis estático usó `llvm-objdump` sobre los binarios locales. GTA tenía timestamp PE `427101CA`, entrada `424570` y tamaño de imagen `1177000`. DL-R1 tenía timestamp `5A6A3130`, entrada `FDB60` y tamaño de imagen `2BE000`. El fixture sintético x86 verifica los tres índices, sus inversas, valores fuera de rango y modelos excluidos. Se compiló en Release x86 y no se ejecutaron GTA ni SA-MP.

Para la prueba en juego, ocupa las cuatro plazas simultáneamente con clientes parcheados. Sal y vuelve a entrar desde cada asiento mientras otro cliente observa. Repite con distintas secuencias de salida y con el Sentinel como control. Si aparece el crash, conserva las líneas `FIRETRUCK_407_FIX` de `LSFD_CAD.log`, en especial la etapa, el módulo y la dirección relativa.

## Referencias técnicas

- Estructuras, tareas, límites y mapeo de puertas. [gta-reversed 7beed6d](https://github.com/gta-reversed/gta-reversed/tree/7beed6d), [Plugin-SDK](https://github.com/DK22Pac/plugin-sdk)
- Tabla de plazas y comprobación del asiento en Pawn. [SA-MP Fixes b19c48e](https://github.com/pawn-lang/sa-mp-fixes/blob/b19c48e/fixes.inc)
- Funciones del cliente y estructura de sincronización de DL-R1. [SAMP-API](https://github.com/BlastHackNet/SAMP-API)
- La referencia MTA amplía la ocupación con entidades adjuntas y eventos de su servidor. Se consultó como antecedente de diseño. [MTA-MultiSeat 297705d](https://github.com/lpiob/MTA-MultiSeat/tree/297705d)
