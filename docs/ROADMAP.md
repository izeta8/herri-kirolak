# Roadmap

## Calidad: lo siguiente, por orden (análisis del 23/12/2026)
- [x] Revisión visual con láminas (`scripts/review.ps1`), lista `docs/CALIDAD.md`, skill `pulir`, medidor en la telemetría
- [x] Pala: las columnas tapaban la cancha con la cámara fuera de su fila · menú: "Jokalariak" y "Errekorrak" se salían de la
  tarjeta · Miis con la piel y la ropa blanca quemadas (`MII_AMBIENT`, relleno frontal)
- [ ] **Medir en la Wii** (`# perf`) la plaza con texturas: ~108 mil vértices en los menús y ~166 mil en la lehiaketa de 4
  (antes 211 y 294 mil). Mirar también `gpu`: las texturas gastan relleno
- [x] **Texturas en los escenarios** (23/12/2026): plaza, tronco y frontón; cielo, nubes y cristales luminosos. Validar en la tele
- [x] **Elegir Mii uno por uno** antes de la partida (sin repetir) y fuera el menú Jokalariak (23/12/2026). Validar en la Wii con
  2-4 mandos (cada uno con el suyo) y en 4:3
- [x] **Pala: el golpe entra y va a la mira** (23/12/2026): detector más rápido, más margen para las personas, menos desvío y la
  mira dibujada a la altura a la que pega la pelota
- [x] Pala: el lado del gesto cuenta, diana de colores y tipo de golpe con arriba/abajo (23/12/2026)
- [x] Pala: marca de bote y camino de la pelota visibles desde el sofá (23/12/2026)
- [x] Miis buenos en la Wii sin depender del USB: `build.ps1 -Wii` (23/12/2026; falta confirmarlo en la consola)
- [ ] Rendimiento en la Wii: una pantalla anterior al partido (420 mil vért.) pasa de 16,7 ms de GPU y va a la mitad de fotogramas; volver a medir con los Miis buenos
- [x] Portada nueva: logo dibujado, plaza y protagonistas (23/12)
- [x] Pala: paleta nueva según la foto del usuario, también en la portada y el icono (29/12/2026)
- [x] Pala: contracancha de 5 m, la grada ya no se come la diana de la segunda ocasión (29/12/2026)
- [x] Pala: el peloteo se acelera con los golpes buenos; dianas fijas y la segunda a media opacidad (29/12/2026)
- [x] Pala: la fuerza manda en la velocidad (también en dejadas) y el morado siempre cae dentro (29/12/2026)
- [ ] Pala: ver en la Wii si el golpe en morado da un tirón (`# perf`): `inShot` puede simular varios tiros
- [ ] Pala: validar en la Wii, con dos jugadores buenos, la aceleración (`RALLY_GAIN`, `RALLY_MAX`; `vel=` en la telemetría) y si
  gusta la segunda diana (`GUIDE_GHOST_A`) y la cámara más abierta que necesita
- [x] Pala: la grada tiene suelo; se sube a saltos y la pelota bota en ella (29/12/2026)
- [ ] Pala: probar en la Wii subir a la grada (sale sobre todo con biparetas fuertes; ~2,5 % de los golpes al azar) y mirar `# perf`
- [x] Pala, binaka: pedir la pelota con Z ("Nirea!") y más preferencia de la persona sobre su CPU (29/12/2026)
- [x] Pala: los 3 niveles de CPU reajustados: Zaila casi nunca falla, Normala a veces, Erraza bastante (29/12/2026). Falta probarlos en la Wii
- [x] Intro con música: un plano por vuelta de guitarra y la portada en el "drop"; A la salta (29/12/2026). La canción no va al repo
- [ ] Intro: verla en la Wii (que no se pare la imagen ni el sonido, el volumen `MUSIC_VOL`, `# perf`) y si el corte cae a tiempo en la tele
- [x] Música en los menús: 15 canciones del usuario (quitó dos), con los comienzos que eligió él, en la SD, aleatorias, enviadas por WiFi (29/12/2026)
- [ ] Música de los menús: en la Wii, mirar cuánto tarda el envío (78 MB), que no haya cortes al leer la SD, y el volumen (`MENU_MUSIC_VOL`)
- [x] Pantalla de victoria en los dos deportes: ganadores bailando cada uno a su estilo, perdedores tristes detrás, grada de fiesta, confeti y
  resultados a un lado; más público: frontón 18 → 64, plaza 29 → 72 (29/12/2026)
