# Builds a portable Windows package from an existing Release build.
# The app links Qt from MSYS2 UCRT64; windeployqt copies the Qt DLLs and
# plugins, then this script walks the PE imports and copies the MinGW/ICU
# runtime next to the executable so the package runs without MSYS2 on PATH.
# When windeployqt cannot start (qprocess pipe creation is blocked in some
# restricted build sandboxes), pass -RuntimeFrom with a directory that already
# holds the same Qt release; only the runtime files and plugin folders are
# copied from it, and the freshly installed executables stay authoritative.

[CmdletBinding()]
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot "..\build"),
    [string]$OutDir = (Join-Path $PSScriptRoot "..\dist"),
    [string]$RuntimeFrom = ""
)

$ErrorActionPreference = "Stop"

$build = [System.IO.Path]::GetFullPath($BuildDir)
$out = [System.IO.Path]::GetFullPath($OutDir)
$exe = Join-Path $build "bugshot_qt.exe"
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw "Release build not found: $exe"
}

if ($RuntimeFrom) {
    $runtime = [System.IO.Path]::GetFullPath($RuntimeFrom)
    if (-not (Test-Path -LiteralPath (Join-Path $runtime "Qt6Core.dll") -PathType Leaf)) {
        throw "Runtime source has no Qt6Core.dll: $runtime"
    }
} else {
    $windeployqt = (Get-Command windeployqt.exe -ErrorAction Stop).Source
    $objdump = (Get-Command objdump.exe -ErrorAction Stop).Source
    $qtBin = Split-Path -Parent $windeployqt
}
$package = Join-Path $out "Bugshot"
$zip = Join-Path $out "Bugshot-0.1.0-win64-portable.zip"

if (Test-Path -LiteralPath $package) {
    Remove-Item -LiteralPath $package -Recurse -Force
}
if (Test-Path -LiteralPath $zip) {
    Remove-Item -LiteralPath $zip -Force
}
New-Item -ItemType Directory -Path $package | Out-Null

cmake --install $build --prefix $package
if ($LASTEXITCODE -ne 0) { throw "cmake --install failed with exit $LASTEXITCODE" }

if ($RuntimeFrom) {
    # Copy only the runtime payload. A directory produced by an earlier
    # windeployqt run for the same Qt release carries the DLLs and plugin
    # folders; executables come from the fresh cmake --install above.
    Get-ChildItem -LiteralPath $runtime -File | Where-Object { $_.Extension -ne ".exe" } | Copy-Item -Destination $package -Force
    foreach ($dir in "generic", "imageformats", "networkinformation", "platforms", "styles", "tls") {
        $sourceDir = Join-Path $runtime $dir
        if (Test-Path -LiteralPath $sourceDir -PathType Container) {
            Copy-Item -LiteralPath $sourceDir -Destination $package -Recurse -Force
        }
    }
} else {
    & $windeployqt --release --compiler-runtime --no-translations --no-system-d3d-compiler --no-opengl-sw --dir $package (Join-Path $package "bugshot_qt.exe")
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit $LASTEXITCODE" }

    # windeployqt does not resolve MSYS2's non-Qt dependencies. Walk every PE
    # file in the package and copy the DLLs it imports from the Qt prefix.
    $queue = [System.Collections.Generic.Queue[string]]::new()
    Get-ChildItem -LiteralPath $package -Recurse -File | Where-Object { $_.Extension -in ".exe", ".dll" } | ForEach-Object { $queue.Enqueue($_.FullName) }
    $seen = @{}
    while ($queue.Count -gt 0) {
        $file = $queue.Dequeue()
        if ($seen.ContainsKey($file)) { continue }
        $seen[$file] = $true
        $imports = & $objdump -p $file | Select-String -Pattern "DLL Name:\s*(\S+)" -AllMatches
        foreach ($match in $imports.Matches) {
            $name = $match.Groups[1].Value
            $source = Join-Path $qtBin $name
            if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { continue }
            $target = Join-Path $package $name
            if (-not (Test-Path -LiteralPath $target)) {
                Copy-Item -LiteralPath $source -Destination $target
                $queue.Enqueue($target)
            }
        }
    }
}

Compress-Archive -Path (Join-Path $package "*") -DestinationPath $zip -CompressionLevel Optimal
$size = (Get-Item -LiteralPath $zip).Length
Write-Output "package=$package"
Write-Output "zip=$zip"
Write-Output "zip_bytes=$size"
