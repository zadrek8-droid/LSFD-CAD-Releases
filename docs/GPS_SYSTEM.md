# GPS

`client/gps/route.h` calcula rutas sobre la red vial local de GTA. `client/rendering/radar.h` y `client/cad/marker.h` representan cartografía y destino. La dirección de un incidente puede existir como texto con punto nulo. En ese caso el operador puede escoger un punto desde el mapa antes de solicitar navegación. El MDT muestra el recorrido y reproduce avisos de recalculación y llegada. Los datos de cartografía se resuelven junto a los recursos del cliente.
