# Online (pala)

Estado (02/01/2027, rama `online-pala`): **implementado y probado en Dolphin contra un servidor local con red mala simulada**.
Sin probar: la Wii real y el paso por Cloudflare. Instalar el servidor: `server/README.md`. Pruebas: `docs/HARNESS.md` §2c.

## Qué queremos (entrevista con el usuario, 02/01/2027)
- Pala entre casas, Wii o Dolphin indistintamente.
- **Salas con código** para amigos y **matchmaking** con desconocidos. Elo, más adelante.
- **Cualquier reparto** de personas: 1 o más por consola, 1+1, 2+2, 3+1, 2+1+1, 1+1+1+1. En el 3+1, compañeros de
  equipo pueden estar en casas distintas.
- Servidor en su home lab: contenedor LXC de Proxmox con Ubuntu Server, **sin abrir puertos**, por Cloudflare Tunnel.
- Si alguien se cae: se espera unos segundos y, si no vuelve, sigue la CPU.

## Conexión
```
Wii / Dolphin ── WebSocket sobre TCP, puerto 80 ──> Cloudflare ── túnel (cloudflared) ──> server.py en el LXC (127.0.0.1:8765)
```
- El túnel no da UDP público a un cliente sin software de Cloudflare: por eso WebSocket, siempre saliendo de la consola.
- **Por comprobar, lo primero de todo:** que Cloudflare acepte el WebSocket en el puerto 80 sin TLS (`tools/online_ping.py`). «Always
  Use HTTPS» desactivado para ese subdominio. Si no se puede: TLS en la Wii (mbedTLS) o una máquina mínima en la nube.
- Va **sin cifrar** hasta Cloudflare: nunca contraseñas ni datos personales. Solo viajan el nombre y el aspecto del Mii.
- La dirección no se sube (repo público): `server/host.txt` al compilar u `online.txt` en la carpeta del juego.
- Un solo hilo de red (`telemetry::setNetTask`): en partido sube de prioridad y duerme 1,5 ms por vuelta.

## Cómo se consigue que todos vean lo mismo
1. **Decide una sola consola cada vez**: la dueña del jugador al que le toca (`token_`). Solo ella manda jugadas (`online::Event`):
   saque, golpe, petición con Z y tanto. El servidor comprueba el turno, las numera y las reparte a todas, también a quien las mandó.
2. Un golpe viaja como **resultado** (posición y velocidad exactas y el paso en el que ocurre), no como gesto: `doHit` tiene azar.
3. La pelota avanza a **pasos fijos** (240 por segundo, `Ball::stepN`): mismo inicio, mismo vuelo bit a bit.
4. **Reloj común** del servidor: en cada instante, todas las pantallas van por el mismo paso.
5. El **tanto** (con el marcador entero) lo dice quien tiene el turno. Las demás ven el bote, lo juzgan y **esperan** (`limbo_`): nadie
   canta dentro o fuera por su cuenta.
6. Lo que se sabe de antemano se manda antes: el golpe ya decidido, el bote del saque (`ONLINE_DROP_LEAD`) y la pelota que va a la chapa.
7. Si aun así un golpe llega tarde, se aplica en su paso, se adelanta la pelota y solo el **dibujo** se acerca en unos frames (`ballOff_`).
8. Los pelotaris ajenos: 20 posiciones por segundo y predicción corta (`ONLINE_POSE_*`). Los latigazos también se mandan.

Lo que **no** es igual: la cámara, que en cada casa sigue a los suyos. El campo no se refleja: la izquierda es la izquierda en todas.

### El reloj
`M = min(cap, max(floor, pared − base))`, en décimas de ms. El servidor manda `base/floor/cap` al parar y al seguir. Cada consola calcula
su diferencia con el servidor con el eco más rápido de los 16 últimos, y la corrige poco a poco (5 %).
**Nunca pasa de la hora del último eco + 0,5 s**: el eco garantiza que no falta ningún cambio de hora por llegar. Fallo que hubo: se usaba
"la última vez que llegó algo"; al reconectar llegaba el saludo antes que la hora nueva, el reloj saltaba lo que había durado la parada y esa
pantalla se quedaba 15 s congelada con otro marcador. Las pelotas comparadas salían iguales; se vio en las capturas. Ahora `--check` mide
también el retraso y el marcador de cada pantalla.

## Cortes
- 0,6 s sin noticias de una consola (o HOME abierto, o sin Nunchuk): **se para para todos** en el mismo paso, con un aviso.
- 15 s después, otra consola lleva a sus jugadores con la CPU. Si vuelve, los recupera **entre tantos**.
- Al volver, el servidor manda el partido y las jugadas desde el último tanto, y la consola lo reconstruye.
- La identidad la reparte el servidor (8 bytes al azar): dos Dolphin arrancan con el mismo reloj y sacaban el mismo número.
- El + abre el menú sin parar el partido.

## Salas y matchmaking
Código de 4 cifras, hasta 4 personas en hasta 4 consolas. El anfitrión elige banaka/binaka, nivel de la CPU y tantos; cada uno, su
hueco. La CPU ocupa los libres. Con «Bilatu aurkaria» el servidor junta grupos hasta llenar 2 o 4 huecos, sin CPU. Límite de
intentos de código por conexión. Sin Elo: necesitará base de datos e identidad.

## Dónde está
`src/engine/ws` (WebSocket) · `src/game/online` (sesión, protocolo, reloj) · `src/games/pala/pala_net.inc` (la pala en red) ·
`src/scenes/online_menu.cpp` (pantallas) · `server/server.py`. Mensajes: los `enum` de `online.cpp` y `server.py`, que tienen que
coincidir; si cambian, subir `PROTO` en los dos (versión distinta = no se juega y se avisa).

## Medido (Dolphin, 02/01/2027)
| Prueba (`scripts/online-test.ps1`) | Pelota igual / distinta | Marcador igual / distinto |
|---|---|---|
| 1+1, la 2.ª sin red 17 s | 62 / 0 | 227 / 0 |
| 2+2, 120 ± 30 ms, la 2.ª sin red 17 s | 45 / 0 | 223 / 0 |
| 1+1, HOME abierto 22 s | 67 / 0 | 259 / 0 |
| 1+1, 150 ± 40 ms, atascos de 0,8 s y cortes | 58 / 0 | 217 / 0 |
| 1+1+1+1, 100 ± 30 ms | 125 / 0 | 301 / 0 |

En la de cuatro consolas, sin cortes, las pantallas van de 0 a 190 ms por detrás del reloj, **contando lo que tarda el propio aviso**.
Con un corte o un atasco, una pantalla puede ir hasta 0,8 s desfasada un momento.

## Pendiente
1. `tools/online_ping.py` a través del túnel: si hay atascos frecuentes de más de medio segundo, replantear.
2. Wii contra Dolphin: que la pelota salga igual bit a bit (hasta ahora, solo Dolphin contra Dolphin) y el rendimiento (`# perf`).
3. Jugar con mandos de verdad, sobre todo el tacto del golpe y la Z entre casas.
4. Elo.
