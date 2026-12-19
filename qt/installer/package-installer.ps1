# Builds the per-user NSIS installer from an existing Release build.
# The portable package is produced first, then a staged copy receives the
# license texts before makensis packs it. No file is renamed into an
# installer and no elevation is requested.

[CmdletBinding()]
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot "..\build"),
    [string]$DistDir = (Join-Path $PSScriptRoot "..\dist"),
    [string]$Makensis = "",
    [string]$QtPrefix = "",
    [string]$RuntimeFrom = ""
)

$ErrorActionPreference = "Stop"

function Resolve-FullPath([string]$Path) {
    return [System.IO.Path]::GetFullPath($Path)
}

$build = Resolve-FullPath $BuildDir
$dist = Resolve-FullPath $DistDir
$portable = Join-Path $dist "Bugshot"
$installer = Join-Path $dist "Bugshot-1.2.1-win64-setup.exe"

$exe = Join-Path $build "bugshot_qt.exe"
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw "Release build not found: $exe"
}

$windeployqt = (Get-Command windeployqt.exe -ErrorAction Stop).Source
if (-not $QtPrefix) {
    $QtPrefix = Split-Path -Parent (Split-Path -Parent $windeployqt)
}
$licenseRoot = Join-Path $QtPrefix "share\licenses"
if (-not (Test-Path -LiteralPath $licenseRoot -PathType Container)) {
    throw "Qt prefix has no share\licenses directory: $licenseRoot"
}

if (-not $Makensis) {
    $fromPath = Get-Command makensis.exe -ErrorAction SilentlyContinue
    if ($fromPath) {
        $Makensis = $fromPath.Source
    } else {
        $candidates = @(
            "C:\Program Files (x86)\NSIS\makensis.exe",
            "C:\Program Files\NSIS\makensis.exe"
        )
        $Makensis = $candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    }
}
if (-not $Makensis -or -not (Test-Path -LiteralPath $Makensis -PathType Leaf)) {
    throw "makensis.exe not found. Install NSIS or pass -Makensis <path>."
}

& (Join-Path $PSScriptRoot "..\scripts\package-windows.ps1") -BuildDir $build -OutDir $dist -RuntimeFrom $RuntimeFrom
if (-not (Test-Path -LiteralPath (Join-Path $portable "bugshot_qt.exe") -PathType Leaf)) {
    throw "Portable package was not produced: $portable"
}

# Keep the portable folder and zip free of installer-only files. The license
# bundle and uninstaller belong to the installer payload, so stage a copy.
$package = Join-Path $dist "Bugshot-installer"
if (Test-Path -LiteralPath $package) {
    Remove-Item -LiteralPath $package -Recurse -Force
}
New-Item -ItemType Directory -Path $package | Out-Null
Copy-Item -Path (Join-Path $portable "*") -Destination $package -Recurse -Force

$licenseDirs = @(
    "qt6-base", "gcc-libs", "crt", "winpthreads",
    "glib2", "harfbuzz", "freetype", "libpng", "zlib", "libjpeg-turbo",
    "brotli", "zstd", "pcre2", "double-conversion", "libffi", "libb2",
    "bzip2", "md4c", "graphite2", "gettext-runtime", "libiconv", "expat"
)
$licenseOut = Join-Path $package "licenses"
if (Test-Path -LiteralPath $licenseOut) {
    Remove-Item -LiteralPath $licenseOut -Recurse -Force
}
New-Item -ItemType Directory -Path $licenseOut | Out-Null
foreach ($name in $licenseDirs) {
    $source = Join-Path $licenseRoot $name
    if (-not (Test-Path -LiteralPath $source -PathType Container)) {
        throw "License directory missing for bundled runtime: $source"
    }
    $target = Join-Path $licenseOut $name
    New-Item -ItemType Directory -Path $target | Out-Null
    Get-ChildItem -LiteralPath $source -File | Copy-Item -Destination $target
}

# ICU's package does not install a license directory here; the Unicode license
# is shipped by qt6-base and covers the ICU data files in this package.
$icuOut = Join-Path $licenseOut "icu"
New-Item -ItemType Directory -Path $icuOut | Out-Null
Copy-Item -LiteralPath (Join-Path $licenseRoot "qt6-base\Unicode-3.0.txt") -Destination $icuOut

# The DNDL 4.0 build bundles Saira and IBM Plex Mono inside the executable;
# their OFL texts ship under licenses\fonts.
$fontLicenseOut = Join-Path $licenseOut "fonts"
New-Item -ItemType Directory -Path $fontLicenseOut | Out-Null
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "..\assets\fonts\Saira-OFL.txt") -Destination $fontLicenseOut
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "..\assets\fonts\IBMPlexMono-OFL.txt") -Destination $fontLicenseOut

Copy-Item -LiteralPath (Join-Path $PSScriptRoot "..\..\LICENSE") -Destination (Join-Path $package "LICENSE.txt")
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "THIRD-PARTY-NOTICES.txt") -Destination (Join-Path $package "THIRD-PARTY-NOTICES.txt")

if (Test-Path -LiteralPath $installer) {
    Remove-Item -LiteralPath $installer -Force
}
$licenseFile = Join-Path $PSScriptRoot "..\..\LICENSE"
$nsi = Join-Path $PSScriptRoot "bugshot.nsi"
& $Makensis /V2 "/DPACKAGE_DIR=$package" "/DLICENSE_FILE=$licenseFile" "/DOUT_FILE=$installer" $nsi
if ($LASTEXITCODE -ne 0) {
    throw "makensis failed with exit $LASTEXITCODE"
}
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) {
    throw "Installer was not produced: $installer"
}

$packageFiles = @(Get-ChildItem -LiteralPath $package -Recurse -File)
$packageBytes = ($packageFiles | Measure-Object -Property Length -Sum).Sum
$info = Get-Item -LiteralPath $installer
Write-Output "installer=$installer"
Write-Output "installer_bytes=$($info.Length)"
Write-Output "installer_sha256=$((Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash)"
Write-Output "package_files=$($packageFiles.Count)"
Write-Output "package_bytes=$packageBytes"
Write-Output "makensis=$Makensis"
