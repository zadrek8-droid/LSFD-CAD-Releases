@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist "database\pin.json" (
 echo Ejecuta SET_DISPATCHER_PIN.bat primero.
 goto failed
)
if not exist "node_modules\ws\package.json" goto install
if exist "node_modules\zod\package.json" goto launch
:install
call npm ci --omit=dev
if errorlevel 1 goto failed
:launch
node "dist\server.js"
if errorlevel 1 goto failed
popd
exit /b 0
:failed
popd
if not defined LSFD_NO_PAUSE pause
exit /b 1
