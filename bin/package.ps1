# Builds a distributable folder and ZIP of Model Shots.
# Usage (PowerShell, from the project root):
#   .\bin\package.ps1
#   .\bin\package.ps1 -F3dDir D:\Tools\F3D\F3D-4.0.1-Windows-x86_64
# Requires a finished build: cmake --build --preset msvc-release
param(
    [string]$QtDir = 'D:\Qt\6.8.3\msvc2022_64',
    # Optional: folder of unpacked F3D (the one that contains bin\f3d.exe).
    # If given, it is copied into the package as f3d\ so the app finds f3d\bin\f3d.exe.
    [string]$F3dDir = ''
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\msvc-release\ModelShots.exe'
$iniExample = Join-Path $root 'config.ini.example'
$windeploy = Join-Path $QtDir 'bin\windeployqt.exe'

if (-not (Test-Path $exe)) {
    Write-Error "Not built yet: $exe not found. Build first: cmake --preset msvc-release ; cmake --build --preset msvc-release"
}
if (-not (Test-Path $windeploy)) {
    Write-Error "windeployqt.exe not found at $windeploy. Check the -QtDir parameter."
}
if ($F3dDir -and -not (Test-Path (Join-Path $F3dDir 'bin\f3d.exe'))) {
    Write-Error "bin\f3d.exe not found inside -F3dDir ($F3dDir)."
}

# Read the version from project(... VERSION x.y.z ...) in CMakeLists.txt.
$cmakeText = Get-Content -Raw (Join-Path $root 'CMakeLists.txt')
if ($cmakeText -match 'project\s*\([^)]*?VERSION\s+([0-9][0-9.]*)') {
    $version = $Matches[1]
} else {
    Write-Error 'No VERSION found in project() of CMakeLists.txt.'
}

$dist = Join-Path $root 'dist'
$pkg = Join-Path $dist 'ModelShots'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
if (Test-Path $pkg) { Remove-Item -Recurse -Force $pkg }
New-Item -ItemType Directory -Path $pkg | Out-Null

Copy-Item $exe $pkg
Copy-Item $iniExample (Join-Path $pkg 'config.ini')

& $windeploy --release --no-translations --compiler-runtime (Join-Path $pkg 'ModelShots.exe')
if ($LASTEXITCODE -ne 0) { Write-Error "windeployqt failed with exit code $LASTEXITCODE." }

if ($F3dDir) {
    Copy-Item -Recurse -Force $F3dDir (Join-Path $pkg 'f3d')
}

# Never overwrite an existing archive: ModelShots-<v>.zip, then -2, -3, ...
$zip = Join-Path $dist "ModelShots-$version.zip"
$n = 2
while (Test-Path $zip) {
    $zip = Join-Path $dist "ModelShots-$version-$n.zip"
    $n++
}
Compress-Archive -Path $pkg -DestinationPath $zip
Write-Host "Package folder: $pkg"
Write-Host "ZIP: $zip"
