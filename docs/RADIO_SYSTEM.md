# Radio

`client/radio/radio.h` coordina la interfaz y los canales. `radio_audio.h` carga audio y `radio_sequence.h` planifica fragmentos. `radio_chat.h` conecta la entrada de comunicaciones con el procesamiento. `shared/radio/radio_channels.json`, `radio_units.json` y `speech.json` contienen los catálogos que consume el flujo de radio. La disponibilidad de audio depende del manifiesto y banco de la distribución. Los avisos de despacho se originan en `client/cad/dispatch_radio.h`.
