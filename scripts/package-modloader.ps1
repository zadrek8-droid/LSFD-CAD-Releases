param(
  [Parameter(Mandatory = $true)][string]$InstalledClient,
  [Parameter(Mandatory = $true)][string]$BassDll,
  [string]$Output = "",
  [switch]$Private,
  [string]$Engine11Config = "",
  [string]$Engine11Model = "",
  [string]$ApparatusAssets = "",
  [string]$WaterAssets = "",
  [string]$ApprovedWaterAudio = "",
  [string]$LocalFirela = "",
  [string]$SevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
if (!$Output) { $Output = Join-Path $repo 'FINAL' }
$Output = [IO.Path]::GetFullPath($Output)
if ($Private -and $env:CAD_ACCESS_TOKEN -cnotmatch '\A[a-fA-F0-9]{64}\z') {
  throw "A valid CAD_ACCESS_TOKEN must be supplied in the private build environment."
}
$client = Join-Path $Output 'modloader/LSFD CAD'
$data = Join-Path $client 'LSFD_CAD'
$source = Join-Path (Resolve-Path -LiteralPath $InstalledClient).Path 'LSFD_CAD'
$archive = Join-Path $Output 'modloader.7z'
$temporaryArchive = Join-Path $Output 'modloader.new.7z'
if (Test-Path -LiteralPath $client) {
  throw "Build the distribution in a clean worktree without an existing Mod Loader package."
}
$asi = Join-Path $repo 'build/github/LSFD_CAD.asi'
$versionMatch = Select-String -LiteralPath "$repo/client/version.h" -Pattern '^#define CAD_VERSION_STRING "(\d+\.\d+(?:\.\d+){0,2})"'
if (!$versionMatch) { throw "Cannot determine the CAD source version." }
$version = $versionMatch.Matches[0].Groups[1].Value
if ((Get-Item -LiteralPath $asi).VersionInfo.ProductVersion -ne $version) {
  throw "Compile the Release x86 version $version client first."
}
New-Item -ItemType Directory -Path "$data/lib" -Force | Out-Null
New-Item -ItemType Directory -Path "$data/Resources" -Force | Out-Null
foreach ($folder in 'Brand', 'Languages', 'Radio', 'Sounds') {
  Copy-Item -LiteralPath "$source/Resources/$folder" -Destination "$data/Resources" -Recurse
}
Copy-Item -LiteralPath "$repo/client/resources/MDT" -Destination "$data/Resources" -Recurse
if ([version]$version -ge [version]'1.7.0') {
  if (!$WaterAssets) { $WaterAssets = Join-Path $source 'Resources/WaterFX' }
  $target = Join-Path $data 'Resources/WaterFX'
  New-Item -ItemType Directory -Path $target -Force | Out-Null
  $rows = @(Get-Content -LiteralPath "$repo/scripts/waterfx.sha256")
  if ($rows.Count -ne 16) { throw 'Incomplete WaterFX asset manifest.' }
  foreach ($line in $rows) {
    if ($line -cnotmatch '^([a-f0-9]{64})  ([a-z_]+\.(?:dds|json|wfx))$') { throw 'Invalid WaterFX row.' }
    $digest = $Matches[1]
    $src = Join-Path $WaterAssets $Matches[2]
    if ((Get-FileHash -LiteralPath $src).Hash -ne $digest) { throw "WaterFX mismatch in $src" }
    Copy-Item -LiteralPath $src -Destination $target
  }
  if (!$ApprovedWaterAudio -and [version]$version -ge [version]'1.10.1') {
    $ApprovedWaterAudio = Join-Path $WaterAssets 'water-flow.wav'
  }
  if ($ApprovedWaterAudio) {
    $expectedAudio = '16210a5b7edacee77ae13684e5d5a8ea113e80703bf5464f95815d34d264799f'
    if ((Get-FileHash -LiteralPath $ApprovedWaterAudio).Hash -ne $expectedAudio) {
      throw 'Unreviewed WaterFX audio.'
    }
    Copy-Item -LiteralPath $ApprovedWaterAudio -Destination (Join-Path $target 'water-flow.wav')
  }
  if ([version]$version -ge [version]'1.7.7') {
    Copy-Item -LiteralPath "$repo/client/resources/waterfx-transform.defaults.json" -Destination $target
  }
  if ([version]$version -ge [version]'1.7.2') {
    $originals = @{
      'lsfd_hose_ribbed.dff' = '2cd3ad3b3cc51b254810801c86c287a229b1a20430e525a8c5e92a0b6d155f21'
      'lsfd_hose_ribbed.txd' = '95bc998b3053a6a176628e580335a54ae1454a8faf3d993ed331b96bfee77589'
    }
    foreach ($name in $originals.Keys) {
      $path = Join-Path $WaterAssets $name
      if ((Get-FileHash -LiteralPath $path).Hash -ne $originals[$name]) {
        throw "Unapproved WaterFX model asset $name"
      }
      Copy-Item -LiteralPath $path -Destination $target
    }
  }
  Copy-Item -LiteralPath "$repo/docs/IRI_SYSTEM.md","$repo/docs/release-v$version.md" -Destination $client
  Rename-Item -LiteralPath "$client/release-v$version.md" -NewName 'INSTALLATION.md'
}
foreach ($asset in 'overview.raw', 'radar.dxt') {
  Copy-Item -LiteralPath "$source/$asset" -Destination $data
}
Copy-Item -LiteralPath $BassDll -Destination "$data/lib/lsfd_bass.dll"
Copy-Item -LiteralPath $asi -Destination $client
$installNotes = "$repo/docs/release-v$version.md"
if (Test-Path -LiteralPath $installNotes -PathType Leaf) {
  if ([version]$version -ge [version]'1.7.0') {
    Copy-Item -LiteralPath "$repo/docs/release-v1.5.1.md" -Destination "$client/APPARATUS.md"
  } else { Copy-Item -LiteralPath $installNotes -Destination "$client/APPARATUS.md" }
  Copy-Item -LiteralPath "$repo/PUMP_SYSTEM_GUIDE.md" -Destination $client
}
if ([version]$version -ge [version]'1.5.0') {
  Copy-Item -LiteralPath "$repo/docs/ARTICULATED_DRIVING.md","$repo/CHANGELOG.md" -Destination $client
}
$configFile = if ($Private) { 'config.ini' } else { 'config.defaults.ini' }
Copy-Item -LiteralPath "$repo/client/config.example.ini" -Destination (Join-Path $data $configFile)

if ($Private) {
  [IO.File]::WriteAllText((Join-Path $data 'cad-access-token.txt'),
      $env:CAD_ACCESS_TOKEN, [Text.Encoding]::ASCII)
}

if ($Engine11Config) {
  $configPath = (Resolve-Path -LiteralPath $Engine11Config).Path
  $engine11 = Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json
  foreach ($name in 'light_night', 'light_night2', 'light_night3', 'light_night4', 'light_night5') {
    if ($null -eq $engine11.lights.$name.corona.color -or $engine11.lights.$name.corona.size -ne 0) {
      throw "Engine 11 configuration is missing the cab lamp profile for $name."
    }
  }
  $engine11Folder = Join-Path $Output 'modloader/LSFD Engine 11'
  New-Item -ItemType Directory -Path $engine11Folder -Force | Out-Null
  Copy-Item -LiteralPath $configPath -Destination (Join-Path $engine11Folder '407.jsonc')
}

$apparatusData=Join-Path $data 'Resources/Apparatus'
$art = if ($ApparatusAssets) { (Resolve-Path -LiteralPath $ApparatusAssets).Path } else {
  Join-Path $source 'Resources/Apparatus'
}
New-Item -ItemType Directory -Path "$apparatusData/Sounds" -Force | Out-Null
Copy-Item -LiteralPath "$repo/client/resources/Apparatus/Fonts" -Destination $apparatusData -Recurse
$renders = Join-Path $art 'Blender407'
if (!(Test-Path -LiteralPath "$renders/firetruck-407.json" -PathType Leaf)) {
  throw "Generate the Blender407 distribution assets before packaging."
}
Copy-Item -LiteralPath $renders -Destination $apparatusData -Recurse
if ([version]$version -ge [version]'1.1.0') {
  $aerial = Join-Path $art 'Blender544'
  if (!(Test-Path -LiteralPath "$aerial/tiller-544.json" -PathType Leaf)) {
    throw "Generate the Blender544 console resources before packaging."
  }
  Copy-Item -LiteralPath $aerial -Destination $apparatusData -Recurse
}
Copy-Item -LiteralPath "$repo/client/resources/Apparatus/Guide" -Destination $apparatusData -Recurse
foreach ($file in 'engine.json','truck.json','gauges.bgra','hydraulic.wav') {
  $legacy = Join-Path $source "Resources/Apparatus/$file"
  if (Test-Path -LiteralPath $legacy -PathType Leaf) {
    Copy-Item -LiteralPath $legacy -Destination $apparatusData
  }
}
$pumpSound = Join-Path $source 'Resources/Apparatus/Sounds/pump.wav'
if (!(Test-Path -LiteralPath $pumpSound -PathType Leaf)) {
  $pumpSound = Join-Path $source 'Resources/Apparatus/pump.wav'
}
Copy-Item -LiteralPath $pumpSound -Destination "$apparatusData/Sounds/pump.wav"
$modelRoot=Split-Path -Parent (Resolve-Path -LiteralPath $InstalledClient).Path
$engineSource = if ($Engine11Model) { (Resolve-Path -LiteralPath $Engine11Model).Path } else {
  Join-Path $modelRoot 'LSFD Engine 11'
}
$engineTarget = Join-Path $Output 'modloader/LSFD Engine 11'
New-Item -ItemType Directory -Path $engineTarget -Force | Out-Null
foreach ($ext in 'dff','txd') {
  Copy-Item -LiteralPath "$engineSource/firetruk.$ext" -Destination $engineTarget
}
$truck = Join-Path $modelRoot 'LSFD Truck 11'
if ($LocalFirela) {
  $firelaSource = (Resolve-Path -LiteralPath $LocalFirela).Path
  $firelaTarget = Join-Path $Output 'modloader/LSFD Truck 11'
  New-Item -ItemType Directory -Path $firelaTarget -Force | Out-Null
  foreach ($ext in 'dff','txd') {
    Copy-Item -LiteralPath "$firelaSource/firela.$ext" -Destination $firelaTarget
  }
} elseif (Test-Path -LiteralPath $truck -PathType Container) {
  Copy-Item -LiteralPath $truck -Destination (Join-Path $Output 'modloader') -Recurse
}
$radio = Join-Path $data 'Resources/Radio'
$manifest = Get-Content -LiteralPath "$radio/voice_manifest.json" -Raw | ConvertFrom-Json
foreach ($asset in $manifest.files) {
  if (!(Test-Path -LiteralPath "$radio/$asset" -PathType Leaf)) {
    throw "Missing voice resource $asset"
  }
}
foreach ($file in 'radio_channels.json', 'radio_recognition.json', 'radio_units.json', 'speech.json') {
  Copy-Item -LiteralPath "$repo/shared/radio/$file" -Destination "$radio/Config/$file"
}
$notice = Join-Path $client 'BASS-NOTICE.txt'
@"
BASS 2.4 by Un4seen Developments. Included for the non-commercial LSFD CAD.
See https://www.un4seen.com/bass.html for licensing and documentation.
"@ | Set-Content -LiteralPath $notice -Encoding ASCII
$notices = @("$repo/docs/licenses/ModelExtras.txt",
             "$repo/dependencies/imgui-1.91.9b/LICENSE.txt",
             "$repo/dependencies/minhook-1.3.4/LICENSE.txt",
             "$repo/dependencies/json.LICENSE")
$notices | ForEach-Object { Get-Content -LiteralPath $_ -Raw } |
  Set-Content -LiteralPath "$client/THIRD_PARTY_NOTICES.txt" -Encoding UTF8
Push-Location -LiteralPath $Output
try {
  & $SevenZip a -t7z -mx=5 $temporaryArchive modloader
  if ($LASTEXITCODE) { throw "7-Zip failed to create the package." }
  & $SevenZip t $temporaryArchive
  if ($LASTEXITCODE) { throw "7-Zip package integrity check failed." }
  Move-Item -LiteralPath $temporaryArchive -Destination $archive
} finally {
  Pop-Location
}
