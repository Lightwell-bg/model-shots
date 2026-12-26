# Builds a distributable folder and ZIP of Model Shots.
# Usage (PowerShell, from the project root):
#   .\bin\package.ps1                      (F3D from the pinned default folder)
#   .\bin\package.ps1 -F3dDir <F3D folder>  (folder that contains bin\f3d.exe)
#   .\bin\package.ps1 -NoF3d               (package without F3D; the user must point to f3d.exe)
#   .\bin\package.ps1 -Release             (ZIP named dist\ModelShots-<version>-win64.zip; fails if it exists)
# Requires a finished build: cmake --build --preset msvc-release
param(
    [string]$QtDir = 'D:\Qt\6.8.3\msvc2022_64',
    # Folder of unpacked F3D (the one that contains bin\f3d.exe), copied into the package
    # as f3d\ so the app finds f3d\bin\f3d.exe. Included by default.
    [string]$F3dDir = 'D:\Tools\F3D\F3D-4.0.1-Windows-x86_64',
    [switch]$NoF3d,
    # Release archive: fixed name ModelShots-<version>-win64.zip, never renumbered.
    [switch]$Release
)

$ErrorActionPreference = 'Stop'
if ($NoF3d) { $F3dDir = '' }

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\msvc-release\ModelShots.exe'
$iniExample = Join-Path $root 'config.ini.example'
$windeploy = Join-Path $QtDir 'bin\windeployqt.exe'

# Concrete paths are always passed as -LiteralPath: [brackets] in a folder name are not wildcards.
if (-not (Test-Path -LiteralPath $exe)) {
    Write-Error "Not built yet: $exe not found. Build first: cmake --preset msvc-release ; cmake --build --preset msvc-release"
}
if (-not (Test-Path -LiteralPath $windeploy)) {
    Write-Error "windeployqt.exe not found at $windeploy. Check the -QtDir parameter."
}
if ($F3dDir -and -not (Test-Path -LiteralPath (Join-Path $F3dDir 'bin\f3d.exe'))) {
    Write-Error "bin\f3d.exe not found inside -F3dDir ($F3dDir). Pass the right -F3dDir or -NoF3d."
}

# Read the version from project(... VERSION x.y.z ...) in CMakeLists.txt.
$cmakeText = Get-Content -Raw -LiteralPath (Join-Path $root 'CMakeLists.txt')
if ($cmakeText -match 'project\s*\([^)]*?VERSION\s+([0-9][0-9.]*)') {
    $version = $Matches[1]
} else {
    Write-Error 'No VERSION found in project() of CMakeLists.txt.'
}

$dist = Join-Path $root 'dist'
$pkg = Join-Path $dist 'ModelShots'

# Fail early (before touching the package folder) if the release archive already exists.
if ($Release) {
    $releaseZip = Join-Path $dist "ModelShots-$version-win64.zip"
    if (Test-Path -LiteralPath $releaseZip) {
        Write-Error "Release archive already exists: $releaseZip. Delete it or bump the version in CMakeLists.txt."
    }
}
[void][IO.Directory]::CreateDirectory($dist)
# The Word user guides ship in the package root; check before anything is deleted.
$guides = 'Model_Shots_User_Guide_RU.docx', 'Model_Shots_User_Guide_EN.docx'
foreach ($name in $guides) {
    if (-not (Test-Path -LiteralPath (Join-Path $root "docs\$name"))) {
        Write-Error "User guide not found: docs\$name. Generate it: python tools\make_user_guide.py --update-toc"
    }
}
# Refuse before deleting anything if a program from the package folder is running:
# a partial delete would leave a broken folder behind.
$pkgPrefix = [IO.Path]::GetFullPath($pkg).TrimEnd('\') + '\'
$running = Get-Process -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -and $_.Path.StartsWith($pkgPrefix, [StringComparison]::OrdinalIgnoreCase) }
if ($running) {
    $list = ($running | ForEach-Object { "$($_.ProcessName) (pid $($_.Id))" }) -join ', '
    Write-Error "Close the programs running from $pkg first: $list"
}
if (Test-Path -LiteralPath $pkg) { Remove-Item -Recurse -Force -LiteralPath $pkg }
[void][IO.Directory]::CreateDirectory($pkg)

Copy-Item -LiteralPath $exe -Destination $pkg
Copy-Item -LiteralPath $iniExample -Destination (Join-Path $pkg 'config.ini')

