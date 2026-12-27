$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot/..
$compiler = (Get-Item dependencies/llvm-*/bin/i686-w64-mingw32-clang++.exe).FullName
New-Item -ItemType Directory -Force build/api-tests | Out-Null
& $compiler -O2 -static -std=c++17 -D_WIN32_WINNT=0x0A00 -Idependencies tests/api_manager.cpp -lwinhttp -o build/api-tests/api_manager_test.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$fixture = Start-Process node.exe -ArgumentList 'tests/api_fixture.js','0' -WindowStyle Hidden -RedirectStandardOutput build/api-tests/port.log -PassThru
try {
  for ($attempt = 0; $attempt -lt 40; $attempt++) {
    $port = Get-Content build/api-tests/port.log | Select-Object -First 1
    if ($port) { break }
    Start-Sleep -Milliseconds 100
  }
  if (!$port) { throw "HTTP fixture did not start" }
  & ./build/api-tests/api_manager_test.exe $port
  if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally {
  Stop-Process -Id $fixture.Id -ErrorAction SilentlyContinue
}


& $compiler -O2 -static -std=c++17 -D_WIN32_WINNT=0x0A00 -Idependencies tests/api_websocket.cpp -lwinhttp -liphlpapi -lws2_32 -lwinmm -lshell32 -o build/api-tests/api_websocket_test.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$fixture = Start-Process node.exe -ArgumentList 'tests/api_websocket_fixture.js' -WindowStyle Hidden -RedirectStandardOutput build/api-tests/ws-port.log -PassThru
try {
  $port = $null
  for ($attempt = 0; $attempt -lt 40; $attempt++) {
    $port = Get-Content build/api-tests/ws-port.log | Select-Object -First 1
    if ($port) { break }
    Start-Sleep -Milliseconds 100
  }
  if (!$port) { throw "WebSocket fixture did not start. Run npm ci in server." }
  & ./build/api-tests/api_websocket_test.exe $port
  exit $LASTEXITCODE
} finally {
  Stop-Process -Id $fixture.Id -ErrorAction SilentlyContinue
}
