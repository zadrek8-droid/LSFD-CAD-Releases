param(
  [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+(?:\.\d+)?$')][string]$Version,
  [ValidatePattern('^[0-9a-fA-F]{64}$')][string]$ReviewedSha256,
  [string]$NotesFile,
  [string]$CredentialFile,
  [string]$Distribution,
  [switch]$PackageOnly,
  [string]$SevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
)
$ErrorActionPreference = 'Stop'
if (!$Distribution) { $Distribution = Join-Path $PSScriptRoot '../FINAL/modloader' }
$distributionRoot = (Resolve-Path -LiteralPath $Distribution).Path
if ((Split-Path -Leaf $distributionRoot) -ne 'modloader') { throw 'Expected a modloader directory.' }
$output = Split-Path -Parent $distributionRoot
$displayVersion = if ($Version -in '1.1.0','1.5.0') { $Version.Substring(0,$Version.Length-2) } else { $Version }
$asset = "LSFD-CAD-V$displayVersion.7z"
$package = Join-Path $output $asset
$client = Join-Path $distributionRoot 'LSFD CAD'
$data = Join-Path $client 'LSFD_CAD'
$asi = Join-Path $client 'LSFD_CAD.asi'
if ((Get-Item -LiteralPath $asi).VersionInfo.ProductVersion -ne $Version) {
  throw "The installed ASI must be version $Version."
}
foreach ($required in @('config.defaults.ini','lib/lsfd_bass.dll','Resources/Apparatus/Blender407/firetruck-407.json',
    'Resources/Apparatus/Guide/manual.json','Resources/Apparatus/Guide/training.json',
    'Resources/Radio/voice_manifest.json','Resources/MDT/ShareTechMono-Regular.ttf')) {
  if (!(Test-Path -LiteralPath (Join-Path $data $required) -PathType Leaf)) {
    throw "Missing distribution resource $required."
  }
}
if ([version]$Version -ge [version]'1.1.0') {
  $aerial = Join-Path $data 'Resources/Apparatus/Blender544'
  $profile = Get-Content -LiteralPath "$aerial/tiller-544.json" -Raw | ConvertFrom-Json
  $requiredFrames = @('base.png')
  foreach ($control in $profile.controls.PSObject.Properties) {
    for ($index = 0; $index -lt $control.Value.count; $index++) {
      $requiredFrames += "$($control.Name)-$index.png"
    }
  }
  foreach ($frame in $requiredFrames) {
    if (!(Test-Path -LiteralPath (Join-Path $aerial $frame) -PathType Leaf)) {
      throw "Missing Tiller console sprite $frame."
    }
  }
}
if ([version]$Version -ge [version]'1.7.0') {
  $folder = Join-Path $data 'Resources/WaterFX'
  foreach ($record in Get-Content -LiteralPath "$PSScriptRoot/waterfx.sha256") {
    $digest,$file = $record -split '  ',2
    if ((Get-FileHash -LiteralPath (Join-Path $folder $file)).Hash -ne $digest) {
      throw "Unapproved WaterFX asset $file"
    }
  }
}
if ([version]$Version -ge [version]'1.7.2') {
  foreach ($name in 'lsfd_hose_ribbed.dff','lsfd_hose_ribbed.txd') {
    if (!(Test-Path -LiteralPath (Join-Path $folder $name) -PathType Leaf)) {
      throw "Missing WaterFX model asset $name"
    }
  }
}
if ([version]$Version -ge [version]'1.10.1') {
  $audio = Join-Path $folder 'water-flow.wav'
  if (!(Test-Path -LiteralPath $audio -PathType Leaf) -or
      (Get-FileHash -LiteralPath $audio).Hash -ne '16210a5b7edacee77ae13684e5d5a8ea113e80703bf5464f95815d34d264799f') {
    throw 'Missing or unapproved WaterFX loop.'
  }
  if (!(Test-Path -LiteralPath (Join-Path $folder 'waterfx-transform.defaults.json') -PathType Leaf)) {
    throw 'Missing WaterFX transform defaults.'
  }
}
$excluded = '(?i)(?:^|[\\/])(?:member-pass[^\\/]*|cad-access-token[^\\/]*|\.env[^\\/]*|logs?|cache|__pycache__|\.git|node_modules|crashdumps?)(?:[\\/]|$)|\.(?:blend\d?|log|tmp|bak|dmp|pdb|key|pem|pfx|cpp|ps1|py|sqlite(?:-wal|-shm)?|db)$'
$files = @(Get-ChildItem -LiteralPath $distributionRoot -File -Recurse -Force |
  Where-Object {
    $path = $_.FullName.Substring($distributionRoot.Length)
    $path -notmatch '(?i)[\\/]config\.ini$' -and $path -notmatch $excluded -and $path -notmatch '(?i)^[\\/]LSFD Truck 11[\\/].*\.(?:dff|txd)$'
  })
foreach ($assetFile in 'firetruk.dff','firetruk.txd') {
  if (!(Test-Path -LiteralPath (Join-Path $distributionRoot "LSFD Engine 11/$assetFile") -PathType Leaf)) {
    throw "Missing authorized Engine 11 asset $assetFile."
  }
}
$config = Get-Content -LiteralPath (Join-Path $data 'config.defaults.ini') -Raw
if ($config -match '(?im)^[ \t]*(?:AccessToken|Password|MemberPass|Pin|ApiKey)[ \t]*=[ \t]*[^\s;#]' -or
    $config -match '(?im)^[ \t]*[^=\r\n]+[ \t]*=[ \t]*(?:[a-z]:[\\/]|\\\\)') {
  throw 'The distribution configuration contains a private value or a machine-specific path.'
}
$relative = @($files | ForEach-Object { $_.FullName.Substring($output.Length+1) })
if ($PackageOnly) {
  if (Test-Path -LiteralPath $package) { throw "Package already exists: $package" }
  $list = [IO.Path]::GetTempFileName()
  try {
    [IO.File]::WriteAllLines($list,$relative,[Text.UTF8Encoding]::new($false))
    Push-Location -LiteralPath $output
    try {
      & $SevenZip a -t7z -mx=5 -scsUTF-8 $package "@$list" | Out-Null
      if ($LASTEXITCODE) { throw '7-Zip failed to create the distribution.' }
    } finally { Pop-Location }
  } finally { Remove-Item -LiteralPath $list }
}
& $SevenZip t $package | Out-Null
if ($LASTEXITCODE) { throw 'Archive integrity check failed.' }
$listing = & $SevenZip l -slt $package
if ($LASTEXITCODE) { throw 'Cannot list archive.' }
$paths = @($listing | Where-Object { $_ -like 'Path = *' } | Select-Object -Skip 1 |
  ForEach-Object { $_.Substring(7).Replace('/','\') })
if (Compare-Object ($relative | Sort-Object) ($paths | Sort-Object)) {
  throw 'Archive contents differ from the complete distribution file list.'
}
$hash = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash
if ($PackageOnly) {
  Write-Output $hash
  return
}
if (!$NotesFile -or !$ReviewedSha256 -or $hash -ne $ReviewedSha256) {
  throw 'Provide the release notes and SHA-256 reviewed for public redistribution.'
}
& "$PSScriptRoot/test-cad-release-auth.ps1" -Archive $package -CredentialFile $CredentialFile -SevenZip $SevenZip
$notes = (Resolve-Path -LiteralPath $NotesFile).Path
$repo = 'zadrek8-droid/LSFD-CAD-Releases'
$visibility = & gh repo view $repo --json visibility --jq .visibility
if ($LASTEXITCODE -or $visibility -ne 'PUBLIC') { throw "Cannot verify the existing public release repository." }
$publicCommit = & gh api "repos/$repo/commits/main" --jq .sha
if ($LASTEXITCODE -or $publicCommit -notmatch '^[0-9a-f]{40}$') { throw 'Cannot resolve the public source branch.' }
$publishedVersion = & gh api "repos/$repo/contents/client/version.h?ref=$publicCommit" --jq .content
if ($LASTEXITCODE) { throw 'Synchronize the reviewed source first.' }
$header = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String(($publishedVersion -join '')))
if ($header -notmatch ('(?m)^#define CAD_VERSION_STRING "' + [regex]::Escape($Version) + '"\s*$')) {
  throw 'The public source version must match the compiled ASI.'
}
$previousPreference = $ErrorActionPreference
try {
  $ErrorActionPreference = 'Continue'
  & gh release view "v$displayVersion" --repo $repo --json tagName 2>$null | Out-Null
  $releaseExists = $LASTEXITCODE -eq 0
} finally {
  $ErrorActionPreference = $previousPreference
}
if (!$releaseExists) {
  & gh release create "v$displayVersion" $package --repo $repo --target $publicCommit --title "LSFD CAD V$displayVersion" --notes-file $notes
} else {
  & gh release upload "v$displayVersion" $package --repo $repo
}
if ($LASTEXITCODE) { throw 'GitHub release upload failed.' }
$download = "https://github.com/$repo/releases/download/v$displayVersion/$asset"
$public = Invoke-WebRequest -UseBasicParsing -Method Head -Uri $download
if ($public.StatusCode -ne 200) { throw 'Anonymous download could not be verified.' }
$download
