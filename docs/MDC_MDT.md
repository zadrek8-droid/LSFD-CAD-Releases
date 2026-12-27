# MDC y MDT

`client/mdt/runtime.h` conecta vehículo, cámara, selección y estado. `display.h` y `interface.h` dibujan la terminal, `geometry.h` define la geometría y `engine11_keys.h` asocia controles físicos. `client/resources/MDT/vehicles.json` describe los vehículos compatibles.

La terminal muestra incidentes y navegación y solicita ACK y cambios de estado de la unidad asignada. INC abre el incidente y permite fijar manualmente un punto desde el mapa. Los mandos inferiores incluyen encendido y brillo. F9 cambia el modo nocturno. EMER devuelve un tono de error en esta versión. Los ajustes de presentación y audio se guardan en el INI.
