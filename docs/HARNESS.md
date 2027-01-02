# Harness de desarrollo

Todo lo que permite programar, probar y ajustar el juego sin depender de que el usuario esté delante de la tele.

## El ciclo
```
editar código ─► compilar ─► probar en Dolphin (capturas + teclas) ─► mandar a la Wii (en caliente)
      ▲                                                                      │
      └──── calibrar con la réplica ◄── datos reales del mando (telemetría) ◄┘
```

## 1. Compilar — `scripts/build.ps1`
| Comando | Resultado |
|---|---|
| `scripts/build.ps1` | `build/boot.dol`: versión para jugar (arranca en el título) |
| `scripts/build.ps1 -Test -Scene N` | `build-test/boot.dol`: arranca en la escena N y activa `DEBUG_INPUT` (1/2/− = golpes simulados) |
| `scripts/build.ps1 -Test -Scene N -Extra "-DDEMO_POINTER"` | además, defines extra; `DEMO_POINTER`: el puntero del mando 1 se pasea solo por la pantalla (para probar menús y grabar vídeos: en Dolphin el ratón no siempre llega) |
| `scripts/build.ps1 -Test -Scene 12 -Extra "-DDEMO_DPAD"` | pala: el mando 1 mueve la mira solo con la cruceta (siete toques a cada lado), para probarla sin teclas (Dolphin sin el foco) |
| `scripts/review.ps1 -Scenes "1:12" -Shots 12 -Extra "-DHOME_DEMO"` | menú HOME: principal, mandos y reconectar |
| `scripts/review.ps1 -Scenes "0:22" -Shots 44 -Music -KeepVideo -Audio` | la intro con la canción. Con `-Extra "-DDEMO_SKIP=4"` se salta sola a los 4 s. Sin `-Music`, la versión pública (portada directa) |
| `scripts/review.ps1 -Scenes "26:20,27:20,25:20" -Songs -KeepVideo -Audio` | la victoria (o los menús) con las canciones de `musica/menu/wii`, en una SD virtual aparte que se borra al acabar |
| `python tools/make_music.py cancion.m4a` | prepara la canción (`musica/intro.adp`, fuera de git); `build.ps1 -Wii` o `-Music` la meten |
| `python tools/make_music_page.py` | hace `musica/ajustar.html` (abrir en Chrome): escuchar, mover dónde empieza cada canción de los menús y generar el prompt con los ajustes, que van a `musica/menu/puntos.json`. Con `--embed`, un solo archivo con las canciones dentro para otro aparato (no publicarlo) |
| `python tools/make_menu_music.py` | prepara las canciones de los menús (`musica/menu/*.m4a` → `musica/menu/wii`) |
| `scripts/send-music.ps1 [-Ip 127.0.0.1]` | las manda por WiFi al juego abierto, a la SD de la Wii; solo las que falten |
| `scripts/review.ps1 -Scenes "10:36" -Shots 36 -Extra "-DDEMO_SERVE"` | pala: el mando 1 saca solo (normal, dejada, largo, pronto y lado malo; `DEMO_SERVE=4` empieza por el último) |
| `scripts/review.ps1 -Scenes "10:20" -Shots 40 -Extra "-DDEMO_SERVE=5 -DDEMO_RALLY"` | pala: además se coloca y golpea solo: lado bueno, dudoso (rojo), bueno y contrario (no le da) |
| `scripts/review.ps1 -Scenes "24:45" -Shots 3 -Extra "-DSIM_SHOTS=4000"` | pala: 4000 golpes al azar juzgados con las reglas; en pantalla, `txarto` tiene que ser 0, y `moreak … kanpora` (morados que caen fuera), también 0. `frontis`/`horma` = velocidad > z del bote, flojo / a tope, por tipo de golpe. `harmailan jo A (iritsi B) bigarren botea C / D` = de D golpes buenos, a cuántos se les puede dar subido en la grada, a cuántos de esos se llega corriendo desde el centro y en cuántos el segundo bote cae en ella. `kanpo N (more M)`: M (morados fuera en el juego) tiene que ser 0. `eskuinetik` = fuera por la derecha (por la mira); `arrisku` = golpes arriesgados que salen fuera (casi todos); `harmaila a/b m` = de b golpes que botan dentro, cuántos ponen la diana en la grada (tiene que ser 0) y a cuántos m de la raya. Repetirlo al tocar la física o los golpes |
| `scripts/review.ps1 -Scenes "10:34" -Shots 60 -Extra "-DDEMO_SERVE=5 -DDEMO_RALLY -DDEMO_SECOND"` | pala: deja pasar la primera diana y le da en la segunda (pared de atrás): la racha tiene que subir. Con `-DDEMO_AIM=0.6f`, apuntando hacia el lado abierto (dianas junto a la grada) |
| `scripts/review.ps1 -Scenes "10:30" -Shots 60 -Extra "-DDEMO_SERVE=5 -DDEMO_RALLY -DDEMO_STAND"` | pala: tras el saque, golpes que obligan a subir a la grada (coloca al jugador a la derecha): tiene que saltar los escalones y darle desde arriba |
| `scripts/review.ps1 -Scenes "11:80" -Shots 3 -Extra "-DBOT_STATS=60"` | pala: cuánto falla cada nivel de CPU. Un lado no falla y tira la mitad pegado a la pared; el otro cambia de nivel en cada tanto. Por nivel: `jo`/`kanpo` = golpes suyos y cuántos se van fuera, `bola`/`huts`/`ez iritsi` = bolas que le llegan, a las que no le da y a las que no llega; `PARETA` = junto a la pared, `BESTE` = el resto. 29/12: pierden 29 / 9 / 1 % de las bolas (Erraza / Normala / Zaila). Con `-DDEV_LEVEL=0..2` se elige el nivel en las escenas 19 y 20 |
| `scripts/review.ps1 -Scenes "20:130" -KeepVideo -Audio -Extra "-DDEMO_VIDEO"` | pala, binaka: partido de demostración para enseñar en vídeo (Z, dejadas, grada). El mando 1 lo mueve un guion y los otros tres son CPU. Deja `video.avi` y el sonido (`*dspdump1.wav`) en `build/review/<Name>/`, a velocidad real; se juntan con ffmpeg (el de `imageio_ffmpeg`) recortando 12 px de arriba, donde van las marcas |
| `scripts/review.ps1 -Scenes "20:28" -Shots 60 -Extra "-DDEMO_SERVE=5 -DDEMO_RALLY -DDEMO_CLAIM"` | pala, binaka: la pelota le toca siempre al compañero y se pide con Z: "Nirea!", la diana cambia de dueño y le da. Con `-DALL_HUMAN=4`, entre personas (se la piden una y otra vez) |
| `scripts/review.ps1 -Scenes "20:9" -Extra "-DALL_HUMAN=4"` | pala con 2, 3 o 4 personas sin mandos: cada indicador con un golpe distinto |
| `scripts/build.ps1 -Scene 8 -OutDir build-rec` | `build-rec/boot.dol`: escena N **sin** `DEBUG_INPUT` (para mandar a la Wii; también vale `make OUTDIR=build-rec DEFS='-DSTART_SCENE=8'` en MSYS2) |

