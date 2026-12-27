# Guía de la bomba

El panel representa suministro, bomba, válvulas y circuitos. Cada instrumento toma la presión de su propio circuito. `client/apparatus/gauge_407.h` define la respuesta visual y `panel_math.h` aporta la interpolación. V1.0.5.5 calibra once marcas de 0 a 500 PSI y usa la alineación propia de cada aguja. El rango de la carátula convive con los límites hidráulicos de la simulación.

El manual y los ejercicios que consume el panel están en `client/resources/Apparatus/Guide`. Consulta la [guía de operación](../PUMP_SYSTEM_GUIDE.md) para la secuencia y los componentes.
