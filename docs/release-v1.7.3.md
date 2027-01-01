# LSFD CAD V1.7.3 ? Estabilidad de la postura WaterFX

En V1.7.2, `csaw_part` avanzaba continuamente. El IFP original contiene tres claves a 0, 4 y 8 ticks de 1/60 s. Las 15 pistas son rotaciones del tren superior. No hay pista ra?z con traslaci?n ni pistas de piernas. El recorrido intermedio del brazo derecho llega a 5,88? por ciclo.

WaterFX usa ahora la primera clave de `CHAINSAW:csaw_part`, la misma que sirvi? para ajustar el pit?n. La asociaci?n parcial conserva su tiempo en cero y entra con un fundido. Las piernas mantienen la locomoci?n. La detecci?n de movimiento usa umbrales y tiempos distintos para entrar y salir, mientras el tren superior mantiene la misma pose en ambos estados. El emisor reutiliza la matriz de la mano tomada tras el dibujo del personaje cuando est? disponible en el pase actual.

El apartado **WaterFX Diagnostics** muestra el estado, la asociaci?n activa, el n?mero de asociaciones de ese clip, el tiempo, la velocidad, el peso y los contadores. Cada equipamiento nuevo empieza con los contadores en cero. La lectura del clip se comprob? en el IMG local con GTA Scout. Las direcciones y el comportamiento de las asociaciones se cotejaron con [Plugin-SDK](https://github.com/DK22Pac/plugin-sdk) y [gta-reversed](https://github.com/gta-reversed/gta-reversed).

Equipa con `/waterfx` y comprueba reposo, giro, caminata, carrera y descarga. Durante una asociaci?n estable se espera tiempo 0, velocidad 0 y cero reinicios. Las tareas del juego o de SA-MP pueden retirar la asociaci?n. El diagn?stico registra esa p?rdida y el m?dulo espera antes de reintentar. Pendiente comprobar el comportamiento en GTA SA 1.0 US con SA-MP 0.3.DL-R1.

Consulta [instalaci?n y controles](release-v1.7.0.md).