- [x] Al ganar suena una canción de los menús al azar (29/12/2026)
- [ ] En la Wii: ver cuánto tarda en entrar la canción de la victoria (lee 128 KB de la SD antes de sonar) y su volumen (`PARTY_MUSIC_VOL`)
- [ ] **Medir en la Wii** (`# perf`) el público nuevo, jugando y en la fiesta: `kvert` no cuenta las piezas de los Miis. Si va justo, bajar
  `MAX_CROWD` / `MAX_SPECTATORS`
- [ ] El azar del juego empieza igual en cada arranque (`srand` en `World::build`): decidir si se cambia
- [ ] Pala: cuando la pelota pasa por encima de la grada, la cámara la sigue hasta los árboles y tapan media pantalla (visto en vídeo el 29/12/2026)
- [ ] Pala, binaka: probar la Z en la Wii con dos personas y ver si 4 m de ventaja (`DOUBLES_HUMAN_PREF`) es mucho o poco; falta contarla en "Nola jokatu"
- [ ] Pala: validar en la Wii la contracancha ancha (jugar pelotas que se van a la derecha tras botar)
- [ ] Pala: ver en la tele, desde el sofá, si la marca de bote y la diana no se confunden
- [ ] Pala: grabar golpes de derecha y de revés (Aukerak → Kolpe proba) y ajustar `WHIP_SIDE_*`
- [ ] Pala: probarlo en la Wii con telemetría (`# pala tau=…`) y calibrar `GUIDE_LEAD` y `ASSIST_HUMAN` con gestos reales
- [ ] Sombras de verdad: ahora son manchas de borde suave; probar una sombra proyectada de los jugadores
- [ ] Lehiaketa de aizkolaritza: "Bikain! / Ondo!" tapa el cuerpo de los aizkolaris; el panel de abajo está medio vacío y la
  flecha roja pisa el "1/1"; la medalla del 4.º es igual que la del 2.º
- [ ] Pala: los pelotaris se ven pequeños (~50-90 px de 480) y las dos miras "CPU" se pisan
- [ ] Textos por debajo de 18 px (subtítulos de tarjetas, Posizioak): ilegibles desde el sofá

Tareas medianas, en orden. Marcar `[x]` al terminar (con commit + push).

## Fase 0 — Entorno
- [x] devkitPro (wii-dev) instalado en `C:\devkitPro`, variables `DEVKITPRO`/`DEVKITPPC` configuradas
- [x] Dolphin portable en `D:\Tools\Dolphin\Dolphin-x64`
- [x] Repo público `izeta8/herri-kirolak` creado y con push
- [x] Scripts: build, run (Dolphin), screenshot, keys (teclas en Dolphin), install-usb, deploy (wiiload)

## Fase 1 — Hola mundo
- [x] Makefile libogc que genera `boot.dol`; arranca en Dolphin y muestra un cubo 3D con GX
- [x] Probado en Wii real vía Homebrew Channel desde USB
- [x] Botón HOME vuelve al Homebrew Channel

## Fase 2 — Motor base
- [x] Bucle principal, gestor de escenas con fundidos, diálogo de HOME, reset/power
- [x] Render: cámara, 2 luces + ambiente, niebla, mallas en display lists, colores planos, 16:9/4:3
- [x] Geometría procedural (esferas, cilindros, cápsulas, cajas) — de momento no hace falta Blender
- [ ] Pipeline de modelos Blender → OBJ → formato binario (cuando haga falta algo más complejo)
- [x] Fuente redondeada Nunito (OFL) con contorno, caracteres euskera (ñ, tildes)
- [x] Entrada: WPAD 4 mandos, gravedad filtrada, detector de hachazo (fuerza + inclinación de muñeca)
- [x] Audio: ASND con efectos sintetizados (tools/gen_sfx.py)
- [x] UI: botones estilo Wii navegables con cruceta, barra de ayuda, paneles
- [x] Guardado en USB/SD (libfat, carpeta de argv[0])

