# Guía de la bomba del Firetruck 407 en LSFD CAD

Esta guía describe la simulación de LSFD CAD. Las escalas visibles en el modelo son parte de su arte original. Los límites, caudales, capacidades y respuestas del servidor son valores de juego. Las referencias de fabricante permiten identificar familias de componentes y entender sus relaciones. La decoración del modelo no permite certificar el número de parte ni la configuración hidráulica de un vehículo real.

## Circuito conceptual

```mermaid
flowchart LR
    T[Depósito de agua] --> V[Tank to Pump]
    V --> I[Colector de entrada]
    E[Alimentación externa virtual] --> A[Tomas principales y auxiliares]
    A --> I
    I --> B[Bomba]
    C[Acople y gobernador] --> B
    B --> M[Colector de descarga]
    M --> D[Válvulas de descarga y carrete]
    M --> R[Tank Fill y recirculación]
    R --> T
    F[Depósito de concentrado] --> P[Dosificación virtual]
    P --> D
    T --> W[Water Level]
    F --> N[Foam Level]
```

Pierce describe un circuito con alimentación desde el depósito o una toma externa, manómetros maestros, válvulas de descarga y retornos para llenado o recirculación. Waterous documenta módulos y accesorios separados, como válvulas, cebado y sistemas de espuma. La combinación concreta depende de la especificación del vehículo. [Manual Pierce Pumper](https://baltimorecountyfra.org/inferno/wp-content/uploads/2021/03/Pierce-Pumper-Manual.pdf) · [Waterous CP-3, documentación de componentes](https://www.waterousco.com/media/pdfs/F-2881.pdf)

En CAD la entrada virtual y el agua del depósito determinan la disponibilidad de agua. El acople y la consigna determinan las RPM, y la presión responde a las RPM y a la demanda. Abrir una descarga convierte presión en caudal. El aporte externo cubre parte del consumo, y su excedente puede llenar el depósito con Tank Fill abierto. El retorno también representa recirculación y ayuda a moderar la temperatura. El depósito virtual de espuma consume concentrado en tres descargas preasignadas. CAD no modela las curvas certificadas de una bomba, la proporción de mezcla de un equipo instalado, ni una conexión hidráulica real con el sistema de mangueras.

## Instrumentos y mandos

| Etiqueta del modelo o familia identificada | Movimiento y relación física | Estado en LSFD CAD |
|---|---|---|
| Master Intake | Aguja, mide la presión del colector antes de la bomba | `intake` en psi. El cebado puede mostrar vacío virtual |
| Master Discharge | Aguja, mide la presión del colector de salida | `pressure` en psi |
| Manómetros de descarga | Agujas independientes que muestran la presión de la ramificación correspondiente | `psi30`, `psi93`, `psi101`, `psi104`, `psi111`, `psi80`, `psi86`, `psi83` |
| Tank to Pump | Tirador que abre el paso desde el depósito a la entrada | `tank`, alimentación interna y consumo de `water` |
| Tank Fill / recirculación | Tirador que comunica la descarga de la bomba con el retorno | `fill`, `recirculation` y llenado desde el excedente de `external` |
| Master Intake y tomas auxiliares | Tapones extraíbles. Una válvula auxiliar regula el paso por su toma | `capMainL/R`, `capAuxL/R`, `auxL/R`, `inlet`. Quitar un tapón habilita suministro virtual según el circuito de CAD |
| Crosslay 1, Crosslay 2 y Crosslay 2½ | Tiradores de tres descargas asociadas a agua y espuma | `out93`, `out30`, `out101`. El ajuste `foam` habilita consumo simulado del concentrado |
| Preconexión lateral y descargas 1 a 4 | Tiradores, manómetros y tapones. Cuando existe un tapón asociado, abrir la válvula por sí sola no genera caudal | `out104`; `out111`, `out80`, `out86`, `out83` asociados en ese orden a `capOne`, `capTwo`, `capThree`, `capFour` |
| Reel Discharge | Tirador del carrete | `reel` es la descarga dedicada. `out74`, `out76` y `out123` conservan sus canales históricos en MFC |
| Pump Shift / acople / prueba | Pulsador o selector, habilita el accionamiento de la bomba | `engage`; `testTransmission` muestra el estado en el centro de mensajes |
| Primer | Mando de cebado, asociado a la evacuación de aire | `primer` modifica `primed` e `intake`. CAD no calcula una columna de aspiración |
| Gobernador RPM / Pressure, IDLE, PRESET, aumento y disminución | Pulsadores de membrana y ajuste de régimen o presión | `governor`, `throttle`, `target`, `idle`, `preset`, `increase`, `decrease`. En modo presión, el modelo corrige RPM en función del error |
| Vigilancia del motor y centro de mensajes | Indicadores y pantallas con lecturas del motor y avisos | `rpm`, `temperature`, `oil`, `voltage`, `flow`, `dry`, `hot`, `high`, `low`. `alarmMute` silencia el aviso local |
| Water Level y Foam Level | Cinco lentes en cada instrumento, de Full a Refill | `water/capacity` y `foam/foamCapacity`. Umbrales acumulativos para 100 %, 75 %, 50 % y 25 %. Refill rojo intermitente por debajo de 25 % |
| Engine Cooler | Perillas independientes del panel. La relación física corresponde a un circuito de refrigeración auxiliar | `cooler63/67/68/72/146/148/150/153/155`. La simulación promedia su efecto sobre `temperature` |
| Tomas de prueba de vacío y descarga | Accesorios de comprobación de presión, representados como mandos interactivos | `testIntake`, `testDischarge` muestran la lectura correspondiente |
| Circuito auxiliar de aire | Corte, conexión y purga asociados al aire auxiliar | `airShutoff`, `airOutlet`, `air`; circuito virtual separado del agua |
| Panel Lights, Work Light y Backlight | Interruptores o membranas que activan la iluminación | `light`, `panelLight`, `workLight`, `backlight` afectan la presentación y el consumo eléctrico |
| Shoreline Inlet y Auto Charge | Entrada de corriente externa y monitor de carga | `shoreline`, `battery`, `voltage`; circuito eléctrico virtual separado de la hidráulica |

Fire Research documenta la diferencia entre mantener RPM y corregir las RPM para mantener la presión de descarga, además del monitoreo del motor y las alarmas. El parecido funcional del gobernador del modelo no confirma que sea un PumpBoss Max. Kussmaul documenta el sistema de alimentación eléctrica externa y el desacople de la línea de su familia Auto Eject. [Fire Research, PumpBoss Max](https://fireresearch.com/products/pressure-governors/pumpboss-max/) · [Kussmaul, Super Auto Eject](https://kussmaul.com/index.php?product_id=67&route=product%2Fproduct)

Como referencia de presentación, la familia XP de Innovative Controls ofrece indicadores de agua y espuma con lentes tridimensionales. La documentación SL confirma la convención verde para lleno, ámbar para niveles intermedios y rojo intermitente para nivel bajo. En CAD el parpadeo depende exclusivamente del nivel virtual. El color de las placas conserva el atlas original y la práctica en MFC tiene sus propios depósitos. [Innovative Controls, XP2 de cinco luces](https://innovativecontrolsinc.com/xp2_5LED_WATER.html) · [Innovative Controls, especificación SL de cinco LED](https://innovativecontrolsinc.com/img/5000066%20SL%205-LED%20Mini%20Slave%20Water%20Bid%20Specs.pdf)

## Práctica en el juego

El tutorial usa una sesión privada de MFC. En el lado izquierdo, relaciona acople, consigna, presión, apertura de una descarga, retorno y pérdida de alimentación. En el lado derecho, relaciona tomas, tapones, válvula auxiliar y aire. Las lecturas de RPM, presión y caudal cambian con el estado de la práctica. Las luces del vehículo continúan representando la sesión compartida mientras se practica.
