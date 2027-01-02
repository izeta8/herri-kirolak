# Compila el juego con devkitPro (make dentro del MSYS2 de devkitPro).
# Uso:
#   scripts/build.ps1                       -> build/boot.dol (versión para jugar)
#   scripts/build.ps1 -Test -Scene 6        -> build-test/boot.dol con golpes por botones (1/2/-) y escena inicial
#   scripts/build.ps1 -Test -Scene 1 -Extra "-DDEMO_POINTER"  -> además, defines extra (pruebas y vídeos)
#   scripts/build.ps1 -Scene 8 -OutDir build-rec              -> escena inicial SIN DEBUG_INPUT (para grabar en la Wii)
#   scripts/build.ps1 -Wii                 -> build-wii/boot.dol: la de jugar con las piezas de los Miis DENTRO (no repartirla)
#   scripts/build.ps1 -Music               -> con la canción de la intro (musica/intro.adp, tools/make_music.py); -Wii ya la lleva
#   scripts/build.ps1 -Target clean
param([string]$Target = "", [switch]$Test, [switch]$Wii, [switch]$Music, [int]$Scene = 0, [string]$Extra = "", [string]$OutDir = "")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$bash = "C:\devkitPro\msys2\usr\bin\bash.exe"
if (-not (Test-Path $bash)) { throw "No encuentro devkitPro en C:\devkitPro" }
$unixRoot = "/" + $root.Substring(0,1).ToLower() + ($root.Substring(2) -replace '\\','/')
$env:MSYSTEM = "MSYS"
$env:DEVKITPRO = "/opt/devkitpro"
$env:DEVKITPPC = "/opt/devkitpro/devkitPPC"
$hasCustomDefs = $Test -or ($Scene -gt 0) -or ($Extra -ne "")
if ($Wii -and -not $OutDir) { $OutDir = "build-wii" }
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
# Dirección del servidor del online ("dominio" o "dominio:puerto"): en server/host.txt, que git ignora (el repositorio es público)
$hostFile = Join-Path $root "server\host.txt"
if ((Test-Path $hostFile) -and $Extra -notmatch "ONLINE_HOST") {
    $h = ((Get-Content $hostFile -TotalCount 1) -as [string]).Trim() -split "\s+"
    if ($h[0]) { $defsList += "-DONLINE_HOST=$($h[0])" }
}
if ($Wii) {
    # Ficheros de Nintendo del usuario (ver docs/HARNESS.md 2b): solo en esta carpeta, que git ignora
    $defsList += "-DMII_EMBED"
    $miis = Join-Path $root "$outdir\miis"
    New-Item -ItemType Directory -Force $miis | Out-Null
    foreach ($f in "RFL_Res.dat", "hk_body.bin") {
        Copy-Item "D:\Tools\Dolphin\Dolphin-x64\User\Wii\shared2\FaceLib\$f" $miis -Force
    }
    Remove-Item (Join-Path $root "$outdir\obj\embedded.o") -Force -ErrorAction SilentlyContinue
}
if ($Wii -or $Music) {
    # La canción tiene derechos: tampoco va al repositorio ni se reparte
    $song = Join-Path $root "musica\intro.adp"
    if (Test-Path $song) {
        $defsList += "-DMUSIC_EMBED"
        New-Item -ItemType Directory -Force (Join-Path $root "$outdir\musica") | Out-Null
        Copy-Item $song (Join-Path $root "$outdir\musica") -Force
        Remove-Item (Join-Path $root "$outdir\obj\music.o") -Force -ErrorAction SilentlyContinue
    } else { Write-Warning "Sin musica\intro.adp: la intro no sale (python tools/make_music.py cancion.m4a)" }
}
$defs = ($defsList -join " ").Trim()
# Las macros solo obligan a recompilar todo si han cambiado desde la última vez en esa carpeta (si no, solo lo editado)
$stamp = Join-Path $root "$outdir\defs.txt"
if (-not $Target) {
    $before = if (Test-Path $stamp) { [IO.File]::ReadAllText($stamp) } else { $null }
    if ($before -ne $defs) {
        & $bash -lc "cd '$unixRoot' && rm -rf '$outdir/obj' && mkdir -p '$outdir'"
        [IO.File]::WriteAllText($stamp, $defs)
    }
}
& $bash -lc "cd '$unixRoot' && make -j8 OUTDIR=$outdir DEFS='$defs' $Target 2>&1"
if ($LASTEXITCODE -ne 0) { throw "La compilación ha fallado ($LASTEXITCODE)" }
if (-not $Target) { Write-Host "OK -> $root\$outdir\boot.dol" }
