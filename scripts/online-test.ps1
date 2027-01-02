# Online sin manos: arranca el servidor con una red mala de mentira y varios Dolphin que se buscan y juegan solos (escena 30).
# El servidor compara lo que ve cada consola: al acabar tiene que salir "distinta=0" y "distinto=0".
#   scripts/online-test.ps1                                   -> 1 contra 1, 80 ms de ida y vuelta
#   scripts/online-test.ps1 -People "2,2" -Seconds 120        -> binaka, dos en cada consola ("3,1", "1,1,1,1"...)
#   -Lag 150 -Jitter 40 -Stall 12:0.8 -Drop 25                -> atascos de 0,8 s cada 12 s y un corte cada ~25 s
#   -KillAfter 30                                             -> cierra la última consola a los 30 s (tiene que seguir la CPU)
#   -OnlyBuild; luego -NoBuild -Id 1, -Id 2…                  -> varias pruebas a la vez, cada una con su puerto y sus carpetas
#   -Away 8:20 -Points 9                                      -> la 2.ª consola se queda sin red del s 8 al 28: la sustituye la CPU y luego vuelve
#   -Tag sala -Extra "-DONLINE_CODED"                          -> con sala y código en vez de buscar rival
#   -Tag home -Extra "-DONLINE_SLEEP"                         -> la 2.ª consola abre HOME 22 s a mitad de partido
#   -Shots 3                                                  -> capturas de todas las pantallas a la vez, en build-online/shots
# Dolphin va a velocidad real (el reloj del partido es el de verdad). No toca la configuración del usuario: usa copias.
param([string]$People = "1,1", [int]$Seconds = 60, [int]$Lag = 80, [int]$Jitter = 15, [string]$Stall = "", [double]$Drop = 0,
      [int]$KillAfter = 0, [int]$Shots = 0, [int]$Id = 0, [int]$Points = 2, [string]$Away = "", [string]$Extra = "", [string]$Tag = "", [switch]$NoBuild, [switch]$OnlyBuild)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$tool = "D:\Tools\Dolphin\Dolphin-x64"
$Port = 8765 + $Id
$work = Join-Path $root ("build-online" + $(if ($Id) { "\prueba$Id" }))
if (-not $Id -and -not $OnlyBuild -and (Get-Process Dolphin -ErrorAction SilentlyContinue)) { throw "Dolphin ya está abierto (¿lo usa el usuario?): ciérralo antes" }
New-Item -ItemType Directory -Force $work | Out-Null
$counts = @($People -split "," | ForEach-Object { [int]$_ })
$doubles = if (($counts | Measure-Object -Sum).Sum -gt 2) { 1 } else { 0 }
if (-not $NoBuild) {
    # Una compilación por cada "cuánta gente hay en la consola", a la vez (cada una en su carpeta)
    $jobs = foreach ($c in ($counts | Select-Object -Unique)) {
        Start-Job -ArgumentList $PSScriptRoot, $c, $doubles, $Extra, $Tag {
            param($dir, $c, $d, $extra, $tag)
            & (Join-Path $dir "build.ps1") -OutDir "build-online$c$d$tag" -Extra "-DSTART_SCENE=30 -DONLINE_AUTO=$c -DONLINE_DOUBLES=$d -DONLINE_HOST=127.0.0.1:8765 $extra"
        }
    }
    $jobs | Wait-Job | Out-Null
    foreach ($j in $jobs) {
        $out = Receive-Job $j -ErrorAction SilentlyContinue
        $out | Where-Object { $_ -match "error|warning:" } | ForEach-Object { Write-Host $_ }
        if ($j.State -ne "Completed") { throw "No compila" }
    }
    $jobs | Remove-Job
}
if ($OnlyBuild) { return }
$log = Join-Path $work "server.log"
$srvArgs = @("`"$root\server\server.py`"", "--port", $Port, "--lag", $Lag, "--jitter", $Jitter, "--code", 4721, "--points", $Points, "--check")
if ($Away) { $srvArgs += @("--away", $Away) }
if ($Stall) { $srvArgs += @("--stall", $Stall) }
if ($Drop) { $srvArgs += @("--drop", $Drop.ToString([Globalization.CultureInfo]::InvariantCulture)) }
$server = Start-Process python -PassThru -WindowStyle Hidden -ArgumentList $srvArgs -RedirectStandardError $log -RedirectStandardOutput "$log.out"
$wiis = @()
try {
    for ($i = 0; $i -lt $counts.Count; $i++) {
        $user = Join-Path $work "user$i"
        if (-not (Test-Path $user)) {
            New-Item -ItemType Directory -Force $user | Out-Null
            Copy-Item "$tool\User\Config", "$tool\User\Wii" $user -Recurse
        }
        $dol = Join-Path $root "build-online$($counts[$i])$doubles$Tag\boot.dol"
        if ($Id) {  # el mismo ejecutable con otro puerto escrito encima
            $raw = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($dol)).Replace("127.0.0.1:8765", "127.0.0.1:$Port")
            $dol = Join-Path $work "boot$i.dol"
            [IO.File]::WriteAllBytes($dol, [Text.Encoding]::GetEncoding(28591).GetBytes($raw))
        }
        $wiis += Start-Process "$tool\Dolphin.exe" -PassThru -ArgumentList @("-b", "-u", "`"$user`"", "-C", "Dolphin.Core.EmulationSpeed=1", "-C", "Dolphin.DSP.Volume=0", "-C", "Dolphin.Core.WiiSDCard=False", "-e", "`"$dol`"")
    }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while (-not (Select-String -Path $log -Pattern "huecos" -Quiet)) {
        if ($sw.Elapsed.TotalSeconds -gt 35) { throw "El partido no ha empezado en 35 s: mira $log" }
        Start-Sleep -Milliseconds 300
    }
    Write-Host ("Partido en marcha a los {0:N0} s" -f $sw.Elapsed.TotalSeconds)
    $sw.Restart()
    $shot = 0
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        Start-Sleep -Milliseconds 250
        if ($KillAfter -and $sw.Elapsed.TotalSeconds -ge $KillAfter -and -not $wiis[-1].HasExited) { Stop-Process -Id $wiis[-1].Id -Force; Write-Host "Consola cerrada" }
        if ($shot -lt $Shots -and $sw.Elapsed.TotalSeconds -ge ($shot + 1) * $Seconds / ($Shots + 1)) {
            $shot++
            & python (Join-Path $root "tools\shot_windows.py") (Join-Path $work "shots\$shot") @($wiis | Where-Object { -not $_.HasExited } | ForEach-Object { $_.Id })
        }
    }
} finally {
    foreach ($w in $wiis) { if (-not $w.HasExited) { Stop-Process -Id $w.Id -Force } }
    Start-Sleep -Milliseconds 500
    for ($i = 0; $i -lt $counts.Count; $i++) { Remove-Item (Join-Path $work "user$i"), (Join-Path $work "boot$i.dol") -Recurse -Force -ErrorAction SilentlyContinue }  # las copias de esta prueba
    if (-not $server.HasExited) { Stop-Process -Id $server.Id -Force }
}
Get-Content $log -Encoding UTF8 | Select-Object -Last 45
