# Publicación

La estable es **v1.0.5.7**. El archivo `LSFD-CAD-V1.0.5.7.7z` tiene SHA-256 `159e26e1cebb161f0cdd5de127ef2d91ca58b65250b88019b73554e78e280d76`. El binario y los recursos se conservan en esa release. [Descarga estable](https://github.com/zadrek8-droid/LSFD-CAD-Releases/releases/tag/v1.0.5.7).

1. Compila el ASI x86 y ejecuta las verificaciones pertinentes desde un checkout limpio.
2. Genera el modloader con `scripts/package-modloader.ps1` y los insumos autorizados. Verifica presencia del ASI y recursos. La variante privada queda en la distribución interna.
3. Prepara documentación y Changelog. Revisa derechos, credenciales y datos del paquete y de cada archivo del snapshot público. Actualiza los hashes aprobados antes de exportar.
4. Ejecuta `python scripts/sync-public-source.py <commit> --push` desde el repositorio privado para publicar el snapshot sobre la rama existente. La exportación valida el contenido aprobado y genera un commit con padre público.
5. Ejecuta `scripts/publish-cad-release.ps1` con el SHA-256 aprobado y un archivo de credencial aparte. El ASI extraído debe obtener HTTP 101, estado ONLINE y el snapshot como Observador desde un perfil limpio. Si se facilita una credencial de prueba, el gate también comprueba la compatibilidad con el acceso anterior. Una release nueva etiqueta el snapshot público. Verifica el enlace anónimo.
