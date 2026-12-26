# Builds the per-user MSI installer of Model Shots from the release ZIP.
# Usage (PowerShell, from the project root):
#   .\bin\make_msi.ps1       (version from CMakeLists.txt, ZIP dist\ModelShots-<version>-win64.zip)
# Result: dist\ModelShots-<version>-win64.msi (never overwritten).
# The WiX 3.14.1 portable ZIP is downloaded on first use into build\tools; it is verified and
# unpacked again on every run. All work happens in a new folder build\msi\work-<version>-<guid>.
# Runs in Windows PowerShell 5.1 and PowerShell 7. Paths are used literally (they may contain [ ]).
param(
    [string]$Version,
    [string]$Zip,
    [string]$OutDir,
    # Cabinet compression; use 'low' or 'none' only for quick test builds.
    [ValidateSet('high', 'medium', 'mszip', 'low', 'none')]
    [string]$Compression = 'high',
    # Test builds only: do not require the user guides (they are required from 1.0.2).
    [switch]$NoGuides,
    # Test builds only: allow an MSI version that differs from the version of ModelShots.exe.
    [switch]$SkipVersionCheck,
    # Keep the work folder (stage, WiX objects) for inspection.
    [switch]$KeepWork
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$root = Split-Path -Parent $PSScriptRoot
$wixUrl = 'https://github.com/wixtoolset/wix3/releases/download/wix3141rtm/wix314-binaries.zip'
# Same value as in the Scoop manifest of WiX 3.14.1 (ScoopInstaller/Main, commit 48b1d15ba892).
$wixSha256 = '6ac824e1642d6f7277d0ed7ea09411a508f6116ba6fae0aa5f2c7daa2ff43d31'

Add-Type -AssemblyName System.IO.Compression.FileSystem

# Absolute path of a parameter value, without wildcard expansion.
function Resolve-FullPath([string]$Path) {
    $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
}

if (-not $Version) {
    $cmakeText = Get-Content -Raw -LiteralPath (Join-Path $root 'CMakeLists.txt')
    if ($cmakeText -match 'project\s*\([^)]*?VERSION\s+([0-9][0-9.]*)') {
        $Version = $Matches[1]
    } else {
        Write-Error 'No VERSION found in project() of CMakeLists.txt.'
    }
}
if ($Version -notmatch '^\d+\.\d+\.\d+$') { Write-Error "Version must be x.y.z, got: $Version" }
if (-not $Zip) { $Zip = Join-Path $root "dist\ModelShots-$Version-win64.zip" }
if (-not $OutDir) { $OutDir = Join-Path $root 'dist' }
$Zip = Resolve-FullPath $Zip
$OutDir = Resolve-FullPath $OutDir
if (-not (Test-Path -LiteralPath $Zip)) {
    Write-Error "Release ZIP not found: $Zip. Build it first: .\bin\package.ps1 -Release"
}
[void][IO.Directory]::CreateDirectory($OutDir)
$msi = Join-Path $OutDir "ModelShots-$Version-win64.msi"
if (Test-Path -LiteralPath $msi) { Write-Error "Installer already exists: $msi. Delete it or bump the version." }

# --- Download cache for WiX ---
$tools = Join-Path $root 'build\tools'
$wixCache = Join-Path $tools 'wix314-binaries.zip'
if (-not (Test-Path -LiteralPath $wixCache)) {
    [void][IO.Directory]::CreateDirectory($tools)
    Write-Host "Downloading WiX 3.14.1: $wixUrl"
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $download = "$wixCache.$([guid]::NewGuid().ToString('N')).partial"
    # WebClient takes the file name literally (Invoke-WebRequest -OutFile expands [ ] in 5.1).
    (New-Object Net.WebClient).DownloadFile($wixUrl, $download)
    # A parallel run may have finished the same download first.
    if (Test-Path -LiteralPath $wixCache) { Remove-Item -Force -LiteralPath $download }
    else { [IO.File]::Move($download, $wixCache) }
}

$token = [guid]::NewGuid().ToString('N').Substring(0, 12)
$work = Join-Path $root "build\msi\work-$Version-$token"
$partial = Join-Path $OutDir "ModelShots-$Version-win64.$token.partial.msi"
if (Test-Path -LiteralPath $work) { Write-Error "Work folder already exists: $work" }
[void][IO.Directory]::CreateDirectory($work)
# From here on the work folder belongs to this run and is removed at the end.
try {
    # --- WiX tools: verify a private copy of the cached ZIP and unpack it fresh ---
    $wixZip = Join-Path $work 'wix314-binaries.zip'
    [IO.File]::Copy($wixCache, $wixZip)
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $wixZip).Hash
    if ($hash -ne $wixSha256) {
        Write-Error "SHA256 mismatch for $wixCache (got $hash, expected $wixSha256). Delete the file and retry."
    }
    $wix = Join-Path $work 'wix'
    [IO.Compression.ZipFile]::ExtractToDirectory($wixZip, $wix)

    # --- Stage: the release ZIP, so the MSI and the ZIP contain identical program files ---
    $unzip = Join-Path $work 'unzip'
    [IO.Compression.ZipFile]::ExtractToDirectory($Zip, $unzip)
    $stage = Join-Path $work 'stage'
    [IO.Directory]::Move((Join-Path $unzip 'ModelShots'), $stage)

    # ZIP-only files: the redistributable installer and the ZIP instructions.
    foreach ($name in 'vc_redist.x64.exe', 'README.txt') {
        $p = Join-Path $stage $name
        if (Test-Path -LiteralPath $p) { Remove-Item -Force -LiteralPath $p }
    }

    # App-local MSVC runtime next to ModelShots.exe (f3d\bin has its own copies).
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { Write-Error "vswhere.exe not found: $vswhere" }
    $vsPath = & $vswhere -latest -products * -property installationPath
    if ($LASTEXITCODE -ne 0 -or -not $vsPath) { Write-Error 'vswhere found no Visual Studio installation.' }
    $redistVersionFile = Join-Path $vsPath 'VC\Auxiliary\Build\Microsoft.VCRedistVersion.default.txt'
    if (-not (Test-Path -LiteralPath $redistVersionFile)) { Write-Error "Not found: $redistVersionFile" }
    $redistVersion = (Get-Content -Raw -LiteralPath $redistVersionFile).Trim()
    $crtParent = Join-Path $vsPath "VC\Redist\MSVC\$redistVersion\x64"
    $crtDir = Get-ChildItem -Directory -LiteralPath $crtParent -Filter 'Microsoft.VC*.CRT' | Select-Object -First 1
    if (-not $crtDir) { Write-Error "MSVC CRT folder not found in $crtParent" }
    foreach ($dll in Get-ChildItem -File -LiteralPath $crtDir.FullName -Filter '*.dll') {
        [IO.File]::Copy($dll.FullName, (Join-Path $stage $dll.Name), $true)
    }

    $required = @('ModelShots.exe', 'f3d\bin\f3d.exe', 'config.ini', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll')
    if (-not $NoGuides -and [version]$Version -ge [version]'1.0.2') {
        $required += 'Model_Shots_User_Guide_RU.docx', 'Model_Shots_User_Guide_EN.docx'
    }
    foreach ($r in $required) {
        if (-not (Test-Path -LiteralPath (Join-Path $stage $r))) { Write-Error "Missing in the stage: $r" }
    }
    $exeVersion = (Get-Item -LiteralPath (Join-Path $stage 'ModelShots.exe')).VersionInfo.ProductVersion
    if (-not $SkipVersionCheck -and $exeVersion -ne $Version) {
        Write-Error "ModelShots.exe in the ZIP has version '$exeVersion', the MSI version is '$Version'."
    }

    # --- Compile and link ---
    $installer = Join-Path $root 'installer'
    $filesWxs = Join-Path $work 'files.wxs'

    & (Join-Path $wix 'heat.exe') dir $stage -nologo -cg AppFiles -dr INSTALLFOLDER -srd -ag -sreg -sfrag -scom `
        -var var.StageDir -t (Join-Path $installer 'exclude-authored.xslt') -out $filesWxs
    if ($LASTEXITCODE -ne 0) { Write-Error "heat failed with exit code $LASTEXITCODE." }

    $objects = @()
    foreach ($source in (Join-Path $installer 'Product.wxs'), $filesWxs) {
        $object = Join-Path $work ([IO.Path]::GetFileNameWithoutExtension($source) + '.wixobj')
        & (Join-Path $wix 'candle.exe') -nologo -arch x64 -ext WixUIExtension -ext WixUtilExtension `
            "-dVersion=$Version" "-dStageDir=$stage" "-dIconPath=$(Join-Path $root 'res\app.ico')" `
            "-dCompressionLevel=$Compression" -out $object $source
        if ($LASTEXITCODE -ne 0) { Write-Error "candle failed with exit code $LASTEXITCODE." }
        $objects += $object
    }

    # Suppressed ICEs are inherent to a per-user install into the user profile:
    #   ICE38 - components in the profile would need an HKCU key path (we keep file key paths for auto GUIDs);
    #   ICE64 - profile folders are not listed in RemoveFile (Windows Installer removes its empty folders);
    #   ICE91 - files go into a per-user folder, which would only matter for a per-machine install.
    # The ICE61 warning is expected (AllowSameVersionUpgrades, see Product.wxs).
    & (Join-Path $wix 'light.exe') -nologo -ext WixUIExtension -ext WixUtilExtension -cultures:ru-RU `
        -loc (Join-Path $installer 'ru-RU.wxl') -sice:ICE38 -sice:ICE64 -sice:ICE91 -spdb `
        -out $partial $objects
    if ($LASTEXITCODE -ne 0) { Write-Error "light failed with exit code $LASTEXITCODE." }
    # Fails if the target appeared meanwhile, so an existing installer is never replaced.
    [IO.File]::Move($partial, $msi)
    Write-Host "MSI: $msi"
} finally {
    if (Test-Path -LiteralPath $partial) { Remove-Item -Force -LiteralPath $partial }
    if ($KeepWork) { Write-Host "Work folder kept: $work" }
    else { Remove-Item -Recurse -Force -LiteralPath $work }
}
