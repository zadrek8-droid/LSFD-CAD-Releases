# Preparación de los vehículos

Usar una carpeta temporal fuera del juego. Se necesitan Blender con DragonFF, el módulo gtaLib de la misma instalación, NumPy y GTA Scout. Trabajar con copias. Estos scripts sólo son compatibles con las revisiones que se usaron para esta integración.

* orig.dff y orig1.txd son el Engine 11 con MDC de V0.9.2.
* orig4.blend y donor.txd son pumper.blend y lafdarr.txd de LAFD ARROW.
* orig5.dff y orig6.txd son el Tiller LSFD.
* orig7.dff y orig8.txd son firela de Apparatus Pro Max, Apparatus base.

Ejecutar Blender sin autoexec con mesh.py. Ejecutar pump.py y truck.py con Python y gtaLib en PYTHONPATH. Validar con validate.py y generar frames.inc con profiles.py. Copiar ese archivo en client/apparatus antes de compilar. Para verificar cada TXD ejecutar node scout2.mjs con la ruta de GTA Scout y el nombre del TXD. Usar view.py o tv.py en Blender pasando el DFF correspondiente como último argumento. Los renders son externos y sólo incluyen las texturas seleccionadas. No importar material privado en Git.

Para generar el Truck 11 del slot 544, ejecutar `unify_firela.py FUENTE VEHICLE_TXD SALIDA` con NumPy y gtaLib en PYTHONPATH. FUENTE contiene los dos pares LSFD separados y VEHICLE_TXD apunta al diccionario genérico de la instalación autorizada. El script preserva los bloques de geometría y materiales y sustituye la escalera opcional de la cabina por la escalera interactiva del conjunto trasero.

Con DRAGONFF_PARENT apuntando a la carpeta que contiene la extensión, reimportar con `blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python reimport_firela.py -- SALIDA/firela.dff PERFIL_ORIGINAL TRABAJO/firela.blend`. Usar el `truck.json` generado junto al archivo Blender en Resources/Apparatus. Sus pivotes se expresan en el espacio local de cad_rearbase y sirven para generar frames.inc. El directorio del vehículo en Mod Loader lleva únicamente el DFF y el TXD.

## Paneles Blender del Firetruck 407

Trabaja fuera de la instalaci?n del juego. Usa `Apparatus base/firetruk.dff`
con el TXD contiguo. DragonFF importa ambos archivos y conserva las UV. Si
tienes un diccionario gen?rico autorizado, p?salo como ?ltimo argumento de
Blender. `DRAGONFF_PARENT` permite indicar otra instalaci?n de DragonFF.

    blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python scripts/vehicle/apparatus/render_407.py -- "RUTA/firetruk.dff" build/panel103/render "RUTA/vehicle.txd"
    python scripts/vehicle/apparatus/pack_407.py build/panel103/render build/panel103/assets/Blender407 previews client/resources/Apparatus/Fonts

Pillow exporta las regiones DX9 de hasta 1600 px por lado y las capas
transparentes. Proporciona `build/panel103/assets` a `-ApparatusAssets` en
`scripts/package-modloader.ps1`. Mant?n el archivo Blender en la carpeta de
trabajo. Verifica el TXD con `scout2.mjs` en una carpeta temporal.

`controls_407.json` conserva las zonas y claves hidr?ulicas del CAD. Blender
separa las piezas con geometr?a identificable y exporta sus posiciones de
reposo e intermedias. La interfaz usa el estado de MFC para seleccionar el
fotograma. Las agujas se giran alrededor del pivote proyectado. Los mandos
impresos en la fascia conservan su zona activa sobre el render.

`tests/apparatus_dx9.cpp` permite comprobar las texturas WIC, la orientaci?n,
el encuadre y la composici?n DX9 fuera del juego. Pasa la carpeta interna
`LSFD_CAD` del paquete y un directorio de salida.

### Indicadores f?sicos 407

Usa GTA Scout para verificar el atlas de luces de `vehicle.txd`. Se reutiliza
su parche blanco de `vehiclelights128` y se le asignan diez nombres para aislar
el color de cada lente. Blender genera la malla ligera. El exportador de
DragonFF a?ade solamente los atomics y las texturas de los indicadores.

    blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python scripts/vehicle/apparatus/led_mesh_407.py -- build/panel104/lens.json
    python scripts/vehicle/apparatus/export_led_407.py "RUTA/firetruk.dff" "RUTA/vehicle.txd" build/panel104/lens.json build/panel104/model

Configura `PYTHONPATH` con la carpeta DragonFF que proporciona `gtaLib`.
Usa como entrada una copia anterior a V1.0.4, que todav?a carezca de las lentes.
Renderiza los paneles desde el DFF actualizado. Para empaquetar, pasa la carpeta
que contiene el par actualizado a `-Engine11Model`. Si la instalaci?n tiene una
variante con iluminaci?n del MDT, exporta tambi?n esa variante desde su propio
DFF y TXD para conservar los materiales de la cabina.
