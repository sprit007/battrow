# SPDX-License-Identifier: GPL-3.0-only
# Packages an already built and verified Windows v1.0.0 executable.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$exe = Join-Path $root 'build\BattRow.exe'
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Build BattRow first using build.cmd.' }
if ((Get-Item -LiteralPath $exe).VersionInfo.FileVersion -ne '1.0.0') { throw 'Expected a BattRow v1.0.0 build.' }
$dist = Join-Path $root 'dist'
$name = 'BattRow-1.0.0-Windows-x64-portable'
$stage = Join-Path $dist $name
$zip = Join-Path $dist ($name + '.zip')
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $zip)) { throw 'Package already exists. Move old staging/archive files before repackaging.' }
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item -LiteralPath $exe -Destination $stage
foreach ($nameToCopy in @('README.md','LICENSE.txt','SOURCES.md','SECURITY.md','CHANGELOG.md','docs','assets')) {
    Copy-Item -LiteralPath (Join-Path $root $nameToCopy) -Destination $stage -Recurse
}
$sha = (Get-FileHash -LiteralPath (Join-Path $stage 'BattRow.exe') -Algorithm SHA256).Hash.ToLowerInvariant()
"$sha  BattRow.exe" | Set-Content -LiteralPath (Join-Path $stage 'SHA256SUMS.txt') -Encoding ASCII
Compress-Archive -LiteralPath $stage -DestinationPath $zip
$archiveHash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
"$archiveHash  $([IO.Path]::GetFileName($zip))" | Set-Content -LiteralPath (Join-Path $dist 'SHA256SUMS.txt') -Encoding ASCII
Write-Host "Portable archive: $zip"
Write-Host "Executable SHA256: $sha"
Write-Host "Archive SHA256: $archiveHash"