`START_SCENE` (en `src/scenes/dev.cpp`): 0 título · 1 menú · 2 preparar partida · 3 elegir Mii (`-Extra "-DMII_PLAYERS=N"`, empieza en el jugador N) · 4 récords · 5 entrenamiento ·
6 lehiaketa 4 CPU a la vez · 7 entrenamiento con la CPU · 8 Kolpe proba · 9 galería de Miis (de cerca; el zoom cambia
solo cada 4 s) · **pala**: 10 entrenamiento · 11 CPU contra CPU · 12 jugador contra la CPU · 13 entrenamiento de la CPU ·
14 kolpe proba de la pala (latigazo, grabación guiada S/F/B) · 15 CPU Zaila contra CPU Zaila a 2 tantos (para ver
el final, los resultados y las biparetas) · 16 animaciones del pelotari de cerca · 17 Aukerak (ajustes) · 18 la CPU hace de jugador 1 contra la CPU, con
su guía del suelo a la vista y la cámara encuadrándolo (para grabar cómo se juega) · **pala binaka**: 19 cuatro CPU a 2 tantos (final y
resultados binaka) · 20 jugador 1 con una CPU contra dos CPU · 21 Posizioak (`-Extra "-DPOS_PLAYERS=N"`, 1-4 jugadores) · **pantalla de victoria directa**: 25 pala, 26 binaka, 27 aizkolaritza (`-DVICTORY_PLAYERS=N`), 28 todos los bailes y lamentos a la vez · 24 pala: la CPU imita a una persona y cuenta golpes, a 8× (`-Extra "-DSIM_ASSIST=0"` = sin ayudas, para comparar; `-DSIM_SERVES=1` = solo saques; `-DSIM_LATE_S=0.12f` = golpes tardíos) ; `-DSIM_GOOD -DSIM_LATE_S=0.0f` = jugador bueno, para ver acelerarse el peloteo. En pantalla: `diana jauzi` y `marka` = veces que se mueven solas (tienen que ser 0), `hegaldia` = s hasta el bote según la velocidad acumulada, `bigarren diana a/b` = pelotas con segunda ocasión, `ikusten` = frames en los que se ve · **escenarios sin interfaz**: 22 plaza y 23 frontón (una vista cada 2 s; 12 s = todas). La escena 10 empieza con el tutorial
animado (sin tocar nada avanza solo).
Sin teclas (Dolphin sin el foco): `-Scene 2 -Extra "-DSETUP_PREVIEW=PJ"` abre "preparar partida" de la pala directamente en
el paso P (`enum Step` de `setup.cpp`: 0 kirola, 1 modua, 2 jokalariak, 3 tantoak, 4 maila, 5 elegir Mii, 6 Posizioak)
con J jugadores; p. ej. `21` = cuántos jugadores. Posizioak es otra escena: la 21.
Con `-Test`, en la pala 1 = latigazo desde la derecha y 2 = desde la izquierda; abajo/arriba = dejada/largo; el saque con A (X en Dolphin) y el stick del Nunchuk con WASD. **Al crear algo nuevo, añadir su número.**

