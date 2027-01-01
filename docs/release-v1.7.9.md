# LSFD CAD V1.7.9 ? WaterFX Audio

El sonido acompa?a la emisi?n de agua, incluido Continuous Flow Lock. El volumen sube al abrir y baja al cerrar. Los cambios de direcci?n y dispersi?n conservan el mismo canal de reproducci?n. Water Sound viene activado. Water Volume empieza al 70 %. Guarda ambos mediante Save JSON en WaterFX Studio.

El motor BASS existente usa un canal mono privado junto a los dem?s sonidos del CAD. La distancia y el paneo est?reo se calculan a partir de la posici?n mundial de la boca del pit?n y la c?mara. El audio se apaga al perder el foco, apagar el flujo o desequipar la manguera.

El ASI busca Resources/WaterFX/water-flow.wav en su carpeta de datos LSFD_CAD. El bucle PCM de 11,75 segundos se prepara a partir del archivo local fire hose.mp3 con scripts/waterfx_audio.py. Conserva el original. La inclusi?n del WAV en una distribuci?n p?blica requiere autorizaci?n para redistribuir el original y la edici?n. Si tu paquete no lo contiene, puedes colocarlo en tu instalaci?n local a partir de tu copia autorizada:

    python scripts/waterfx_audio.py "fire hose.mp3" "water-flow.wav"

Las pruebas x86 cubren persistencia, volumen, atenuaci?n, paneo, cierre gradual y reutilizaci?n del canal. La experiencia de escucha dentro del juego queda pendiente de validaci?n.

Consulta la [operaci?n y recuperaci?n de WaterFX](release-v1.7.8.md).
