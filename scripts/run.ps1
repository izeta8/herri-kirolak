# Abre build/boot.dol en Dolphin (cierra antes cualquier Dolphin abierto).
# Con -Wait espera hasta que aparezca la ventana (en este PC suele tardar ~40 s).
param([string]$Dol = "", [switch]$Wait, [int]$TimeoutSec = 120)
$root = Split-Path $PSScriptRoot -Parent
if (-not $Dol) { $Dol = Join-Path $root "build\boot.dol" }
$dolphin = "D:\Tools\Dolphin\Dolphin-x64\Dolphin.exe"
Get-Process Dolphin -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500
Start-Process $dolphin -ArgumentList @("-b", "-e", "`"$Dol`"")
Write-Host "Dolphin lanzado con $Dol"
if ($Wait) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    do {
        $p = Get-Process Dolphin -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
        if ($p) {
            Write-Host ("Ventana lista en {0:N1} s" -f $sw.Elapsed.TotalSeconds)
            return
        }
        [Threading.Thread]::Sleep(1000)
    } while ($sw.Elapsed.TotalSeconds -lt $TimeoutSec)
    throw "Dolphin no abrió la ventana en $TimeoutSec s"
}
