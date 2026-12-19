param(
    [string]$BuildDirectory = "build",
    [string]$OutputDirectory = "build/packages"
)
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildPath = [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot $BuildDirectory))
$OutputPath = [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot $OutputDirectory))
$Candidates = @(
    (Join-Path $BuildPath "Release/KUROKEN.exe"),
    (Join-Path $BuildPath "KUROKEN.exe")
)
$Executable = $Candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $Executable) { throw "KUROKEN.exe not found. Build the Release configuration first." }
if (-not (Test-Path -LiteralPath (Join-Path $ProjectRoot "assets/characters") -PathType Container)) {
    throw "The original assets/characters directory is missing."
}
if (-not (Test-Path -LiteralPath (Join-Path $ProjectRoot "assets/menu") -PathType Container)) {
    throw "The original assets/menu directory is missing."
}
New-Item -ItemType Directory -Force -Path $OutputPath | Out-Null
$StagePath = Join-Path $OutputPath ("kuroken-stage-" + [guid]::NewGuid().ToString("N"))
try {
    New-Item -ItemType Directory -Path $StagePath | Out-Null
    Copy-Item -LiteralPath $Executable -Destination (Join-Path $StagePath "KUROKEN.exe")
    Copy-Item -LiteralPath (Join-Path $ProjectRoot "assets") -Destination $StagePath -Recurse
    Copy-Item -LiteralPath (Join-Path $ProjectRoot "controls.cfg") -Destination $StagePath
    $SettingsFile = Join-Path $ProjectRoot "settings.cfg"
    if (Test-Path -LiteralPath $SettingsFile -PathType Leaf) { Copy-Item -LiteralPath $SettingsFile -Destination $StagePath }
    $ZipPath = Join-Path $OutputPath "KUROKEN-Windows-x64.zip"
    Compress-Archive -Path (Join-Path $StagePath "*") -DestinationPath $ZipPath -Force
    Write-Host "Created $ZipPath"
} finally {
    if (Test-Path -LiteralPath $StagePath) { Remove-Item -LiteralPath $StagePath -Recurse -Force }
}
