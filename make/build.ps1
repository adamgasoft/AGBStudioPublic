param(
    [string]$TreeRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path,
    [string]$DepsPrefix = (Join-Path $RepoRoot "build\workspace\CutEnhBBStudio\deps\build\out_deps\usr\local"),
    [string]$LibNoisePrefix = (Join-Path $RepoRoot "forward\libnoise-prefix"),
    [string]$PkgConfig = "C:\Strawberry\perl\bin\pkg-config.bat",
    [string]$VCVars = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat",
    [switch]$CleanWorkspace
)

$ErrorActionPreference = "Stop"

$makeRoot = Join-Path $TreeRoot "make"
$workspace = Join-Path $makeRoot "build\workspace"
$buildDir = Join-Path $makeRoot "build\cmake"
$binDir = Join-Path $makeRoot "BIN"
$pkgConfigDir = Join-Path $makeRoot "pkgconfig"
$pkgConfigBuildDir = Join-Path $makeRoot "build\pkgconfig"

$depsPrefixForPkgConfig = $DepsPrefix -replace "\\", "/"
$depsPrefixPlaceholder = "@AGBSTUDIO_DEPS_PREFIX@"
New-Item -ItemType Directory -Force $pkgConfigBuildDir | Out-Null
Copy-Item (Join-Path $pkgConfigDir "*.pc") $pkgConfigBuildDir -Force
$metadataFiles = @()
$metadataFiles += Get-ChildItem $pkgConfigBuildDir -Filter "*.pc"
if (Test-Path $DepsPrefix) {
    $metadataFiles += Get-ChildItem $DepsPrefix -Recurse -Include "*.cmake", "*.pc", "*.targets", "*.props" -File -ErrorAction SilentlyContinue
}
$metadataFiles | ForEach-Object {
    $content = Get-Content $_.FullName -Raw
    $updated = $content -replace [regex]::Escape($depsPrefixPlaceholder), $depsPrefixForPkgConfig
    if ($updated -ne $content) {
        Set-Content $_.FullName $updated -NoNewline
    }
}

& (Join-Path $makeRoot "prepare-workspace.ps1") -TreeRoot $TreeRoot -Clean:$CleanWorkspace
New-Item -ItemType Directory -Force $buildDir,$binDir | Out-Null

$prefixPath = "$LibNoisePrefix;$DepsPrefix"
$cmd = "call `"$VCVars`" && set PKG_CONFIG_PATH=$pkgConfigBuildDir && cmake -S `"$workspace`" -B `"$buildDir`" -G Ninja -DAG_BAMBU_STUDIO_OUTPUT_NAME=AGBStudio -DCMAKE_PREFIX_PATH=`"$prefixPath`" -DSLIC3R_GUI=ON -DSLIC3R_STATIC=ON -DSLIC3R_BUILD_TESTS=OFF -DSLIC3R_BUILD_SANDBOXES=OFF -DBBL_INTERNAL_TESTING=0 -DCMAKE_BUILD_TYPE=Release -DPKG_CONFIG_EXECUTABLE=`"$PkgConfig`" -DOpenCV_DIR=`"$DepsPrefix\staticlib`" -DGMP_INCLUDE_DIR=`"$DepsPrefix\include`" -DGMP_LIBRARIES=`"$DepsPrefix\lib\libgmp-10.lib`" -DMPFR_INCLUDE_DIR=`"$DepsPrefix\include`" -DMPFR_LIBRARIES=`"$DepsPrefix\lib\libmpfr-4.lib`" && cmake --build `"$buildDir`" --target BambuStudio BambuStudio_app_gui --config Release --parallel 1"
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" }

$runtimeFiles = @(
    "AGBStudio.exe",
    "BambuStudio.dll",
    "avcodec-61.dll",
    "avutil-59.dll",
    "freetype.dll",
    "libgmp-10.dll",
    "libmpfr-4.dll",
    "swscale-8.dll",
    "TKBO.dll",
    "TKBRep.dll",
    "TKCAF.dll",
    "TKCDF.dll",
    "TKernel.dll",
    "TKG2d.dll",
    "TKG3d.dll",
    "TKGeomAlgo.dll",
    "TKGeomBase.dll",
    "TKHLR.dll",
    "TKLCAF.dll",
    "TKMath.dll",
    "TKMesh.dll",
    "TKPrim.dll",
    "TKService.dll",
    "TKShHealing.dll",
    "TKSTEP.dll",
    "TKSTEP209.dll",
    "TKSTEPAttr.dll",
    "TKSTEPBase.dll",
    "TKTopAlgo.dll",
    "TKV3d.dll",
    "TKVCAF.dll",
    "TKXCAF.dll",
    "TKXDESTEP.dll",
    "TKXSBase.dll",
    "WebView2Loader.dll"
)

$fallbackRuntimeDir = Join-Path $RepoRoot "forward\cmake-ag\src"
foreach ($file in $runtimeFiles) {
    $src = Join-Path (Join-Path $buildDir "src") $file
    if (-not (Test-Path $src)) {
        $src = Join-Path $fallbackRuntimeDir $file
    }
    if (-not (Test-Path $src)) {
        throw "Required runtime output missing: $src"
    }
    Copy-Item $src $binDir -Force
}

$resourcesSource = Join-Path $workspace "resources"
$resourcesDest = Join-Path $binDir "resources"
if (-not (Test-Path $resourcesSource)) {
    throw "Required resources directory missing: $resourcesSource"
}
Remove-Item $resourcesDest -Recurse -Force -ErrorAction SilentlyContinue
Copy-Item $resourcesSource $resourcesDest -Recurse -Force

foreach ($doc in @("README.md", "LICENSE", "LICENSE.txt")) {
    $docPath = Join-Path $workspace $doc
    if (Test-Path $docPath) {
        Copy-Item $docPath $binDir -Force
    }
}

Write-Host "Build outputs copied to $binDir"