## Fase 3 — Personajes
- [x] Personaje "tipo Mii" (cabeza con cara, cuerpo, manos flotantes, txapela, gerriko)
- [x] Animaciones procedurales: reposo, levantar hacha, golpe, darse la vuelta, celebración
- [x] Editor de jugadores (nombre con teclado en pantalla, color, piel, pelo, txapela)

## Fase 4 — Aizkolaritza (MVP)
- [x] Escenario: plaza, tronco, público que aplaude y salta, baserris, ikurriña
- [x] Tronco deformable con corte en V (profundidad por lado), astillas como partículas
- [x] Mecánica de golpe (fuerza, lado ezker/eskuin, calidad, cansancio)
- [x] "Buelta eman!" y segunda V, el tronco se parte
- [x] Modo Entrenamendua (con consejos)
- [x] Modo Lehiaketa 1–4 jugadores A LA VEZ (cada uno con su mando y su tronco) + CPU + resultados + récords
- [x] Ajuste fino del gesto con mandos reales (telemetría + grabación guiada + replay_detector)
- [x] Gesto definido: pulgar en 1-2, subir por un lado ("JO!"), bajar en diagonal sin girar la muñeca
- [x] Golpe resuelto en el pico del gesto; hacha que entra en la madera a la vez
- [x] Sensación de impacto: pausa breve, temblor según la fuerza, astillas según la calidad
- [x] La fuerza cuenta (medidor de fuerza)
- [x] Actualización en caliente por WiFi (scripts/deploy.ps1)
- [ ] Probar la competición con 2-4 mandos reales
- [x] Icono del Homebrew Channel (`hbc/herri-kirolak/icon.png`, 128×48)
- [x] 23/12: icono nuevo con el estilo de la portada (`python tools/gen_icon.py`) e instalación por WiFi (`install-wifi.ps1`), vista en la Wii

## Mejoras posibles (Aizkolaritza)
- [x] Pantalla "Kolpe proba" para ver fuerza e inclinación en vivo (desde el 20/12, en Aukerak → Kolpe proba)
- [x] Varios jugadores a la vez (en fila, cámara compartida)
- [ ] Troncos de distinto grosor
- [ ] Rival fantasma (mejor tiempo)

## Harness y estructura
- [x] Documentación para IA: `AGENTS.md` (importado por `CLAUDE.md`) + docs/ARQUITECTURA, NUEVO-JUEGO, GESTOS, DECISIONES, WII-NOTAS, HARNESS
- [x] Skills del proyecto (`.claude/skills/`, enlazadas para Antigravity en `.agents/skills.json`): probar-en-dolphin, mandar-a-wii, calibrar-gesto, nuevo-juego
- [x] Registro de deportes (`src/game/sports.cpp`) y `MatchConfig` común
- [x] Récords por deporte en save.dat: v4 añade los de la pala al final (los de aizkolaritza siguen en `records`)

## Estilo Wii (rama `estilo-wii-sports-resort`, pendiente de que el usuario lo vea en la Wii)
- [x] UI y menús estilo Wii Sports Resort; fondo de menús = escenario 3D
- [x] Aizkolaritza en el probaleku de Usurbil (iglesia, frontón, gradas, porterías, casas, empedrado, muros de cantos)
- [x] Miis calcados a los de la Wii + peinado en el editor (Orrazkera); escena 9 = galería de Miis — **descartado**:
  el usuario quiere las piezas oficiales, no imitaciones
- [x] Módulo `mii/`: piezas oficiales y montaje de la cabeza y la cara; **probado en Dolphin** con los Miis del usuario
  (galería, escena 9) comparando con Wii Sports Resort: se parecen. Gafas en espejo y cara de 256 px para jugadores
