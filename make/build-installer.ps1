param(
    [string]$TreeRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [string]$Version = "3.3.1.1"
)

$ErrorActionPreference = "Stop"

$makeRoot = Join-Path $TreeRoot "make"
$workspace = Join-Path $makeRoot "build\workspace"
$binDir = Join-Path $makeRoot "BIN"
$setupDir = Join-Path $makeRoot "SETUP"
$stageDir = Join-Path $makeRoot "build\stage\app"

New-Item -ItemType Directory -Force $setupDir,$stageDir | Out-Null
Remove-Item $stageDir -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stageDir | Out-Null

if (-not (Test-Path (Join-Path $binDir "AGBStudio.exe"))) {
    throw "AGBStudio.exe missing from $binDir. Run build.ps1 first."
}
if (-not (Test-Path (Join-Path $binDir "BambuStudio.dll"))) {
    throw "BambuStudio.dll missing from $binDir. Run build.ps1 first."
}
if (-not (Test-Path (Join-Path $workspace "resources"))) {
    throw "Workspace resources missing from $workspace. Run build.ps1 first."
}

Copy-Item (Join-Path $binDir "*") $stageDir -Recurse -Force
foreach ($f in @("README.md", "LICENSE", "LICENSE.txt")) {
    $path = Join-Path $workspace $f
    if (Test-Path $path) { Copy-Item $path $stageDir -Force }
}

$isccCandidates = @(
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
    "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe"
) | Where-Object { $_ -and (Test-Path $_) }
$isccCandidates = @($isccCandidates)
if (-not $isccCandidates) { throw "Inno Setup 6 compiler not found." }

$iss = Join-Path $makeRoot "installer\AGBStudio.iss"
& ([string]$isccCandidates[0]) "/DMyAppVersion=$Version" "/DMyStageDir=$stageDir" "/DMyOutputDir=$setupDir" $iss
if ($LASTEXITCODE -ne 0) { throw "Installer build failed with exit code $LASTEXITCODE" }

Write-Host "Installer outputs written to $setupDir"
