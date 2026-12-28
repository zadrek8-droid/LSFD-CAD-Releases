# LSFD CAD V1.1.2

Mant?n E en el punto de interacci?n del Tiller y pulsa Esc para cerrar. El selector de la esquina superior izquierda alterna entre **Fondo negro** y **Fondo del juego**. Pulsa en la barra de opacidad para ajustar el oscurecimiento del entorno de 0 a 100 %. Ambos ajustes se guardan en `[Apparatus]` con las claves `Background` y `Dimming`. Usa la rueda para acercar y el bot?n central para desplazar la consola.

## Mandos

- Los tres joysticks aceptan arrastre sostenido. Extensi?n y elevaci?n se arrastran en vertical. El giro usa arrastre horizontal y la palanca se inclina hacia la inscripci?n correspondiente. Suelta el rat?n para volver al centro. Cerrar el panel o perder el foco libera los mandos moment?neos.
- **DC Lights** y **Ladder Illumination** conservan su posici?n ON u OFF durante la sesi?n. **Aerial Speed** conserva Slow, Normal o Fast. Arrastra la palanca o avanza con clic izquierdo y retrocede con clic derecho.
- **Emergency Hydraulic Power** vuelve al reposo al soltar. Los tres mandos de **Nozzle Control** vuelven al centro y usan los extremos impresos Stream/Fog, Right/Left y Lower/Raise. El manual Pierce confirma el funcionamiento moment?neo del respaldo. Las inscripciones y la malla del donante definen las direcciones del panel. [Manual Pierce, ? 4-6.5](https://exams.sdfdtraining.com/engineer/res/man/Pierce_Aerial_Ladder_Operators_Manual_2018.pdf#page=95).
- Los mandos act?an sobre el estado local de la interfaz.

## Recursos y causa visual

El `base.png` de V1.1.1 mostraba los mandos m?viles en reposo. `panel_544.h` superpon?a un sprite para la misma pieza, visible dos veces al desplazarla. El render anterior usaba el atlas de 256 ? 256 empaquetado en el Blender del Firela. Se comprob? el contenido de ambos recursos en la distribuci?n local de V1.1.1.

El nuevo render usa `modern_silver/ladderctrl_body.png` a 1024 ? 1024 (SHA-256 `a83c0a0cdff50bb9f9cf55e1712a82e4a119af4e6f4883cf1683700143dc6536`) y el atlas LCD original de 256 ? 256. El script toma la geometr?a y las UV del Firela en una sesi?n Blender separada. Cada cara m?vil pertenece a una sola capa. Las monturas fijas conservan sus caras y ocultan los sprites cuando corresponde. La emisi?n con vista Standard, usada para preservar la tinta del Engine, evita sombras residuales de piezas ausentes del fondo.

La base RGBA mide 1824 ? 1984. Los sprites se recortan a la zona de movimiento de cada mando. Cada joystick tiene 65 poses, incluida la central, con avance y retorno suavizados en el cliente. Los 365 PNG ocupan unos 62,6 MiB de p?xeles BGRA antes de la sobrecarga del dispositivo y copias del controlador.

Para reproducir los renders, abre una copia de `ladder.blend` de Apparatus base en modo batch y pasa la carpeta Modern Silver. Blender guarda la salida en el primer directorio y las dos vistas RGBA en el ?ltimo.

```text
blender --factory-startup --disable-autoexec -b copia-ladder.blend --python-exit-code 1 --python scripts/vehicle/apparatus/render_544.py -- Blender544 modern_silver previews
```

Los renders derivados del arte original requieren autorizaci?n de redistribuci?n para el paquete p?blico. Consulta [Derechos y alcance](REDISTRIBUTION.md).

## Verificaci?n

La compilaci?n Release x86 y los fixtures sint?ticos se ejecutaron sin cargar GTA San Andreas ni SA-MP. Pasaron la lectura de texturas y el render con Direct3D 9, las posiciones intermedias a dos niveles de zoom, el retorno de los mandos y los interruptores. Pasaron las protecciones de entrada, API WinHTTP, reconexi?n y snapshots WebSocket, MDT, radio y las 14 pruebas del servidor. Se compararon las capas reensambladas con los renders directos en reposo y en movimiento. Menos del 0,05 % de los canales RGB difieren en m?s de 16 niveles sobre 255 en ambas composiciones.
