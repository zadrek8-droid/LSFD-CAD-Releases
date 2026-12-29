# Protocolo Apparatus Sync

Apparatus Sync se negocia con `session.payload.apparatusSyncVersion = 1`. Conserva el sobre WebSocket MFC con `protocolVersion: 1`. Las sesiones públicas y las de miembro usan `event: "apparatus.sync"` y un `payload` con `v: 1` y `op`. Las respuestas de este módulo incluyen `profile: "tiller-544-v131"`. Los clientes sin suscripción siguen recibiendo los eventos habituales del CAD.

| Operación | Solicitud y respuesta |
| --- | --- |
| `join`, `leave` | Seleccionan la sesión de juego por host y puerto de SA-MP. `join` confirma con `apparatus.snapshot`. |
| `watch`, `unwatch` | Abren y renuevan una observación del ID de red con una posición aproximada del vehículo. `apparatus.snapshot` entrega la pose inicial. `unwatch` retira una observación al salir de alcance o streaming. |
| `acquire`, `renew`, `release` | Gestionan la concesión. `apparatus.acquired` devuelve el token privado al operador. `apparatus.renewed` confirma la renovación y `apparatus.released` confirma una liberación explícita. Cierre de sesión, pérdida de observación o expiración liberan el control. |
| `update` | Usa token, revisión de instancia y secuencia creciente del operador. `apparatus.updated` confirma al operador y `apparatus.state` distribuye la revisión y la pose a los observadores. |
| `reset` | Una sesión pública con la concesión de la instancia puede informar la destrucción detectada. Si hay concesión activa, cualquier otra sesión recibe `busy`. `apparatus.reset` devuelve la pose original y retira la observación anterior. |
| Errores | `apparatus.error` indica ocupación, identidad sin verificar, concesión inválida, revisión obsoleta, frecuencia, rango o interbloqueo. |

## Identidad y streaming

La clave usa el host y puerto de la conexión de SA-MP, el ID de red de la piscina 0.3.DL y el perfil Tiller. Los clientes deben conectarse con el mismo host y puerto configurados. Los punteros, generaciones de slots de GTA, identificadores de handles y ticks locales se usan solo en el cliente para advertir recreaciones locales. La información de alta del vehículo transmite el ID, el modelo y la posición, sin un identificador de nacimiento común. [Piscina de 0.3.DL](https://github.com/BlastHackNet/SAMP-API/blob/multiver/include/sampapi/0.3.DL-1/CVehiclePool.h) · [Campos del RPC WorldVehicleAdd](https://github.com/Brunoo16/samp-packet-list/wiki/RPC-List#worldvehicleadd---id-164)

El `epoch` de MFC delimita una observación continua y sus revisiones, sin atribuir una generación de SA-MP. Para entregar una pose existente a un cliente nuevo, MFC exige una señal posterior a su solicitud de otro observador que conserva el vehículo y reporta una posición compatible. Cuando desaparece el último observador, la revisión se descarta. Un ID reutilizado sin continuidad empieza en reposo. MFC mantiene las poses en memoria, con 256 vehículos por sesión, hasta 64 observaciones por cliente y expiración de 2,6 segundos. El cliente limita su caché a 24 vehículos.

El streaming normal solo retira la observación del cliente. La destrucción detectada por un operador con concesión reinicia el estado. Un respawn que sustituya la instancia local invalida esa observación y exige verificarla de nuevo. El ASI no puede certificar un respawn que mantenga el mismo ID e instancia local sin una señal observable. Si se pierde toda continuidad, incluso en un reinicio de MFC, se descarta la pose anterior.

## Sesión y concesión

MFC asigna una sesión al aceptar el WebSocket y la usa en el servidor para identificar al titular. El ASI no declara identidad de jugador. El primer observador puede iniciar la instancia y cada observador adicional pasa la comprobación de continuidad. El operador recibe su concesión solo por su WebSocket. Durante el control, renovar, actualizar o liberar exige la sesión titular y el token de esa instancia.

Las solicitudes de E (aeroescala) y R (estabilizadores) comparten la concesión y usan el identificador de solicitud para correlacionar la respuesta. El ASI muestra el motivo devuelto por MFC. Si no llega respuesta en 1,8 segundos, se cancela la espera y se puede reintentar tras 1,2 segundos. MFC registra solicitud, concesión, rechazo y liberación con el ID de red del vehículo y, cuando aplica, un motivo interno.

## Pose y control

El estado transmite extensión telescópica de 0 a 1, giro de −85° a 70°, elevación de 0° a 68° y recorrido normalizado de estabilizadores. El ASI convierte este último en 0,72 m horizontales y después 0,42 m verticales, o la secuencia inversa. También se transmiten sentido de retracción, Emergency Stop, Aerial Speed de 0 a 2, los tres bits de retorno automático y movimiento activo. El servidor verifica límites, concesión, frecuencia, secuencia e interbloqueos. Para extender estabilizadores se comprueba la señal de estacionamiento medida por el cliente operador. MFC no accede a la física del gamemode.

El operador aplica localmente las transformaciones de V1.3.1 después de recibir la concesión. Envía muestras a unos 15 Hz durante el movimiento y una muestra final al detenerse. Los observadores aplican una sola vez el snapshot y luego interpolan en cada frame sobre las matrices originales. Las poses remotas no originan actualizaciones. Las señales de observación y renovación se envían por separado de la pose. Cerrar, minimizar, soltar R o perder el foco termina el movimiento y permite liberar al operador. La concesión caduca en 2,4 segundos.

## Verificaci?n de V1.4

La prueba de producci?n contra MFC V1.0.3 complet? el WebSocket autenticado, recibi? el snapshot inicial y verific? con clientes simulados la concesi?n exclusiva y la entrega de una pose a otro cliente. El paquete local `LSFD-CAD-V1.4.7z` pas? la prueba de integridad y contiene el ASI Release x86 autenticado. Su SHA-256 es `9062c69896f23da148823f4457baa2f627eab6044fc22230ba88c729f9571eaa`.
