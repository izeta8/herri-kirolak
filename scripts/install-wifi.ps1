# Instala el juego en la SD (o USB) que tenga puesta la Wii, por WiFi: queda en el menú del Homebrew Channel y se abre sin PC.
# El Homebrew Channel tiene que estar abierto (no el juego). En la tele pregunta si se extrae el ZIP: hay que decir que sí.
# El ZIP lleva build-wii/boot.dol (con ficheros de Nintendo): es solo para la Wii del usuario. No repartirlo ni subirlo.
param([string]$Dol = "", [string]$Ip = "", [switch]$OnlyZip)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
if (-not $Dol) { $Dol = Join-Path $root "build-wii\boot.dol" }
$zip = Join-Path $root "build-wii\herri-kirolak.zip"
python (Join-Path $root "tools\make_hbc_zip.py") $Dol (Join-Path $root "hbc\herri-kirolak") $zip
if ($LASTEXITCODE) { throw "No se pudo crear el ZIP" }
if ($OnlyZip) { return }
if (-not $Ip) { $Ip = (Get-Content (Join-Path $root "build\wii-ip.txt")).Trim() }
$c = New-Object Net.Sockets.TcpClient
try { $open = $c.ConnectAsync($Ip, 4299).Wait(3000) -and $c.Connected } catch { $open = $false } finally { $c.Close() }
if (-not $open) { throw "El Homebrew Channel no responde en ${Ip}: tiene que estar abierto y con WiFi" }
$env:WIILOAD = "tcp:$Ip"
& "C:\devkitPro\tools\bin\wiiload.exe" $zip
if ($LASTEXITCODE) { throw "wiiload falló ($LASTEXITCODE)" }
Write-Host "Enviado: en la tele, confirmar que se extraiga"
