# LSFD CAD V1.7.5 ? Attachment Settings

Instala el paquete conservando la estructura de modloader y una sola copia del ASI. Equipar con /waterfx. Abre Ctrl + O ? Settings ? WaterFX Studio ? Attachment Settings. Desplaza el CAD a un lado para ver la mano del personaje mientras ajustas el pit?n.

Cada eje de posici?n (metros) y rotaci?n (grados), as? como la escala uniforme, dispone de un deslizador y un campo num?rico. Los cambios se ven inmediatamente. Save Transform escribe los valores en LSFD_CAD/waterfx-transform.json. Reset to Default restaura la posici?n y rotaci?n en cero y la escala en uno. Guarda para conservar ese restablecimiento. El ASI carga el archivo al iniciar. Las escalas XYZ de la V1.7.4 se convierten al promedio de los tres ejes.

La manguera y el emisor usan la misma transformaci?n relativa al hueso de la mano. El banco sint?tico x86 verifica el c?lculo del emisor y el renderizado DX9. La comprobaci?n visual dentro del juego queda pendiente.

Consulta los [requisitos y controles de WaterFX](release-v1.7.4.md).
