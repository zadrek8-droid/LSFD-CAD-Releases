# Reconocimiento de comunicaciones

`client/radio/recognition.h` busca unidades, palabras clave y variantes del catálogo `shared/radio/radio_recognition.json` en el texto de comunicaciones. El resultado sirve para elegir intenciones y fragmentos reproducibles. `server/src/radio-status.js` aplica las reglas de estado junto con el servidor y la autorización de unidad. El cliente puede usar el reconocedor local cuando IRI está deshabilitado o indisponible. La prueba `tests/radio06.cpp` cubre reglas locales.
