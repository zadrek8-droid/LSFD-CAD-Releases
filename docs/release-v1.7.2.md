# LSFD CAD V1.7.2

La manguera utiliza una instancia RenderWare local creada directamente desde el DFF y su diccionario TXD. El ASI env?a el clump despu?s de dibujar al personaje y aplica la matriz del hueso 24 con el ajuste local. El emisor del agua usa ese mismo ajuste. El clump se libera al desequipar y carece de ID registrado y colisi?n.

En 1.7.1, READY indicaba el estado de la animaci?n. El dibujo del modelo depend?a de la conversi?n geom?trica y de que otro pase superara comprobaciones de destino y c?mara. El informe de juego confirma que el modelo no se ve?a, pero no identifica cu?l de esos pasos fallaba. La nueva ruta usa el callback del personaje y distingue la carga, la matriz y el env?o.

## Pruebas manuales

Equipa con `/waterfx`. Abre **Settings ? WaterFX Studio ? WaterFX Diagnostics**, marca **Enable attachment tests**, selecciona un modo y vuelve al juego.

| Prueba | Resultado esperado |
| --- | --- |
| A ? Vanilla Object | Bate original junto a la mano. Lee `bat.dff` y `bat.txd` del IMG local para probar la misma ruta de RenderWare. |
| B ? Custom Model World Render | El pit?n aparece junto al personaje en coordenadas de mundo, sin usar la matriz de la mano. |
| C ? Bone Attachment | Los ejes de la mano se dibujan sobre la escena para seguir reposo, caminata y giros. |
| D ? Complete Nozzle | El pit?n acompa?a a la mano. **Show outlet marker** a?ade una referencia para la salida y la direcci?n. |

Ajusta posici?n en metros, rotaci?n en grados y escala uniforme. **Reset Transform** restaura el montaje original. **Save Transform** escribe `LSFD_CAD/waterfx-transform.json`. Al cerrar el diagn?stico se restablece el modo D. Un env?o de clump contabilizado indica que RenderWare recibi? la llamada. El resultado en pantalla depende de la c?mara y la profundidad.

El DFF suministrado y el bate original usan RenderWare 0x36003 con un marco, un clump y un atomic. DragonFF ley? 2734 v?rtices, 2277 caras, normales, un canal UV y cuatro materiales del pit?n. Blender abri? y previsualiz? la pareja exacta con el TXD. Los DDS y el DFF/TXD permanecen id?nticos a sus fuentes. El ASI requiere comprobar todav?a el cargador nativo, los estados y las cuatro pruebas dentro de GTA SA 1.0 US con SA-MP 0.3.DL-R1.

Consulta [instalaci?n y controles](release-v1.7.0.md). La preparaci?n conserva los recursos autorizados de la entrega previa y a?ade el DFF/TXD de la manguera a WaterFX.
