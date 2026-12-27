$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
$cc = (Get-Item dependencies/llvm-*/bin/i686-w64-mingw32-clang++.exe).FullName
$i = 'dependencies/imgui-1.91.9b'
$m = 'dependencies/minhook-1.3.4'
$flags = @('-std=c++17','-static','-UNDEBUG',"-I$i","-I$i/backends","-I$m/include",'-Idependencies','-D_WIN32_WINNT=0x0A00')
if (!(Test-Path build/github/hook.c.o)) {
  & "$PSScriptRoot/../build.ps1"
  if ($LASTEXITCODE) { exit $LASTEXITCODE }
}
$objects = @('buffer.c','hook.c','trampoline.c','hde32.c','imgui_stdlib.cpp','imgui_impl_win32.cpp','imgui_impl_dx9.cpp') |
  ForEach-Object { "build/github/$_.o" }
& $cc @flags -DIMGUI_ENABLE_TEST_ENGINE tests/mdt_interaction.cpp "$i/imgui.cpp" "$i/imgui_draw.cpp" "$i/imgui_widgets.cpp" "$i/imgui_tables.cpp" @objects -o build/mdt_interaction.exe -ld3d9 -lgdi32 -limm32 -ldwmapi -lwinhttp -liphlpapi -lws2_32 -lwinmm -lshell32 -lwindowscodecs -lole32 -luuid
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& build/mdt_interaction.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$core = @('imgui.cpp','imgui_draw.cpp','imgui_widgets.cpp','imgui_tables.cpp') |
  ForEach-Object { "build/github/$_.o" }
& $cc @flags tests/mdt_preview_dx9.cpp @core @objects -o build/mdt_hotfix_dx9.exe -ld3d9 -lgdi32 -limm32 -ldwmapi -lwinhttp -liphlpapi -lws2_32 -lwinmm -lshell32 -lwindowscodecs -lole32 -luuid
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& build/mdt_hotfix_dx9.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $cc @flags tests/radio06.cpp -o build/radio06.exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& build/radio06.exe
exit $LASTEXITCODE
