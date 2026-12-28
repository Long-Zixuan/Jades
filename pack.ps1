# Build (unless -NoBuild) and assemble a ready-to-install LeviLamina client mod.
#
# Usage:
#   .\pack.ps1                # configure + build + pack
#   .\pack.ps1 -NoBuild       # pack the existing bin\jades output
#   .\pack.ps1 -WithSymbols   # also include jades.pdb
#
# Install: copy dist\jades-client-windows-x64\jades into <game>\mods,
# or extract dist\jades-client-windows-x64.zip into <game>\mods.
[CmdletBinding()]
param(
    [switch]$NoBuild,
    [switch]$WithSymbols
)

$Root      = $PSScriptRoot
$ModName   = 'jades'
$BinDir    = Join-Path $Root "bin\$ModName"
$DistDir   = Join-Path $Root 'dist'
$StageRoot = Join-Path $DistDir "$ModName-client-windows-x64"
$StageMod  = Join-Path $StageRoot $ModName
$ZipPath   = Join-Path $DistDir "$ModName-client-windows-x64.zip"

function Invoke-Native([string]$File, [string[]]$Arguments) {
    $errFile = [System.IO.Path]::GetTempFileName()
    $ErrorActionPreference = 'Continue'
    try {
        & $File @Arguments 2>$errFile | Out-Host
        $code = $LASTEXITCODE
        if ($code -ne 0) {
            $err = if (Test-Path -LiteralPath $errFile) { Get-Content -LiteralPath $errFile -Raw } else { '' }
            throw "Command failed (exit $code): $File $($Arguments -join ' ')`n$err"
        }
    } finally {
        Remove-Item -LiteralPath $errFile -Force -ErrorAction SilentlyContinue
    }
}

if (-not $NoBuild) {
    Invoke-Native 'xmake' @('f', '-P', $Root, '-c', '-y', '-p', 'windows', '-a', 'x64', '-m', 'release', '--target_type=client')
    Invoke-Native 'xmake' @('-P', $Root, '-j1')
}

$dll      = Join-Path $BinDir "$ModName.dll"
$manifest = Join-Path $BinDir 'manifest.json'
if (-not (Test-Path -LiteralPath $dll) -or -not (Test-Path -LiteralPath $manifest)) {
    throw "Missing $dll or $manifest - build first (run without -NoBuild)."
}

if (Test-Path -LiteralPath $StageRoot) {
    Remove-Item -LiteralPath $StageRoot -Recurse -Force -ErrorAction Stop
}
New-Item -ItemType Directory -Path $StageMod -Force -ErrorAction Stop | Out-Null
Copy-Item -LiteralPath $dll -Destination $StageMod -Force
Copy-Item -LiteralPath $manifest -Destination $StageMod -Force
if ($WithSymbols) {
    $pdb = Join-Path $BinDir "$ModName.pdb"
    if (Test-Path -LiteralPath $pdb) {
        Copy-Item -LiteralPath $pdb -Destination $StageMod -Force
    }
}

if (-not (Test-Path -LiteralPath $DistDir)) {
    New-Item -ItemType Directory -Path $DistDir -Force -ErrorAction Stop | Out-Null
}
if (Test-Path -LiteralPath $ZipPath) {
    Remove-Item -LiteralPath $ZipPath -Force -ErrorAction Stop
}

# bsdtar writes forward-slash ZIP entry names. Compress-Archive on Windows
# PowerShell 5 can write backslashes, which some LeviLauncher clients do not map
# back to the installed mod directory.
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
if (-not (Test-Path -LiteralPath $tar)) { throw "tar.exe not found: $tar" }
Invoke-Native $tar @('-a', '-c', '-f', $ZipPath, '-C', $StageRoot, $ModName)

$sizeKB = [math]::Round((Get-Item -LiteralPath $ZipPath).Length / 1KB, 1)
Write-Host ''
Write-Host "Mod folder: $StageMod"
Write-Host "Zip:        $ZipPath ($sizeKB KB)"
Write-Host "Install:    copy the '$ModName' folder into <game>\mods\"
