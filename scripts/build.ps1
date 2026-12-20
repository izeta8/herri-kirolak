# Compila el juego con devkitPro (make dentro del MSYS2 de devkitPro).
# Uso:
#   scripts/build.ps1                       -> build/boot.dol (versión para jugar)
#   scripts/build.ps1 -Test -Scene 6        -> build-test/boot.dol con golpes por botones (1/2/-) y escena inicial
#   scripts/build.ps1 -Test -Scene 1 -Extra "-DDEMO_POINTER"  -> además, defines extra (pruebas y vídeos)
#   scripts/build.ps1 -Scene 8 -OutDir build-rec              -> escena inicial SIN DEBUG_INPUT (para grabar en la Wii)
#   scripts/build.ps1 -Target clean
param([string]$Target = "", [switch]$Test, [int]$Scene = 0, [string]$Extra = "", [string]$OutDir = "")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$bash = "C:\devkitPro\msys2\usr\bin\bash.exe"
if (-not (Test-Path $bash)) { throw "No encuentro devkitPro en C:\devkitPro" }
$unixRoot = "/" + $root.Substring(0,1).ToLower() + ($root.Substring(2) -replace '\\','/')
$env:MSYSTEM = "MSYS"
$env:DEVKITPRO = "/opt/devkitpro"
$env:DEVKITPPC = "/opt/devkitpro/devkitPPC"
$hasCustomDefs = $Test -or ($Scene -gt 0) -or ($Extra -ne "")
if ($OutDir) {
    $outdir = $OutDir
} elseif ($Test) {
    $outdir = "build-test"
} elseif ($hasCustomDefs) {
    $outdir = "build-rec"
} else {
    $outdir = "build"
}
$defsList = @()
if ($Test) {
    $defsList += "-DDEBUG_INPUT"
    $defsList += "-DSTART_SCENE=$Scene"
} elseif ($Scene -gt 0) {
    $defsList += "-DSTART_SCENE=$Scene"
}
if ($Extra) { $defsList += $Extra }
$defs = ($defsList -join " ").Trim()
if ($hasCustomDefs -and -not $Target) {
    # Las macros cambian entre pruebas: recompilar siempre
    & $bash -lc "cd '$unixRoot' && rm -rf '$outdir/obj'"
}
& $bash -lc "cd '$unixRoot' && make -j8 OUTDIR=$outdir DEFS='$defs' $Target 2>&1"
if ($LASTEXITCODE -ne 0) { throw "La compilación ha fallado ($LASTEXITCODE)" }
if (-not $Target) { Write-Host "OK -> $root\$outdir\boot.dol" }
