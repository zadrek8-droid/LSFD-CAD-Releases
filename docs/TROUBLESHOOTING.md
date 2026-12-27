# Diagnóstico

| Síntoma | Causa documentada o primer diagnóstico | Corrección existente |
| --- | --- | --- |
| HTTP 401 al abrir WSS | Una actualización podía sobrescribir el INI autorizado. El lector de archivos también requería normalización para BOM y espacios. | V1.0.5.6 separa defaults del INI personal. V1.0.5.7 admite el pase normalizado. Conserva o recupera la credencial autorizada. |
| T abre el chat durante CAD | La entrada de caracteres de SA-MP DL-R1 seguía activa. | V1.0.5.3 arbitra esa entrada mientras el CAD posee el foco. |
| Letras borrosas o con contraste bajo | Las inscripciones proyectadas perdían el aspecto del TXD. | V1.0.5.4 restaura tinta de mandos. V1.0.5.5 recupera las inscripciones fijas con emisión directa. |
| Aguja desalineada | La escala visual necesitaba las marcas y alineación originales. | Calibración de once marcas de 0 a 500 PSI por instrumento en V1.0.5.5. |
| Recursos faltantes o descarga incompleta | Comprueba el árbol extraído y la integridad del archivo. | El script compara inventario, exige recursos clave y valida el SHA-256 aprobado. Usa el 7z completo. |