Solo se recompila todo si cambian los defines de esa carpeta (`<carpeta>/defs.txt`); si no, solo lo editado.

## 1b. Revisión visual — `scripts/review.ps1` (lo primero que hay que usar)
**Una compilación y un arranque** recorren varias escenas; sale una lámina por escena. 8 escenas (94 s de juego) ≈ 55 s.
```
scripts/review.ps1 -Name antes                                        # las 8 escenas principales
scripts/review.ps1 -Scenes "6:20,11:25" -Name despues -Compare antes  # escena:segundos, comparado con "antes"
```
- Deja en `build/review/<Name>/`: `NN-lamina.png` (6 momentos), `NN-MM.png` (cada uno a tamaño nativo de la Wii),
  `NN-antes-despues.png` y `datos.json`. **Abrir las láminas**: los números no dicen si algo queda feo.
- Números: `quemado` (% de blanco puro), `negro`, `color` (saturación media), `kvert` (miles de vértices de `drawMesh`,
  sin las piezas de los Miis). Sirven para detectar cambios entre dos revisiones, no como nota.
- Cómo va: `-DSCENE_TOUR=esc,seg,…` (`src/scenes/dev.cpp`) cambia de escena solo, con paso fijo y la misma semilla, y pinta
  una marca de cuadros arriba a la izquierda que lee `tools/review_sheet.py`. Con la misma lista
  `-Scenes` las jugadas salen **idénticas** (comprobado: diferencia 0); si cambia la lista, los peloteos cambian. Para
  comparar, repetir la misma lista.
- No toca la configuración de Dolphin (`-C`), no necesita el foco y borra su vídeo (`-KeepVideo` lo guarda). Se niega a
  empezar si Dolphin ya está abierto.
- No pulsa botones: para lo que dependa de pulsar, `keys.ps1`, o una escena de prueba nueva en `dev.cpp`.

## 1c. Rendimiento
- En la Wii: con `tools/telemetry.py` conectado sale cada 2 s `perf cpu … gpu … max … perdidos … vert …` (ms). También en
  pantalla con `-Extra "-DSHOW_PERF"`. `cpu + gpu` tiene que quedar por debajo de 16,7 ms.
- En Dolphin esos tiempos **no valen**; `kvert` sí.

## 2. Probar en Dolphin
- `scripts/run.ps1 [-Dol ruta] [-Wait]` cierra Dolphin si estaba abierto y arranca el .dol (`-Wait` espera a que aparezca la ventana).
- `scripts/screenshot.ps1 -Name x` → `build/screenshots/x.png` (abrir la imagen para verla). Usa
  PrintWindow: captura aunque Dolphin esté tapado y **no le quita el foco** al usuario (`-Focus` = método antiguo).
- `scripts/keys.ps1 X,DOWN,X,"K>",700,"M+250","K<"` pulsa teclas: X=A, Z=B, flechas, 1, 2, Q=−, E=+, ENTER=HOME,
  I/K/J/L inclinar, M/N/O swing, W/A/S/D stick del Nunchuk, LSHIFT/LCONTROL = Z/C; `"K+800"` mantener; `"K>"`/`"K<"` pulsar/soltar; un número = pausa en ms.
