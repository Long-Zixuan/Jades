# Build and package both sides of the decoupled jades mod.
#
# Usage:
#   .\pack.ps1                # build client + server, then zip both
#   .\pack.ps1 -NoBuild       # re-zip the existing dist staging folders
#   .\pack.ps1 -WithSymbols   # also include jades.pdb in both packages
#
# Outputs:
#   dist\jades-client-windows-x64.zip   HUD client; also hosts a local integrated server
#   dist\jades-server-windows-x64.zip   dedicated server container bridge (no HUD code)
#
# Each zip contains a top-level jades/ folder with jades.dll and manifest.json.
[CmdletBinding()]
param(
    [switch]$NoBuild,
    [switch]$WithSymbols
)

$Root      = $PSScriptRoot
$ModName   = 'jades'
$DistDir   = Join-Path $Root 'dist'
$XmakeBin  = Join-Path $Root 'bin\jades'
$Sides     = @(
    [pscustomobject]@{ Type = 'client'; Stage = 'jades-client-windows-x64'; Zip = 'jades-client-windows-x64.zip' },
    [pscustomobject]@{ Type = 'server'; Stage = 'jades-server-windows-x64'; Zip = 'jades-server-windows-x64.zip' }
)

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

if (-not (Test-Path -LiteralPath $DistDir)) {
    New-Item -ItemType Directory -Path $DistDir -Force -ErrorAction Stop | Out-Null
}

if (-not $NoBuild) {
    foreach ($side in $Sides) {
        Write-Host ''
        Write-Host "=== Building jades $($side.Type) ===" -ForegroundColor Cyan
        Invoke-Native 'xmake' @(
            'f', '-P', $Root, '-c', '-y', '-p', 'windows', '-a', 'x64', '-m', 'release',
            "--target_type=$($side.Type)"
        )
        Invoke-Native 'xmake' @('-P', $Root, '-j1')

        $dll      = Join-Path $XmakeBin 'jades.dll'
        $manifest = Join-Path $XmakeBin 'manifest.json'
        if (-not (Test-Path -LiteralPath $dll) -or -not (Test-Path -LiteralPath $manifest)) {
            throw "Missing $dll or $manifest - build failed for $($side.Type)."
        }
        $platform = (Get-Content -Raw -LiteralPath $manifest -Encoding UTF8 | ConvertFrom-Json).platform
        if ($platform -ne $side.Type) {
            throw "Built manifest platform is '$platform', expected '$($side.Type)'."
        }

        $stageRoot = Join-Path $DistDir $side.Stage
        if (Test-Path -LiteralPath $stageRoot) {
            Remove-Item -LiteralPath $stageRoot -Recurse -Force -ErrorAction Stop
        }
        $stageMod = Join-Path $stageRoot $ModName
        New-Item -ItemType Directory -Path $stageMod -Force -ErrorAction Stop | Out-Null
        Copy-Item -LiteralPath $dll -Destination (Join-Path $stageMod 'jades.dll') -Force
        Copy-Item -LiteralPath $manifest -Destination (Join-Path $stageMod 'manifest.json') -Force
        $langSource = Join-Path $Root 'lang'
        if (Test-Path -LiteralPath $langSource) {
            $stageLang = Join-Path $stageMod 'lang'
            New-Item -ItemType Directory -Path $stageLang -Force -ErrorAction Stop | Out-Null
            Copy-Item -Path (Join-Path $langSource '*.json') -Destination $stageLang -Force
        }
        if ($WithSymbols) {
            $pdb = Join-Path $XmakeBin 'jades.pdb'
            if (Test-Path -LiteralPath $pdb) {
                Copy-Item -LiteralPath $pdb -Destination (Join-Path $stageMod 'jades.pdb') -Force
            }
        }
    }
}

$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
if (-not (Test-Path -LiteralPath $tar)) { throw "tar.exe not found: $tar" }

foreach ($side in $Sides) {
    $stageRoot = Join-Path $DistDir $side.Stage
    $stageMod  = Join-Path $stageRoot $ModName
    $manifest  = Join-Path $stageMod 'manifest.json'
    if (-not (Test-Path -LiteralPath $stageMod) -or -not (Test-Path -LiteralPath $manifest)) {
        throw "Missing staged $($side.Type) build at $stageMod. Run .\pack.ps1 without -NoBuild first."
    }
    $platform = (Get-Content -Raw -LiteralPath $manifest -Encoding UTF8 | ConvertFrom-Json).platform
    if ($platform -ne $side.Type) {
        throw "Staged manifest in $stageMod has platform '$platform', expected '$($side.Type)'."
    }

    $zipPath = Join-Path $DistDir $side.Zip
    if (Test-Path -LiteralPath $zipPath) {
        Remove-Item -LiteralPath $zipPath -Force -ErrorAction Stop
    }
    # bsdtar writes forward-slash ZIP entries, which LeviLauncher/lip map reliably.
    Invoke-Native $tar @('-a', '-c', '-f', $zipPath, '-C', $stageRoot, $ModName)
    $sizeKB = [math]::Round((Get-Item -LiteralPath $zipPath).Length / 1KB, 1)
    Write-Host ''
    Write-Host "Mod folder ($($side.Type)): $stageMod"
    Write-Host "Zip:        $zipPath ($sizeKB KB)"
}

Write-Host ''
Write-Host "Install client (also supports single-player/local-host): extract dist\jades-client-windows-x64.zip into <game>\mods"
Write-Host "Install dedicated server: extract dist\jades-server-windows-x64.zip into <server>\mods"
