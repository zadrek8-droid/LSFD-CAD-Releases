# Despliegue

MFC admite operación local y producción. Usa `server/.env.example` para conocer las variables y conserva el almacenamiento SQLite en un volumen persistente. En producción coloca MFC detrás de HTTPS/WSS con soporte de upgrade. IRI 2.0 llama a la API de Gemini desde el proceso MFC mediante la clave de su entorno. Mantén variables reales, asignaciones y copias de seguridad en el entorno privado. [Configuración de IRI](IRI_SYSTEM.md)
