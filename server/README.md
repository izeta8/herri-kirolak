# Servidor del online

Python, sin base de datos y sin escribir en disco. Junta a la gente (salas con código o matchmaking), da la hora a todos y ordena
las jugadas; no simula la pelota. Cómo funciona: [`docs/ONLINE.md`](../docs/ONLINE.md).

## Instalarlo en el LXC (Proxmox, Ubuntu Server)
No hace falta abrir ningún puerto: el servidor solo escucha en `127.0.0.1` y `cloudflared`, en el mismo contenedor, lo saca fuera.

1. Contenedor con Ubuntu Server: 1 núcleo, 512 MB de memoria y 4 GB de disco. Dentro, como root:
   ```
   apt update && apt install -y python3-venv
   mkdir -p /opt/herri-online && cd /opt/herri-online
   python3 -m venv venv
   ```
2. Copiar a `/opt/herri-online/` `server.py` y `requirements.txt`, y a `/etc/systemd/system/` `deploy/herri-online.service`:
   ```
   venv/bin/pip install -r requirements.txt
   systemctl enable --now herri-online
   journalctl -u herri-online -f
   ```
   Tiene que decir `escuchando en 127.0.0.1:8765`.
3. En el panel de Cloudflare, en el túnel (`cloudflared` instalado en este contenedor): nuevo *Public hostname* con un subdominio
   propio, tipo **HTTP**, URL `127.0.0.1:8765`.
4. En ese dominio, **la consola entra por el puerto 80 sin TLS**: «Always Use HTTPS» tiene que estar desactivado para ese
   subdominio (o con una regla de configuración solo para él), y sin reglas que redirijan a https ni «Access» delante.

## Comprobar que se llega (antes de encender la Wii)
Desde cualquier ordenador de fuera de la red, con el subdominio de verdad:
```
python tools/online_ping.py ws://SUBDOMINIO/
```
Mide la ida y vuelta, los picos y los cortes durante un minuto. **Esto es lo primero que hay que probar**: que Cloudflare acepte
WebSocket por el puerto 80 a través del túnel no está comprobado. Si sale una redirección (301), es «Always Use HTTPS».

## Decirle al juego dónde está
La dirección no se sube al repositorio (es público):
- al compilar: una línea con el subdominio en `server/host.txt` (git la ignora) y `scripts/build.ps1`;
- o en la consola: `online.txt` en la carpeta del juego, con `subdominio [puerto] [ruta]`. Manda sobre la otra.

## Pruebas
- `python server/test_server.py`: el servidor con consolas de mentira, en unos segundos.
- `scripts/online-test.ps1`: varios Dolphin jugando solos con una red mala simulada, y comparación de lo que ve cada uno.
