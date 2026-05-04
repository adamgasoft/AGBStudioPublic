param(
    [string]$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path,
    [string]$Tree = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
)

$ErrorActionPreference = "Stop"

function Invoke-RobocopyChecked {
    param(
        [string]$Source,
        [string]$Destination,
        [string[]]$ExtraArgs = @()
    )

    New-Item -ItemType Directory -Force $Destination | Out-Null
    $args = @($Source, $Destination, "/E", "/R:1", "/W:1", "/NFL", "/NDL", "/NP") + $ExtraArgs
    & robocopy @args
    if ($LASTEXITCODE -gt 7) {
        throw "robocopy failed from $Source to $Destination with exit code $LASTEXITCODE"
    }
}

$bs = Join-Path $Tree "bs-source"
$prop = Join-Path $Tree "prop"
$int = Join-Path $Tree "int"

$commonExcludes = @(
    "/XD", ".git", ".vs", "build", "out", "cmake-build-debug", "cmake-build-release",
    "/XF", "*.pdb", "*.ilk", "*.obj", "*.pch", "*.ipch", "*.tlog", "*.lastbuildstate", "*.log", "groove_debug.txt", "colorcut.log", "ballerase.log", "s.log", "result.json"
)

Invoke-RobocopyChecked (Join-Path $Root "BambuStudio") $bs $commonExcludes
Invoke-RobocopyChecked (Join-Path $Root "proprietary-core\repo") $prop $commonExcludes

New-Item -ItemType Directory -Force (Join-Path $int "overlay\src\ag") | Out-Null
Invoke-RobocopyChecked (Join-Path $Root "BambuStudio\src\ag") (Join-Path $int "overlay\src\ag") $commonExcludes

Write-Host "TREE copy completed."
