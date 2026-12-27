# Mantenimiento de LSFD CAD

- Desarrolla y despliega desde el repositorio privado. Conserva el repositorio público existente como destino de Código, Docs y Releases.
- Antes de publicar revisa la procedencia y derechos de los recursos, escanea secretos y datos operativos y revisa el diff público. Aprueba por SHA-256 cada archivo exportable. Mantén bases, credenciales, configuraciones privadas, artefactos sin permiso e historial privado fuera del snapshot.
- Cada release requiere snapshot actualizado, documentación de esa versión, Changelog, ASI x86 compilado y 7z de modloader completo con los recursos redistribuibles. Usa [Release Process](docs/RELEASE_PROCESS.md).
- Mantén fixtures sintéticos y documenta los resultados de las verificaciones y la fuente de cada causa histórica confirmada.
