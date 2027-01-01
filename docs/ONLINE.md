# Online (pala) — diseño

Estado: **diseño, nada implementado** (02/01/2027). Rama `online-pala`. Lo marcado «por comprobar» es una suposición.

## Qué queremos (entrevista con el usuario, 02/01/2027)
- Pala entre casas, Wii o Dolphin indistintamente.
- **Salas con código** para amigos y **matchmaking** con desconocidos. Elo, más adelante.
- **Cualquier reparto** de personas: 1 o más por consola, 1+1, 2+2, 3+1, 2+1+1, 1+1+1+1. En el 3+1, compañeros de
  equipo pueden estar en casas distintas.
- Servidor en su home lab: contenedor LXC de Proxmox con Ubuntu Server, **sin abrir puertos**, por Cloudflare Tunnel.
- Si alguien se cae: se espera unos segundos y, si no vuelve, sigue la CPU.

## Conexión
```
Wii / Dolphin ── WebSocket sobre TCP, puerto 80 ──> Cloudflare ── túnel (cloudflared) ──> servidor en el LXC
```
- El túnel no da UDP público a un cliente sin software de Cloudflare: por eso WebSocket, siempre saliendo de la consola.
- **Por comprobar, lo primero de todo:** que Cloudflare acepte el WebSocket en el puerto 80 sin TLS. «Always Use HTTPS»
  tiene que estar desactivado para ese subdominio. Si no se puede: TLS en la Wii (mbedTLS) o una máquina mínima en la nube.
- Va **sin cifrar** entre la consola y Cloudflare: nunca contraseñas ni datos personales.
- Con TCP, un paquete perdido retrasa los siguientes. Se acepta porque mandamos pocos mensajes y la pelota no depende de
  recibir su posición en cada frame. Medirlo con la WiFi de la Wii antes de seguir.
- Cloudflare puede cortar conexiones (inactividad, reinicios): latido periódico y reconexión con el identificador de la partida.
- Un solo hilo de red (ver `WII-NOTAS.md`): el online comparte el de telemetría, con colas hacia el juego. Ese hilo duerme
  10 ms por vuelta; en partida online hay que bajarlo.
- El repo es público: la dirección del servidor no se sube. Va en un fichero de la SD.

## Cómo se esconde la latencia
La latencia existe siempre; se esconde en el vuelo de la pelota al frontis y de vuelta.
1. **Cada consola manda en sus jugadores.** El golpe se resuelve al instante donde está el mando, con las ventanas de ahora.
2. `doHit` tiene azar: no se envía el gesto, se envía el **resultado** (posición y velocidad de la pelota, calor del peloteo, golpeador).
3. La pelota va a pasos fijos (`Ball::step`): con el mismo inicio, las demás calculan el mismo vuelo. Comprobar Wii contra Dolphin.
4. Reloj de partida común, ajustado con ida y vuelta al servidor. Quien recibe un golpe **adelanta** la pelota el tiempo
   transcurrido y suaviza el salto en el dibujo, antes de que llegue al frontis.
5. Los pelotaris ajenos se dibujan interpolados, con 10-15 posiciones por segundo.
6. `hitstop_` y cualquier pausa local no pueden parar la pelota común.

## Quién decide
- El servidor **no simula**: ordena. Cada golpe lleva su número; acepta el primer `GOLPE` o `TANTO` válido para el golpe n y
  descarta lo demás.
- El `TANTO` lo propone la consola del jugador al que le toca (es la que sabe si ha llegado). Las demás ven el segundo bote
  y esperan la confirmación: no suman el tanto por su cuenta.
- Pedir la pelota con Z entre compañeros de casas distintas: también lo ordena el servidor.
- CPU: la lleva una consola, la anfitriona; si se cae, pasa a otra.
- Online no hay pausa: HOME abre el menú, pero el partido sigue.

## Mensajes (binarios, big-endian, con versión)
`HOLA` (versión, jugadores locales) · `SALA_CREAR/ENTRAR/ESTADO` · `BUSCAR/CANCELAR` · `EMPIEZA` (huecos, tantos, quién saca) ·
`RELOJ` · `POSICION` · `SAQUE` · `GOLPE` · `PIDO` · `TANTO` · `SE_FUE/VUELVE` · `ADIOS`.
Versión distinta = no se juega, con un aviso para actualizar. La apariencia viaja como los datos del Mii; las piezas oficiales
no se envían nunca: quien no las tenga ve nuestros personajes.

## Matchmaking
Un grupo = una consola con 1-3 personas. Se juntan grupos hasta sumar 2 (banaka) o 4 (binaka). En salas con código, los huecos
libres los puede llevar la CPU; en matchmaking, al principio no.

## Servidor
`server/`: Python con asyncio y `websockets`, servicio de systemd en el LXC. Estado en memoria. Límites de tamaño, de mensajes
por segundo y de intentos de código. Solo escucha en local, para `cloudflared`. El Elo necesitará base de datos e identidad.

## Fases (cada una se prueba antes de pasar a la siguiente)
0. **Prueba de conexión**: servidor de eco y una escena de prueba que mida ida y vuelta, picos y cortes, en Wii y Dolphin.
   Si hay atascos frecuentes de más de medio segundo, replantear antes de tocar la pala.
1. **Salas**: crear, entrar con código, ver quién hay, salir.
2. **Banaka 1+1**: golpes, tantos, reloj, posiciones. Probar en local con retraso y cortes simulados.
3. **Cortes**: espera, reconexión y relevo de la CPU.
4. **Binaka con cualquier reparto**, incluido 3+1.
5. **Matchmaking**.
6. Elo (aparte).