- [x] `RFL_Res.dat` no está en la NAND de la Wii: sacado del disco de Wii Sports Resort del usuario y copiado a
  `F:pps\herri-kirolak\` (USB) y a la NAND de Dolphin; el juego lo lee del USB si no está en la NAND
- [ ] Ver los Miis en la Wii real (USB ya instalado) y comparar con Wii Sports Resort
- [ ] Revisar caras: algún Mii se ve con los ojos pixelados de cerca (escala grande del ojo)
- [x] Cada jugador elige uno de sus Miis del Canal Mii (Jokalariak: Mii + txapela); al arrancar se enlazan solos los
  perfiles sin Mii; público con Miis de la consola (compila; **sin probar**)
- [x] Cuerpo de Wii Sports Resort **sin brazos** (como en Resort): torso y piernas de `WS2_avaA1` sin los huesos del
  brazo, manos sueltas `WS2_ava_hand1` (bola) y público `WS2_avaC1` (bala, base oscura, manos del color de la
  camiseta); gerriko en la cintura. Comparado con los bolos de Resort en Dolphin y probado en las escenas 7 y 9.
  (Primer intento con brazos y dedos —el cuerpo del paracaidismo— descartado: "parecen Pinocho")
- [x] **Material de Resort** sacado del disco y de las decompilaciones (ogws, Skyward Sword): cuerpo, manos, público y
  cabeza con el TEV de Resort y las dos lightmaps de EGG (difusa y brillos) calculadas en la CPU con las luces de la
  bolera (`game/mii/light`); ropa con sus texturas (camisa hawaiana de los bolos). Cuerpos de los bolos: **A6 (hombre)
  y B6 (mujer)**, que ya vienen sin brazos. `hk_body.bin` pasa a la versión 2 (`HKB2`). Probado en Dolphin (escenas 6,
  7 y 9) y comparado con los bolos de Resort
- [x] Cuerpos que se veían transparentes (se pintaba su interior): ahora con la cara frontal de GX, como Resort
- [x] Altura/complexión: Resort **no las usa** (ninguna lectura en su `main.dol`; `GetBodyModelIndex` las ignora):
  quitada nuestra escala aproximada, todos los Miis con el mismo cuerpo
- [ ] Ver los cuerpos nuevos en la Wii real: **copiar el `hk_body.bin` v2 (con la ropa vasca)** (`D:\Tools\wsr-tmp\hk_body.bin`) al USB
  (`F:pps\herri-kirolak\`); con el v1 el juego vuelve a los cuerpos propios
- [ ] Público: Resort usa sus propios modelos (`Audience/G3D/WS2_common_avaC1.brres`, en otro archivo del disco); ahora
  va el C1 de Kokeshi con la base casi negra medida en una captura
- [ ] Luces por deporte: ahora siempre las de la bolera (`tuning::MII_LIGHTS`); cada escena de Resort trae las suyas
  (`Common/<Escena>/Env/*.plight`, `*.plmap`)
- [x] **Ropa vasca** en los jugadores (`tools/mii_outfit.py`, UV propias): hombre con chaqueta azul marino abierta,
  camisa blanca, pañuelo de cuadros del color del jugador, gerriko rojo, pantalón azul a rayas, calcetines con las
  cintas de las abarkas; mujer con chal oscuro (dibujo del color del jugador) y flecos, delantal blanco, blusa,
  medias negras y alpargatas blancas. Público sin cambios (colores lisos). Probado en Dolphin (escenas 6 y 9)
- [x] Caché de personajes: el espectador 33 pisaba al primer aizkolari (salía con cuerpo de público); ahora se
  desaloja el menos usado y los modelos se piden en cada frame
- [ ] Revisar el traje con el usuario (colores, pañuelo, chal) y en la Wii real
- [ ] Revisar con el usuario en la Wii: parecido de Miis y plaza, y fluidez (hay muchos más polígonos)
- [x] Tutorial "Nola jokatu" animado estilo Resort: Wii Remote en 3D, estela, JO!, tronco en V, 5 pasos
  (`games/aizkolaritza/howto.cpp`); grabado en Dolphin, sin probar aún en la Wii
- [x] Interfaz propia "familia Wii" (2026-12-14): botones de cristal con cascada y rebote, mano-cursor con número,
  logo animado sin "Wii", sonidos nuevos (pop/chime). Grabado en Dolphin; falta verlo en la Wii real
- [ ] Pantalla de elegir Mii en 3D, y marcador/resultados con el mismo diseño en los dos deportes
- [ ] Marcador de la partida al estilo Resort
- [ ] Más caras a elegir (ojos, cejas, bocas, narices) como en el editor de Miis
- [x] Juntado en `develop` (2026-10-15, aprobado el estilo: "me gusta el estilo conseguido")
- [ ] Juntar `develop` con `main` cuando lo apruebe (tras probarlo en la Wii real)

## Online (rama `online-pala`, diseño en `docs/ONLINE.md`)
- [x] Entrevista y diseño (02/01/2027)
- [x] Servidor, salas con código, matchmaking, menús y aviso de espera
- [x] Banaka y binaka con cualquier reparto, cortes, relevo de la CPU y vuelta del jugador (probado en Dolphin con red mala simulada)
- [ ] **Instalar el servidor en el LXC y medir el túnel** (`server/README.md`, `tools/online_ping.py`): puerto 80 sin TLS, por comprobar
- [ ] Wii contra Dolphin: misma pelota bit a bit, rendimiento y WiFi de la Wii
- [ ] Jugarlo con mandos entre dos casas
- [ ] Elo (más adelante)

## Próximo
- [x] **Puntero IR en los menús** (además de la cruceta)
- [ ] Probar la lehiaketa con 2-4 mandos reales
- [x] Siguiente deporte elegido: **palas** (reglas y controles en SPEC §6 y DECISIONES)

## Fase 5 — Pala (rama `palas`)
Diseño en `docs/SPEC.md` §6 (v2, habilidad). Código en `src/games/pala/`; constantes en `tuning.h` (sección Palas).
Escenas de prueba: 10 entrenamiento (con tutorial) · 11 CPU contra CPU · 12 jugador contra CPU · 13 entrenamiento de la
CPU · 14 kolpe proba · 15 CPU Zaila a 2 tantos · 16 animaciones de cerca (ver `docs/HARNESS.md`).

Hecho:
- [x] Frontón provisional (bloques, chapa, cuadros numerados, grada con público Mii, ikurriña, paneles, casas y montes)
- [x] Pelota con física y predicción; reglas: chapa, gainetik, kanpora, luze, motz, bi bote, falta/pasa en el saque; la
  pelota que rueda cuenta como bote; marcador a 10/15/22; saca el que gana el tanto
- [x] Controles comunes mando/CPU (`Ctl`): Nunchuk solo para moverse (obligatorio), flechas izquierda/derecha = mira
  por el frontis y la pared izquierda (biparetas) (20/12; antes puntero + Z, y antes Z + stick), latigazo = golpe y fuerza, B dejada / nada media / A largo; saque A + latigazo
- [x] Punto dulce (tiempo × sitio × altura) con ventanas más estrechas con fuerza y en volea / bote pronto; el golpe se
  resuelve simulando la pelota; peloteo que se acelera
- [x] CPU Erraza / Normala / Zaila (paso en el menú) con los mismos controles
- [x] Cámara isométrica desde atrás-derecha con zoom según la pelota (abre el ángulo antes de alejarse; no pierde al
  que golpea ni a los humanos; en el saque, a los dos); intro desde lo alto del frontis
- [x] Pelotari Resort con piernas (huesos), carrera, plantado, golpe con preparación y final, saltito, celebración y
  lamento; estela de pala y pelota, chispa, anillo en el frontis, anillo de bote
- [x] HUD: marcador, tiempo/sitio del último golpe, tipo de golpe según los botones, mira; tarjeta "Nola jo" y tutorial
  animado "Nola jokatu" (5 pasos); resultados con estadísticas; récords en save.dat v4 y página en Errekorrak
- [x] Kolpe proba de la pala con grabación guiada (S/F/B) para calibrar
- [x] Mira con el puntero IR y Z para fijarla (tutorial y "Nola jo" al día; escena 18 para grabar cómo se juega)
- [x] **Comodidad al jugar** (2026-12-20, pedido por el usuario): la mira se mueve con las **flechas izquierda/derecha**
  y se queda donde se deja (sustituye al puntero + Z); se ven las miras de todos, también la de la CPU, con su color y
  número/"CPU". **Guía en el suelo**: anillo del color del jugador donde ponerse y un anillo blanco que se cierra en el
  momento de golpear. Tutorial (pasos 1, 2 y 5) y "Nola jo" al día. Probado en Dolphin (escenas 10, 12 con
  `DEMO_DPAD`, 18); falta el tacto en la Wii

Pendiente:
- [x] Arreglo: un toque de flecha llevaba la mira al final (el `Ctl` del humano no se ponía a cero)
- [x] Cámara: el punto de golpe siempre a la vista con margen (`CAM_HIT_*`; con `-DCAM_DEBUG` se marca y se cuenta cuándo queda fuera: 291 → 32 fotogramas de 720 en la escena 11). Quedan casos al borde: revisar
- [ ] **Wii real** (lo primero): la guía del suelo (¿se ve sin molestar?, ¿el anillo se cierra a tiempo o hay que
  ajustar `GUIDE_LEAD` con telemetría?, ¿tamaño `GUIDE_R`?), la mira con flechas (¿bien los saltos de `AIM_STEP`?), saque; ¿se nota el punto dulce o es demasiado
  estrecho? (`SWEET_TIME`, `HIT_WINDOW`, `SWEET_DIST*`); ¿la cámara marea o está bien? (`CAM_*`); fluidez con el público
- [x] 23/12: Miis buenos en la Wii · saque desde el 7 con carrerilla · menos texto · colores por mando, flechas y miras del turno ·
  mira a saltos · arreglo: en el entrenamiento, tras un golpe tardío la diana siguiente no salía (22 → 42 de 45)
- [x] 23/12: saque detrás del 7 y rojo = falta · solo se golpea dentro de la diana · HOME: reconectar mandos en orden
- [ ] Probar "Birkonektatu" en la Wii con 2-4 mandos, también con uno sin vincular
- [x] **Lado del golpe** calibrado con grabación guiada (23/12); falta probarlo con otras personas y zurdos
- [x] 23/12: lado contrario claro = no le da; los golpes fuertes ya no se van al fondo (el cálculo no contaba el rebote en la pared de atrás)
- [x] 23/12: la mira manda (puede ser fuera), largo fuerte en rojo arriesgado, sin aviso de récord, segunda diana tras la pared de atrás
- [ ] Grabación guiada: pedir también revés suave y fuerte por separado (lo echó en falta el usuario)
- [x] La fuerza salía casi siempre a tope: la escala empieza ahora en 6 g (29/12/2026)
- [ ] Probar en la Wii si las dejadas suaves salen lentas (`f=` en la telemetría); si no, subir `WHIP_SOFT_G` / `WHIP_FULL_G`
- [ ] Sin USB en la Wii no se guardan récords ni ajustes
- [x] Portada nueva (23/12)
- [ ] pantalla previa al partido lenta (420 mil vértices)
- [ ] Calibrar el latigazo con datos (escena 14: grabación guiada) y medir el retraso del golpe
- [ ] Ajustar el ritmo con el usuario: velocidades (`SHOT_SPEED`), profundidades (`SHOT_DEPTH`), nivel de la CPU
- [ ] ¿Quitar la marca de bote (`SHOW_LANDING`) cuando se lea bien la pelota?
- [x] **Frontón de Urteta (Zarautz)** a partir de las fotos del usuario, estilo Wii Sports: frontis verde con marco rosa,
  pilastra URTETA/escudo/1997, pared con postes numerados, cubierta de madera con vigas curvas y columnas blancas,
  farolas, gradas con bancos de madera y barandilla, escalinata al fondo, árboles; intro desde las gradas (14/12)
- [ ] Revisar el frontón con el usuario (¿colores, escudo, algo que falte de las fotos?) y la fluidez en la Wii
- [x] **Banaka y binaka** (2026-12-20): 1-4 jugadores; con 1-2 se elige banaka o binaka (2: "elkarrekin" contra 2 CPU o
  "aurrez aurre", cada uno con una CPU); con 3, 1-2 contra 3 + CPU; con 4, 1-2 contra 3-4. La CPU compañera va a por la
  pelota si es la que está más cerca y si no espera delante o atrás. Marcador y resultados por parejas. Probado en
  Dolphin con 4 CPU (escena 19) y jugador + CPU contra 2 CPU (escena 20); el menú, con `SETUP_PREVIEW`
- [x] **Posizioak** (2026-12-20, idea del usuario, como elegir posiciones en el tenis de Wii Sports): tras elegir
  pelotari, cada jugador coloca su Mii en un equipo y (binaka) delante o atrás con su cruceta o apuntando; la CPU en los
  huecos libres; banaka/binaka arriba (con 3-4, binaka); abajo 10/15/22 tantos, que empiezan la partida. Sustituye a los
  pasos "Banaka ala binaka?" y "Zenbat tantotara?". Capturado en Dolphin con 1-4 jugadores (escena 21); sin probar con mandos
- [ ] Posizioak en la Wii: ¿se entiende moverse con la cruceta?, ¿con 2+ mandos cada uno mueve el suyo?
- [ ] Binaka en la Wii real con 2-4 mandos: ¿la CPU compañera se mete en tu pelota o deja pelotas que eran suyas?
  (`DOUBLES_*` en `tuning.h`); ¿la cámara se aleja demasiado con 4 humanos?; fluidez con 4 pelotaris
- [x] Juntar `palas` con `develop` (2026-12-20)

## Experiencia de uso de todo el juego (16/10, repaso pedido por el usuario; no toca el gameplay)
Hallazgos y mejoras, en orden de impacto:
- [x] **Puntero IR en todos los menús** (decisión del usuario: cruceta Y puntero): mano de cada jugador, el botón bajo
  el puntero se resalta con una vibración corta, A lo elige; la cruceta sigue funcionando igual
- [x] **Jokalariak**: confirmar antes de borrar (ahora borra al instante); avisar al salir con cambios sin guardar;
  lista con el mismo estilo de cristal que el resto; teclado con puntero
- [x] **Mandos en partida**: si se apaga el Wii Remote de un humano, pausa con "Konektatu N. Wii Remote-a" (ahora el
  mando 1 pasa a controlar a los dos sin avisar); en "Aukeratu" se ve qué mando es de cada jugador y si falta (y el
  Nunchuk en la pala)
- [x] **Preparar partida**: indicador de pasos (kirola → modua → …) para saber dónde estás
- [x] **Batería baja** del Wii Remote: aviso pequeño, y las pilas de cada mando en el diálogo de HOME
- [x] Tutoriales "Nola jokatu": salen solos solo la primera vez (luego, en la pausa de los dos deportes) y se saltan
  con +
- [x] Pausa en la lehiaketa: "Berriz hasi" y "Menura itzuli" piden confirmación (`ui::Confirm`)
- [x] "Jokatu" recuerda lo último elegido (deporte, modo, jugadores, tantos/troncos, nivel, personajes y CPU)
- [x] Título sin mandos: "Piztu Wii Remote-a"; ayudas de abajo dentro de la zona segura de la tele
- [x] Repaso de menús (2026-12-20): al elegir la pala, los modos explicaban la aizkolaritza ("Enbor bat…",
  "Azkarrena irabazle!"): ahora cada deporte trae los suyos (`Sport::trainingDesc/competitionDesc`); "Kolpe proba" sale de
  los modos y pasa a **Aukerak** (fila con el deporte, A la abre; al salir vuelve ahí); elegir pelotari sin solapes con la
  ayuda de abajo. Revisado con capturas en Dolphin
- [x] **Aukerak** (ajustes) en el menú principal: vibración, marca de bote de la pala, sensibilidad e inversiones del
  hachazo, y dónde se guarda

## Arreglos pendientes
- [x] Aizkolaritza: las mallas de `Log` y `Chips` se liberan al cambiar de escena (antes, fuga en cada "Berriro
  jokatu"; ver WII-NOTAS)

## Más adelante
- [ ] Cansancio bien diseñado (desactivado ahora)
- [ ] Música
- [ ] Final de tronco más espectacular, público que reacciona a cada golpe
- [ ] Miis reales
- [ ] Música
- [ ] Siguientes juegos (ver SPEC §6)