- Para varias capturas seguidas, unir en una cuadrícula con PIL y mirar una sola imagen.
- Probar siempre la CPU (escenas 6 y 7; en la pala 11 y 13) tras tocar animaciones o la escena de partida.
- Dolphin no sirve para el tacto del gesto (no gira más de 90°): eso se valida en la Wii con telemetría.

- **Vídeo para el usuario** (cuando no está en casa): `scripts/record.ps1 -Dol build-test/boot.dol -Seconds 75 -Name x`
  vuelca cada fotograma de Dolphin (vale con la pantalla apagada, donde PrintWindow sale en blanco) y deja
  `build/screenshots/x.gif`; mostrarlo o enlazarlo al usuario (`SendUserFile` en Claude Code, enlace/artifact en Antigravity). Restaura la configuración de Dolphin al terminar.
  Para un **MP4** (mejor que el GIF para una partida): el ffmpeg de `imageio_ffmpeg`
  (`python -c "import imageio_ffmpeg;print(imageio_ffmpeg.get_ffmpeg_exe())"`) con
  `-framerate 60 -i build/dump-…/Frames/framedump_%d.png -frames:v N -vf scale=1280:-2,format=yuv420p -c:v libx264`;
  el último fotograma suele quedar cortado (Dolphin se cierra a la fuerza): dejarlo fuera con `-frames:v`.
- **Puntero en Dolphin** (ratón): solo con la ventana de Dolphin con el foco (p. ej. tras `keys.ps1`) y moviendo el
  ratón poco a poco (`SetCursorPos` a saltos no llega).
- Dolphin tarda entre 8 s (medido el 23/12) y 40 s en abrir la ventana: esperar con un bucle, no darlo por colgado.

## 2b. Miis de verdad en Dolphin — `scripts/pull-miis.ps1`
Con el juego abierto en la Wii (versión con "HKPL"), copia `RFL_Res.dat` y `RFL_DB.dat` de la consola a la NAND de
Dolphin (`D:\Tools\Dolphin\Dolphin-x64\User\Wii\shared2\...`). Solo hace falta una vez. Son ficheros de Nintendo de la
consola del usuario: **nunca al repositorio**.
- **`RFL_Res.dat` no está en la NAND de la Wii** (va dentro de cada juego): `pull-miis.ps1` solo trae `RFL_DB.dat`. Las
  piezas se sacaron del disco de Wii Sports Resort (CleanRip por wiiload → USB; `DolphinTool extract` de
  `Common/Kokeshi/common.carc`, Yaz0 + U8). Van a `User\Wii\shared2\FaceLib\` (Dolphin) y a `apps\herri-kirolak\` (USB).
- `scripts/wii-ls.ps1 /ruta/ …`: lista carpetas de la NAND con el juego abierto ("HKPL" con la ruta acabada en `/`).
  Solo rutas de Miis (`allowedPull` en `updater.cpp`); la nota `# nand: … (err N)` de la telemetría da el error de ISFS
  (-106 = no existe). `/title/.../content` no se puede listar desde el Homebrew Channel.
- **Cuerpos de Resort**: `python tools/mii_body.py D:\Tools\wsr-tmp\u8\Kokeshi\G3D D:\Tools\wsr-tmp\hk_body.bin` y copiar
  `hk_body.bin` a `User\Wii\shared2\FaceLib\` (Dolphin) y a `F:\apps\herri-kirolak\` (USB). Un tercer argumento elige la ropa de los jugadores: `vasca` (por defecto,
  `tools/mii_outfit.py`) o `resort` (la de los bolos). Es la versión 2 (`HKB2`:
  geometría, UV, oclusión y texturas de ropa); con un `hk_body.bin` viejo el juego usa los cuerpos propios.
  `tools/brres_mdl0.py x.brres x.obj` lista huesos y objetos de un modelo y lo exporta en reposo (para mirarlo);
  `tools/brres_tex0.py x.brres carpeta` vuelca sus texturas en PNG.

## 2c. Online — `scripts/online-test.ps1`
Arranca el servidor en local con una red mala simulada y varios Dolphin que se buscan y juegan solos (escena 30). Ejemplos en la cabecera.
```
scripts/online-test.ps1 -People "3,1" -Seconds 50 -Lag 120 -Jitter 30 -Shots 5
```
En `COMPROBACION`, `distinta`, los dos `distinto` y `rechazadas` tienen que ser 0 (`rechazadas` puede ser 1 si alguien ha salido y vuelto).
`retraso de cada pantalla` incluye lo que tarda el aviso. **Mirar también las capturas** (`-Shots`, las pantallas a la vez). `-Away`, `-Drop`,
`-Stall` y `-KillAfter` simulan cortes. Cada Dolphin ocupa unos 130 MB en D: mientras dura.
- Escena 29: las pantallas del online sin servidor, una cada 2 s (`review.ps1 -Scenes "29:16"`).
- `python server/test_server.py`: el servidor solo, en segundos. `python tools/online_ping.py ws://dominio/`: cómo de bien se llega a él.
- `server/host.txt` (no se sube): dirección del servidor que se mete al compilar.

