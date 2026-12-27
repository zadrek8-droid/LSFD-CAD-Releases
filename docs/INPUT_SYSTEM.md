# Entrada

`client/input/input.h` gestiona Win32, foco, cursor e integración con SA-MP DL-R1. Al capturar limpia los estados acumulados de GTA mediante el hook de actualización de pads. El cambio V1.0.5.3 añadió captura de la entrada de caracteres de SA-MP durante el foco CAD: T llega al campo activo y Ctrl+O libera la captura. La limpieza de pads por sí sola dejaba activa la ruta de caracteres de SA-MP. Los tests Win32 aislados ejercitan entrada y liberación de foco.
