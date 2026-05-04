param(
    [string]$TreeRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path,
    [string]$VCVars = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat",
    [int]$Parallel = [Math]::Max(1, [Environment]::ProcessorCount - 1)
)

$ErrorActionPreference = "Stop"

$makeRoot = Join-Path $TreeRoot "make"
$buildDir = Join-Path $makeRoot "build\cmake"
$binDir = Join-Path $makeRoot "BIN"
$prepareWorkspace = Join-Path $makeRoot "prepare-workspace.ps1"

if (-not (Test-Path $buildDir)) {
    throw "CMake build directory does not exist: $buildDir. Run build.ps1 once before using fastbuild.ps1."
}

if (-not (Test-Path $prepareWorkspace)) {
    throw "Workspace preparation script not found: $prepareWorkspace"
}

if (-not (Test-Path $VCVars)) {
    throw "Visual Studio environment script not found: $VCVars"
}

New-Item -ItemType Directory -Force $binDir | Out-Null

Write-Host "Refreshing staged build workspace from TREE sources..."
& $prepareWorkspace -TreeRoot $TreeRoot

Write-Host "Incremental build: $buildDir"
Write-Host "Parallel jobs: $Parallel"

$buildCommand = "call `"$VCVars`" && cmake --build `"$buildDir`" --target BambuStudio BambuStudio_app_gui --config Release --parallel $Parallel"
cmd /c $buildCommand
if ($LASTEXITCODE -ne 0) { throw "Incremental build failed with exit code $LASTEXITCODE" }

$outputs = @(
    "AGBStudio.exe",
    "BambuStudio.dll"
)

foreach ($file in $outputs) {
    $src = Join-Path (Join-Path $buildDir "src") $file
    if (-not (Test-Path $src)) {
        throw "Required build output missing: $src"
    }
    Copy-Item $src $binDir -Force
    Write-Host "Copied $file to $binDir"
}

Write-Host "Fast build outputs copied to $binDir"