## 3. Mandar a la Wii — `scripts/deploy.ps1 [-Dol ruta]`
0. Compilar antes con `scripts/build.ps1 -Wii` (`build-wii/boot.dol`, lo que manda `deploy.ps1` por defecto): lleva dentro
   las piezas y los cuerpos de los Miis (`game/mii/embedded`), así salen sin USB. No repartirla nunca.
1. Si el juego está abierto: **actualización en caliente** (TCP 4301). La Wii muestra "Eguneratzen…" y salta a la
   versión nueva sin pasar por el Homebrew Channel.
2. Si no: **wiiload** al Homebrew Channel (TCP 4299; el HBC tiene que estar abierto).
3. Busca la Wii por su MAC si la IP guardada (`build/wii-ip.txt`) no responde.
- Instalarla para jugar sin PC: `scripts/install-usb.ps1 -Drive F` (USB `ESD-USB`; conserva `save.dat`).
- Lo mismo **por WiFi**, en la SD que la Wii tiene puesta: `scripts/build.ps1 -Wii` y `scripts/install-wifi.ps1` con el Homebrew Channel abierto
  (manda un ZIP; en la tele hay que aceptar). `deploy.ps1` no instala: solo arranca la versión nueva. El ZIP tampoco se reparte.

## 4. Telemetría (datos reales del mando)
- El juego envía cada lectura del Wii Remote por TCP 4300 (y notas `# …` de depuración, p. ej. del actualizador).
- Recibir en segundo plano: `python -u tools/telemetry.py <IP> build/telemetria.csv >> build/telemetria.log`
  (se reconecta solo; `Get-Content build/telemetria.log -Tail 20` da un resumen cada medio segundo).
- **Grabación guiada**: en Kolpe proba (o la prueba del gesto del deporte), botón 1. La pantalla pide el gesto
  (ESKUINA / EZKERRA…) y la etiqueta viaja en la telemetría. También: flechas ←/→ o +/− para marcar gestos a mano.
- Copiar la sesión útil a `tuning-data/AAAA-MM-DD-<qué>.csv` (desde la línea `# conexion` correspondiente).

## 5. Analizar y calibrar (`tools/`)
| Script | Para qué |
|---|---|
| `replay_whip.py [--variantes] [--lado] [csv…]` | Réplica del latigazo (`stepWhip`): golpes fuertes detectados y retraso. **Mantener idéntica a input.cpp** |
| `replay_detector.py <csv…>` | Réplica del detector de `input.cpp`: aciertos por gesto etiquetado. **Mantener idéntica a input.cpp** |
| `analyze_gestures.py <csv> [paso]` | Ver gesto a gesto las lecturas (marcados con +/−) |
| `compare_sides.py <csv>` | Rasgos de los gestos ← frente a → |
| `telemetry.py` | Receptor |
Patrón de análisis que funcionó: extraer rasgos por gesto → separación (Fisher) por rasgo → LDA con 2–4 rasgos y
validación dejando uno fuera → poner pesos en `tuning.h` → comprobar con `replay_detector.py` → mandar.

## 6. Recursos
- Fuente: `python tools/bake_font.py assets/fonts/Nunito-Variable.ttf data/font.bin`
- Sonidos (sintetizados): `python tools/gen_sfx.py data`
- Cargador de la actualización en caliente: `sh tools/booter/build.sh` (en el bash de devkitPro) → `data/booter.bin`

## Skills del proyecto (`.claude/skills/`, cargadas en Antigravity vía `.agents/skills.json`)
`pulir`, `probar-en-dolphin`, `mandar-a-wii`, `calibrar-gesto`, `nuevo-juego`: procedimientos paso a paso de lo anterior.

Telemetría de pala: `# pala …` = cada golpe (`diana=1` si fue en la segunda ocasión); `# pala lado malo …` = por el lado contrario, no le dio; `# tanto: motivo x z pierde golpeo` = cómo acabó cada tanto; `vel=` = × de velocidad acumulada en el peloteo.
