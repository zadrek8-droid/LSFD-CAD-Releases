# LSFD CAD V1.7.7 ? Persistencia y reactivaci?n de WaterFX

WaterFX guarda el perfil gr?fico y el montaje en %LOCALAPPDATA%/LSFD CAD/WaterFX. Save JSON guarda todos los par?metros del perfil y la calidad seleccionada. Save Transform guarda el montaje. Cada escritura crea los directorios necesarios y reemplaza el archivo solo despu?s de escribir y vaciar el temporal. LSFD_CAD.log registra la ruta y el error de Windows si falla el guardado. Si el perfil local a?n no existe, WaterFX puede cargar el archivo de una instalaci?n anterior junto al ASI.

El montaje predeterminado usa posici?n (0.000000, 0.096800, ?0.064500), rotaci?n (?20.322599, ?11.612900, ?31.935499) y escala 1.318500. Se aplica si falta un montaje v?lido y al pulsar Reset to Default. Guarda el montaje si quieres conservar el restablecimiento en tu perfil.

La versi?n anterior intentaba escribir dentro de la carpeta de distribuci?n y daba un mensaje gen?rico ante cualquier fallo. El c?digo permite reproducir un fallo de reemplazo con un destino bloqueado. El motivo de Windows en la instalaci?n reportada queda pendiente de confirmaci?n. Tambi?n consum?a la solicitud /waterfx antes de validar el personaje y cancelaba el equipamiento ante fallos transitorios de DX9 o del registro peri?dico. Ahora conserva la solicitud mientras el personaje se prepara, separa el registro del comando de la vida del accesorio y reintenta la carga gr?fica con un intervalo.

Las pruebas x86 cubren los cuatro perfiles, los valores predeterminados, archivos inexistentes y corruptos, reemplazo bloqueado, y doce ciclos de carga y liberaci?n DX9. Los ciclos del personaje y el control del CAD quedan pendientes de prueba en el juego.

Consulta los [controles de WaterFX](release-v1.7.6.md).
