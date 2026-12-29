# Manda a la Wii las canciones de los menús (musica/menu/wii, hechas con tools/make_menu_music.py) por WiFi.
# El juego tiene que estar abierto. Van a la SD o USB del juego (apps/herri-kirolak/musica) y se quedan ahí: solo se
# mandan las que falten. Si se corta, volver a lanzarlo: sigue por donde iba.
#   scripts/send-music.ps1            -> las que falten
#   -Ip 127.0.0.1                     -> al juego abierto en Dolphin
param([string]$Ip = "", [string]$Dir = "", [int]$WaitSec = 60)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
if (-not $Dir) { $Dir = Join-Path $root "musica\menu\wii" }
if (-not (Test-Path (Join-Path $Dir "lista.txt"))) { throw "No hay canciones preparadas: python tools/make_menu_music.py" }
if (-not $Ip) { $Ip = (Get-Content (Join-Path $root "build\wii-ip.txt")).Trim() }

function Connect-Game([int]$seconds) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    do {
        $c = New-Object Net.Sockets.TcpClient
        try { if ($c.ConnectAsync($Ip, 4301).Wait(2000) -and $c.Connected) { return $c } } catch { }
        $c.Close()
        Start-Sleep -Milliseconds 500
    } while ($sw.Elapsed.TotalSeconds -lt $seconds)
    throw "El juego no responde en ${Ip}: ¿está abierto y con WiFi?"
}
function Read-Reply($stream, [int]$count) {
    $buf = New-Object byte[] $count
    $got = 0
    while ($got -lt $count) {
        $n = $stream.Read($buf, $got, $count - $got)
        if ($n -le 0) { throw "La Wii ha cortado la conexión (¿versión antigua del juego? Manda antes la nueva con deploy.ps1)" }
        $got += $n
    }
    return [Text.Encoding]::ASCII.GetString($buf).Trim()
}

$names = @(Get-Content (Join-Path $Dir "lista.txt") | Where-Object { $_ })
$files = $names + "lista.txt"   # la lista, al final: así no suena una canción a medias
$i = 0
foreach ($name in $files) {
    $i++
    $bytes = [IO.File]::ReadAllBytes((Join-Path $Dir $name))
    $c = Connect-Game $(if ($i -eq 1) { $WaitSec } else { 15 })
    try {
        $s = $c.GetStream()
        $s.ReadTimeout = 60000
        $s.WriteTimeout = 60000
        $len = $bytes.Length
        $hdr = New-Object byte[] 48
        [Text.Encoding]::ASCII.GetBytes("HKFL").CopyTo($hdr, 0)
        foreach ($k in 0..3) { $hdr[4 + $k] = ($len -shr (24 - 8 * $k)) -band 255 }
        [Text.Encoding]::ASCII.GetBytes($name).CopyTo($hdr, 8)
        $s.Write($hdr, 0, 48)
        $r = Read-Reply $s 4
        if ($r -eq "HAVE") { Write-Host "[$i/$($files.Count)] ${name}: ya estaba"; continue }
        if ($r -eq "NODI") { throw "El juego no encuentra su carpeta en la SD o el USB: instálalo antes con scripts/install-wifi.ps1" }
        if ($r -ne "SEND") { throw "La Wii no acepta ${name}: $r" }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $s.Write($bytes, 0, $len)
        $r = Read-Reply $s 3
        if ($r -ne "OK") { throw "La Wii no ha podido guardar $name (¿SD llena o protegida?)" }
        Write-Host ("[{0}/{1}] {2}: {3:N1} MB en {4:N0} s" -f $i, $files.Count, $name, ($len / 1MB), $sw.Elapsed.TotalSeconds)
    } finally { $c.Close() }
}
Write-Host "Listo: $($names.Count) canciones en la Wii"
