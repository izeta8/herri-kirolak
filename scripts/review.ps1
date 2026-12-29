# Revisión visual: UNA compilación y UN arranque de Dolphin recorren varias escenas y sale una lámina por escena.
#   scripts/review.ps1                                  -> las escenas de siempre, en build/review/ultima
#   scripts/review.ps1 -Scenes "6:20,11:25" -Name antes -> escena:segundos, en build/review/antes
#   scripts/review.ps1 -Scenes "6:20,11:25" -Name despues -Compare antes   -> además, antes/después lado a lado
#   -Extra "-DSHOW_PERF" para más defines; -Shots 8 = momentos por escena; -KeepVideo guarda el vídeo (y con -Audio, el sonido); -Music, con la canción de la intro;
#   -Songs, con las canciones de los menús y de la victoria (musica/menu/wii) en una SD virtual aparte
# Va más rápido que el tiempo real y no toca la configuración de Dolphin ni necesita el foco (la ventana sí se abre).
param([string]$Scenes = "0:8,1:4,2:4,21:4,5:6,6:34,11:22,10:12", [string]$Name = "ultima", [string]$Compare = "",
      [int]$Shots = 6, [string]$Extra = "", [switch]$KeepVideo, [switch]$Audio, [switch]$Music, [switch]$Songs, [int]$TimeoutSec = 150)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$dolphin = "D:\Tools\Dolphin\Dolphin-x64\Dolphin.exe"
if (Get-Process Dolphin -ErrorAction SilentlyContinue) { throw "Dolphin ya está abierto (¿lo usa el usuario?): ciérralo antes" }
$total = 0
$tour = ($Scenes -split "," | ForEach-Object { $p = $_ -split ":"; $s = if ($p.Count -gt 1) { [int]$p[1] } else { 10 }; $total += $s; "$([int]$p[0]),$s" }) -join ","
# ~3 MB por segundo de juego: no llenar el disco
$free = (Get-PSDrive $root.Substring(0, 1)).Free / 1GB
if ($free -lt 1.5) { throw ("Quedan {0:N1} GB libres en {1}: haz sitio antes de grabar" -f $free, $root.Substring(0, 2)) }

if ($Songs) { $Extra += " -DTEST_SD" }
$log = & (Join-Path $PSScriptRoot "build.ps1") -OutDir build-review -Music:$Music -Extra "-DDEBUG_INPUT -DSCENE_TOUR=$tour $Extra"
$log | Where-Object { $_ -match "warning|error" } | ForEach-Object { Write-Host $_ }

$out = Join-Path $root "build\review\$Name"
$dump = Join-Path $root ("build\review\video-" + (Get-Date -Format "yyyyMMdd-HHmmss"))
New-Item -ItemType Directory -Force $dump | Out-Null
$py = Join-Path $root "tools\review_sheet.py"
$p = $null
try {
    $cfg = @("Dolphin.Movie.DumpFrames=True", "Dolphin.Movie.DumpFramesSilent=True", "Dolphin.General.DumpPath=$dump\",
             "Dolphin.Core.EmulationSpeed=0", "GFX.Settings.DumpFramesAsImages=False", "GFX.Settings.BitrateKbps=20000")
    if ($Audio) { $cfg += @("Dolphin.DSP.DumpAudio=True", "Dolphin.DSP.DumpAudioSilent=True") }
    if ($Songs) {
        # Dolphin mete la carpeta entera en la tarjeta al arrancar; todo va dentro de $dump y se borra al acabar
        $sd = Join-Path $dump "sd\apps\herri-kirolak\musica"
        New-Item -ItemType Directory -Force $sd | Out-Null
        Copy-Item (Join-Path $root "musica\menu\wii\lista.txt") $sd
        Get-Content (Join-Path $sd "lista.txt") | Where-Object { $_ } | ForEach-Object { Copy-Item (Join-Path $root "musica\menu\wii\$_") $sd }
        $cfg += @("Dolphin.Core.WiiSDCard=True", "Dolphin.Core.WiiSDCardEnableFolderSync=True",
                  "Dolphin.General.WiiSDCardSyncFolder=$dump\sd\", "Dolphin.General.WiiSDCardPath=$dump\sd.raw")
    }
    $dolArgs = @("-b") + ($cfg | ForEach-Object { "-C"; "`"$_`"" }) + @("-e", "`"$root\build-review\boot.dol`"")
    # Sin comillas finales tras una barra invertida: "ruta\" se leería como comilla escapada
    $dolArgs = $dolArgs | ForEach-Object { $_ -replace '\\"$', '/"' }
    $p = Start-Process $dolphin -PassThru -ArgumentList $dolArgs
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $done = $false
    Start-Sleep -Seconds ([Math]::Min(60, 8 + $total / 4))
    while (-not $done -and $sw.Elapsed.TotalSeconds -lt $TimeoutSec -and -not $p.HasExited) {
        $v = Get-ChildItem $dump -Recurse -Filter *.avi | Select-Object -First 1
        if ($v) { python $py $v.FullName --done 2>$null; $done = $LASTEXITCODE -eq 0 }
        if (-not $done) { Start-Sleep -Seconds 3 }
    }
    if (-not $done) { Write-Warning "El recorrido no llegó al final en $TimeoutSec s: lámina de lo que haya" }
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit() }
    $v = Get-ChildItem $dump -Recurse -Filter *.avi | Select-Object -First 1
    if (-not $v) { throw "Dolphin no grabó nada" }
    $pyArgs = @($py, $v.FullName, $out, "--shots", $Shots)
    if ($Compare) { $pyArgs += @("--compare", (Join-Path $root "build\review\$Compare")) }
    python @pyArgs
    if ($LASTEXITCODE -ne 0) { throw "review_sheet.py ha fallado" }
    if ($KeepVideo) { Move-Item $v.FullName (Join-Path $out "video.avi") -Force; Get-ChildItem $dump -Recurse -Filter *.wav | Move-Item -Destination $out -Force }
    Write-Host ("Dolphin: {0:N0} s para {1} s de juego" -f $sw.Elapsed.TotalSeconds, $total)
} finally {
    if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit() }
    Remove-Item $dump -Recurse -Force -ErrorAction SilentlyContinue   # solo la carpeta de vídeo de esta ejecución
}
