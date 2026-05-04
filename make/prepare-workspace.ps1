param(
    [string]$TreeRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"

$bsSource = Join-Path $TreeRoot "bs-source"
$intRoot = Join-Path $TreeRoot "int"
$propRoot = Join-Path $TreeRoot "prop"
$workRoot = Join-Path $TreeRoot "make\build\workspace"

if ($Clean -and (Test-Path $workRoot)) {
    Remove-Item $workRoot -Recurse -Force
}

New-Item -ItemType Directory -Force $workRoot | Out-Null

function Invoke-RobocopyChecked {
    param([string]$Source, [string]$Destination)
    $args = @($Source, $Destination, "/E", "/R:1", "/W:1", "/NFL", "/NDL", "/NP", "/XD", ".git", ".vs", "build", "out", "CMakeFiles", "/XF", "*.pdb", "*.ilk", "*.obj", "*.pch", "*.ipch", "*.tlog", "*.lastbuildstate", "*.log")
    & robocopy @args
    if ($LASTEXITCODE -gt 7) { throw "robocopy failed from $Source to $Destination with $LASTEXITCODE" }
}

Invoke-RobocopyChecked $bsSource $workRoot

$overlay = Join-Path $intRoot "overlay"
if (Test-Path $overlay) {
    Invoke-RobocopyChecked $overlay $workRoot
}

$propLocker = Join-Path $propRoot "src\locker"
if (Test-Path $propLocker) {
    Invoke-RobocopyChecked $propLocker (Join-Path $workRoot "src\ag\locker")
}

Write-Host "Prepared build workspace: $workRoot"
