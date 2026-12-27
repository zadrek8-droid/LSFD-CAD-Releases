# Despliegue

MFC admite operación local y producción. Usa `server/.env.example` para conocer las variables y conserva el almacenamiento SQLite en un volumen persistente. En producción coloca MFC detrás de HTTPS/WSS con soporte de upgrade. IRI se ejecuta opcionalmente en una red interna del mismo entorno, con credenciales propias inyectadas por el operador. El Compose de IRI y el Dockerfile del backend sirven como referencias. Mantén variables reales, asignaciones y backups en el entorno privado. la revisión de documentación no requiere desplegar servicios.
