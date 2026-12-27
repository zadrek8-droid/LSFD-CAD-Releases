# Autorización

El upgrade de producción valida una credencial privada de CAD. `server/src/production.ts` resuelve la unidad del pase de miembro. El token CAD autorizado permite la conexión heredada. Las acciones ligadas a una unidad validan su asignación. `server/src/pin.js` y el evento `login` controlan el rol Dispatcher dentro de la sesión.

En el cliente, `client/network/network.h` obtiene el pase o la credencial local. V1.0.5.7 admite BOM UTF-8 y elimina espacios exteriores. El paquete incluye `config.defaults.ini` para conservar `config.ini` personal en actualizaciones. El pase se entrega por el canal autorizado del departamento. Mantén PIN, token y pase fuera de logs, fixtures y archivos de distribución.