& $windeploy --release --no-translations --compiler-runtime (Join-Path $pkg 'ModelShots.exe')
if ($LASTEXITCODE -ne 0) { Write-Error "windeployqt failed with exit code $LASTEXITCODE." }
# Outside the developer shell windeployqt only warns and silently leaves these files out.
foreach ($name in 'vc_redist.x64.exe', 'dxcompiler.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $pkg $name))) {
        Write-Error "$name is missing from the package. Run this script from the VS developer PowerShell (Launch-VsDevShell.ps1, see README.md)."
    }
}

if ($F3dDir) {
    Copy-Item -Recurse -Force -LiteralPath $F3dDir -Destination (Join-Path $pkg 'f3d')
}

# Licences and the user-facing README.txt (UTF-8 with BOM so Notepad shows Cyrillic correctly).
foreach ($name in 'LICENSE', 'THIRD_PARTY_NOTICES.md') {
    Copy-Item -LiteralPath (Join-Path $root $name) -Destination $pkg
}
Copy-Item -Recurse -Force -LiteralPath (Join-Path $root 'licenses') -Destination (Join-Path $pkg 'licenses')
foreach ($name in $guides) {
    Copy-Item -LiteralPath (Join-Path $root "docs\$name") -Destination $pkg
}
$readmeText = [IO.File]::ReadAllText((Join-Path $root 'res\README_package.txt'), [Text.Encoding]::UTF8)
$readmeText = $readmeText.Replace('@VERSION@', $version)
[IO.File]::WriteAllText((Join-Path $pkg 'README.txt'), $readmeText, (New-Object Text.UTF8Encoding($true)))

if ($Release) {
    $zip = $releaseZip
} else {
    # Never overwrite an existing archive: ModelShots-<v>.zip, then -2, -3, ...
    $zip = Join-Path $dist "ModelShots-$version.zip"
    $n = 2
    while (Test-Path -LiteralPath $zip) {
        $zip = Join-Path $dist "ModelShots-$version-$n.zip"
        $n++
    }
}
# Build the ZIP by hand: Windows PowerShell 5.1 Compress-Archive writes backslashes into entry
# names, which non-Windows unzip tools mishandle. Entries are ModelShots/<relative path>.
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$pkgFull = [IO.Path]::GetFullPath($pkg).TrimEnd('\') + '\'
# Write to "<zip>.partial", validate, then move to the final name: a failed run must never leave
# a partial archive under the final name (it would block the next -Release).
$partial = "$zip.partial"
if (Test-Path -LiteralPath $partial) { Remove-Item -Force -LiteralPath $partial }
$files = @(Get-ChildItem -Recurse -File -Force -LiteralPath $pkg)
try {
    $fs = [IO.File]::Open($partial, [IO.FileMode]::CreateNew)
    try {
        $arc = New-Object IO.Compression.ZipArchive($fs, [IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($f in $files) {
                $rel = $f.FullName.Substring($pkgFull.Length).Replace('\', '/')
                [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                    $arc, $f.FullName, "ModelShots/$rel", [IO.Compression.CompressionLevel]::Optimal)
            }
        } finally { $arc.Dispose() }
    } finally { $fs.Dispose() }

    # Validate the finished archive before it gets its final name.
    $check = [IO.Compression.ZipFile]::OpenRead($partial)
    try {
        $names = @($check.Entries | ForEach-Object { $_.FullName })
    } finally { $check.Dispose() }
    if ($names.Count -ne $files.Count) {
        throw "ZIP validation failed: $($names.Count) entries, expected $($files.Count)."
    }
    $required = @('ModelShots/ModelShots.exe', 'ModelShots/vc_redist.x64.exe') +@($guides | ForEach-Object { "ModelShots/$_" })
    if ($F3dDir) { $required += 'ModelShots/f3d/bin/f3d.exe' }
    foreach ($r in $required) {
        if ($names -notcontains $r) { throw "ZIP validation failed: entry $r is missing." }
    }
    Move-Item -LiteralPath $partial -Destination $zip
} catch {
    if (Test-Path -LiteralPath $partial) { Remove-Item -Force -LiteralPath $partial -ErrorAction SilentlyContinue }
    throw
}
Write-Host "Package folder: $pkg"
Write-Host "ZIP: $zip"
