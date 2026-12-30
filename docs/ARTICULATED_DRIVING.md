# Conducción articulada del Firetruck LA

El modelo original del slot 544 tenía el cuerpo trasero bajo `tiller_kingpin`, mientras que la base de la aeroescala dependía de `chassis` y varias lámparas traseras dependían de `firela`. La causa estructural se verificó leyendo el DFF de V1.3 con DragonFF. Su SHA-256 empieza por `ceb0e9a2` y coincide con el DFF de la distribución local estable inspeccionada.

`scripts/vehicle/apparatus/articulate_544.py` prepara la escena y el DFF en una carpeta de trabajo. Mantiene el pivote existente, conserva la pose de reposo y coloca la aeroescala y las luces traseras bajo el pivote. `split_rear_lamps_544.py` separa también las caras de las lámparas del extremo trasero, que DragonFF encontró dentro de `cab_shell_449`. Los dummies que GTA usa para sus ruedas y suspensión siguen en la raíz. El ASI hace girar las mallas traseras a partir del desplazamiento longitudinal y del recorrido de cada rueda en curva.

La cinemática de `client/apparatus/articulation_544.h` usa la trayectoria del acoplamiento y la condición de velocidad lateral nula en el eje trasero. Conserva el ángulo en reposo y durante el bloqueo de mecanismos. El ASI mide la distancia al eje a partir de los frames de las ruedas y usa un radio de rodadura de 0,596383 m. El límite inicial es de ±0,55 radianes, unos 31,5°. El barrido de las mallas de referencia de cabina, chasis, cuerpo trasero y pedestal en Blender no detectó intersecciones en las muestras entre ±45°. El código original de GTA obtiene posiciones de enganche y vincula dos entidades físicas. La referencia sirvió para identificar la información del acoplamiento que necesita la versión visual de una entidad. [gta-reversed CTrailer](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Entity/Vehicle/Trailer.cpp) · [Plugin-SDK CTrailer](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/CTrailer.h)

## Validación fuera del juego

- Blender 5.2 guardó la jerarquía de trabajo. DragonFF volvió a leer 206 frames y 103 atomics, verificó las matrices de reposo, la herencia de matrices de los mecanismos y de puntos de prueba E y R, y la identidad de los datos de colisión y textura. El bloque de geometrías y materiales del DFF permanece idéntico.
- GTA Scout decodificó el TXD original. El TXD preparado tiene el mismo SHA-256.
- El fixture C++ verificó curvas, marcha atrás, reposo, saturación, bloqueo, transición hacia STANDARD y recuperación ante salto de posición. Las curvas se compararon a 30, 60 y 144 FPS.
- El fixture MFC comprobó dos emisores sucesivos, un observador tardío, modo por vehículo, revisiones, rangos, límite de frecuencia y recuperación del último estado después de quedarse sin observadores. Pasaron también los tests de los mecanismos y de acceso público existentes.

## Protocolo y compatibilidad

El ASI compara el vehículo local de GTA con el 544 de la tabla de SA-MP y compara `CVehicle::m_pDriver` con el peatón local. El estado visual viaja por `apparatus.sync` con el ámbito, ID de red y época existentes. MFC comprueba la identidad de la instancia para enrutar el mensaje y valida formato, rango y frecuencia. Las concesiones de aeroescala y apoyos conservan su propio estado. [Plugin-SDK CVehicle](https://github.com/DK22Pac/plugin-sdk/blob/master/plugin_sa/game_sa/CVehicle.h)

Las instantáneas incluyen modo, ángulo y revisión visual. Los observadores interpolan la pose y calculan el giro de ruedas localmente. MFC conserva por hasta 60 segundos las poses de vehículos que pierden todos sus observadores y recupera la pose si el mismo ID reaparece cerca bajo una nueva época. Un respawn que reutilice de inmediato el mismo ID y la misma posición mientras nadie lo observa puede ser indistinguible de un stream-in. En caso de una interrupción de MFC, la última pose permanece visible hasta que vuelve la sincronización.

Los clientes anteriores siguen recibiendo los nueve campos de los mecanismos y omiten la extensión visual. El selector queda desactivado con un servidor anterior o un DFF cuya jerarquía no sea compatible. La prueba de matrices se hizo fuera del juego y no valida la presentación en GTA SA de efectos que dibujen otros plugins.
