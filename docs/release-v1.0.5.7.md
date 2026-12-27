# LSFD CAD V1.0.5.7

El CAD mantiene la autorización de MFC mediante el pase privado de miembros o el token autorizado de las instalaciones anteriores. El lector admite archivos de credenciales con BOM UTF-8 y espacios exteriores.

La descarga pública se instala sobre una copia autorizada sin sobrescribir su INI ni su pase. En una instalación limpia, coloca una sola vez el `member-pass.txt` vigente del departamento junto a `config.defaults.ini` en `modloader/LSFD CAD/LSFD_CAD`. El CAD conecta automáticamente al endpoint oficial. El acceso de Dispatcher conserva su PIN independiente.

La publicación exige probar el ASI extraído del paquete contra producción con una credencial privada aportada por separado. La comprobación requiere HTTP 101, una sesión autenticada y el estado inicial en dos conexiones.
