# Compilación

En Windows, prepara `dependencies` con LLVM MinGW que incluya `i686-w64-mingw32-clang` y `windres`, ImGui 1.91.9b (incluidos backends Win32/DX9), MinHook 1.3.4 y el header único nlohmann/json como `dependencies/json.hpp`. Conserva los directorios que requiere `build.ps1`.

```powershell
.\build.ps1
```

El artefacto x86 queda en `build/github/LSFD_CAD.asi`. Para una compilación limpia parte de un checkout nuevo. El servicio MFC requiere Node.js 24 y usa el lockfile del servidor.

```powershell
cd server
npm ci
npm run build
npm test
npm run check
```

Las herramientas de recursos requieren Python, Blender con DragonFF y, para los scripts `.mjs`, Node.js. La compilación y la distribución son pasos independientes. Consulta [Resource System](RESOURCE_SYSTEM.md) para los insumos de empaquetado.
