param(
  [Parameter(Mandatory)][string]$Archive,
  [Parameter(Mandatory)][string]$CredentialFile,
  [switch]$LegacyLocation,
  [string]$SevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$archivePath = (Resolve-Path -LiteralPath $Archive).Path
$credential = (Resolve-Path -LiteralPath $CredentialFile).Path
$name = Split-Path -Leaf $credential
if ($name -notin 'member-pass.txt','cad-access-token.txt') {
  throw 'Use an already authorized member-pass.txt or cad-access-token.txt from the private distribution.'
}
$compiler = (Get-Item "$repo/dependencies/llvm-*/bin/i686-w64-mingw32-clang++.exe").FullName
$parent = (New-Item -ItemType Directory -Force "$repo/build/release-auth").FullName
$work = (New-Item -ItemType Directory (Join-Path $parent ([guid]::NewGuid().ToString('N')))).FullName
if (!$work.StartsWith($parent+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) {
  throw 'Release authentication staging path escaped its build directory.'
}
$originalLocalAppData = $env:LOCALAPPDATA
try {
  $env:LOCALAPPDATA = Join-Path $work LocalAppData
  $profile = (New-Item -ItemType Directory -Path "$env:LOCALAPPDATA/LSFD CAD" -Force).FullName
  & $SevenZip x $archivePath "-o$work" -y | Out-Null
  if ($LASTEXITCODE) { throw 'Cannot extract the release archive.' }
  $client = Join-Path $work 'modloader/LSFD CAD'
  $data = Join-Path $client 'LSFD_CAD'
  $asi = Join-Path $client 'LSFD_CAD.asi'
  if ((Get-FileHash -LiteralPath $asi).Hash -ne
      (Get-FileHash -LiteralPath "$repo/build/github/LSFD_CAD.asi").Hash) {
    throw 'The candidate archive does not contain the current Release x86 build.'
  }
  foreach ($privateName in 'config.ini','member-pass.txt','cad-access-token.txt') {
    if (Test-Path -LiteralPath (Join-Path $data $privateName)) {
      throw 'The public archive contains an installed private configuration or credential.'
    }
  }
  & $compiler -O2 -static -municode -std=c++17 "$repo/tests/release_auth_host.cpp" -o "$work/host.exe"
  if ($LASTEXITCODE) { throw 'Cannot build the standalone x86 authentication harness.' }
  Set-Content -LiteralPath (Join-Path $data 'config.ini') -Encoding ASCII -Value @(
    '[Connection]','[Notifications]','SoundEnabled=false')
  $log = Join-Path $client 'LSFD_CAD.log'
  & "$work/host.exe" $asi anonymous
  if ($LASTEXITCODE) { throw 'The clean public package did not pause for missing credentials.' }
  Remove-Item -LiteralPath $log
  $testPass = Join-Path $profile 'member-pass.txt'
  Set-Content -LiteralPath $testPass -Encoding ASCII -Value ('mfc1.' + ('a' * 134))
  & "$work/host.exe" $asi rejected
  if ($LASTEXITCODE) { throw 'Invalid pass did not stop automatic reconnect after HTTP 401.' }
  Remove-Item -LiteralPath $testPass
  $destination = if ($name -eq 'member-pass.txt' -and !$LegacyLocation) { $profile } else { $data }
  Copy-Item -LiteralPath $credential -Destination (Join-Path $destination $name)
  foreach ($attempt in 1,2) {
    Remove-Item -LiteralPath $log
    & "$work/host.exe" $asi authorized
    if ($LASTEXITCODE) { throw "Packaged ASI failed authenticated connection $attempt." }
  }
} finally {
  $env:LOCALAPPDATA = $originalLocalAppData
  Remove-Item -LiteralPath $work -Recurse -Force
}
