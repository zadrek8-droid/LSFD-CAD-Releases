$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$objectDir="build/github/index32"
New-Item -ItemType Directory -Force $objectDir | Out-Null
$cc=(Get-Item dependencies/llvm-*/bin/i686-w64-mingw32-clang.exe).FullName
$cpp=$cc.Replace('clang.exe','clang++.exe')
$i="dependencies/imgui-1.91.9b"
$m="dependencies/minhook-1.3.4"
$flags=@("-O2","-static","-I$i","-I$i/backends","-I$m/include","-Idependencies","-D_WIN32_WINNT=0x0A00","-DImDrawIdx=unsigned")
foreach($f in "$m/src/buffer.c","$m/src/hook.c","$m/src/trampoline.c","$m/src/hde/hde32.c","$i/misc/cpp/imgui_stdlib.cpp","$i/imgui.cpp","$i/imgui_tables.cpp","$i/imgui_widgets.cpp","$i/imgui_draw.cpp","$i/backends/imgui_impl_dx9.cpp","$i/backends/imgui_impl_win32.cpp"){
$o="$objectDir/"+[IO.Path]::GetFileName($f)+".o"
if(!(Test-Path $o)){& $cc @flags -c $f -o $o;if($LASTEXITCODE){exit 1}}
}
$commit = & git rev-parse --verify 'HEAD^{commit}'
if ($LASTEXITCODE -or $commit -notmatch '^[a-f0-9]{40}$' -or $commit -match '^0{40}$') {
  throw 'A valid Git commit is required for the ASI build identity.'
}
$buildInfo = Join-Path (Resolve-Path $objectDir).Path 'build_commit.h'
Set-Content -LiteralPath $buildInfo -Encoding ASCII -Value ('#define CAD_BUILD_COMMIT "' + $commit + '"')
$windres=$cc.Replace('clang.exe','windres.exe')
& $windres -i client/version.rc -o "$objectDir/version-res.o" -O coff
if($LASTEXITCODE){exit 1}
& $cpp @flags -std=c++17 -include "$buildInfo" -shared client/main.cpp (Get-ChildItem "$objectDir/*.o").FullName -o build/github/LSFD_CAD.asi -ld3d9 -lgdi32 -limm32 -ldwmapi -lwinhttp -liphlpapi -lws2_32 -lwinmm -lshell32 -lwindowscodecs -lole32 -luuid -s
if($LASTEXITCODE){exit 1}
