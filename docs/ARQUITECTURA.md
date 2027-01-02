# Arquitectura

C++17 sobre **libogc** (devkitPPC), sin excepciones ni RTTI. Todo se compila en un único `boot.dol`; los recursos
(`data/*.bin`) se embeben con `bin2o` (símbolos `<nombre>_bin` y `<nombre>_bin_size`, cabecera `<nombre>_bin.h`).

```
src/
  main.cpp                 init de módulos, bucle principal, START_SCENE (pruebas), reset/power, salto de actualización
  engine/                  motor genérico (no sabe nada de deportes)
  game/                    común a todos los deportes: personajes, plaza, paleta, textos, registro de deportes
  scenes/                  menús: título, menú principal, preparar partida, jugadores, récords, Kolpe proba
  games/<deporte>/         cada deporte: sus objetos, animaciones y la escena de partida
tools/                     generadores (fuente, sonidos), telemetría y análisis de gestos, cargador (booter)
data/                      binarios embebidos (generados por tools/)
tuning-data/               grabaciones reales del mando (CSV) para calibrar gestos
```

## Bucle principal (`main.cpp`)
`gfx::init → input::init → audio::init → font::init → save::init(argv[0]) → save::applySettings → telemetry::init`,
luego `scenes::start(firstScene())` y en cada frame: `input::update(dt)` → si `updater::ready()` salta a la versión
nueva → `scenes::frame(dt)` (actualiza y dibuja la escena, fundidos y diálogo de HOME). `dt` medido y limitado a
[1/120, 1/20] s. 60 fps (50 en PAL 50 Hz).

## Motor (`src/engine/`)

| Módulo | Qué hace | API principal |
|---|---|---|
| `gfx` | Vídeo y GX. 3D con 2 luces + ambiente + niebla; 2D en coordenadas virtuales **854×480 (16:9) / 640×480 (4:3)** | `begin3D(Camera)`, `drawMesh(mesh, Xf)`, `setLighting/Depth/Blend/Cull/Fog`, `setTint(c)` (tiñe una malla blanca; quitarlo con 0xFFFFFFFF), `project(p, sx, sy)`; `begin2D()`, `rect`, `rectGrad`, `roundRect(Grad)`, `circle`, `ring`, `arc`, `triangle`; `screenW()`, `widescreen()` |
| `Xf` (en gfx.h) | Transformaciones encadenables estilo OpenGL | `Xf().translate(p).rotateY(a).scale(s)`, `fromBasis`, `apply`, `applyDir` |
| `texture` | Texturas de los escenarios (`data/tex_*.bin`, de `tools/gen_textures.py`), con mipmaps | `enum Tex`; `texture::get(t)`. De color (vértice en blanco) o neutras (toman el color del vértice) |
| `mesh` | Mallas con color por vértice y textura opcional → una display list por textura | `MeshBuilder` (`mat(TEX_X, metros, girar)` = material de lo que sigue, UV automáticas; `mat(TEX_NONE)` para quitarlo; `box`, `sphere`, `cylinder`, `capsule`, `disc`, `tri`, `quad`, campo `xf`) → `build(Mesh&)`; `Mesh::release()` |
| `font` | Texto con contorno (Nunito OFL, atlas IA8, Latin-1: ñ, tildes) | `font::draw(txt, x, y, size, relleno, contorno, align, alpha)`, `font::plain(...)`, `font::width`, `font::fit(txt, size, maxW)` (tamaño con el que cabe: usarlo dentro de cajas) |
| `input` | 4 Wii Remotes: botones, acelerómetro a ~100 lecturas/s, **detector de hachazo**, **latigazo** (pala) y **stick del Nunchuk** | `input::pad(i)` → `Pad` (`down`, `held`, `accel`, `grav`, `raise`, `state`, `chop`, `swingStart`, `swingTilt`, `whip`, `whipStart`, `nunchuk`, `stickX/Y`…); `allDown()`, `rumble(i, s)` |
| `audio` | Efectos con ASND (PCM 16 bits BE 32 kHz) | `audio::play(SFX_x, volumen, tono, pan)` |
| `music` | Dos fuentes por la voz 0 de ASND (IMA ADPCM): la intro, dentro del ejecutable (`MUSIC_EMBED`), y las canciones de los menús, de `musica/lista.txt` en la SD (un hilo las lee a memoria; llegan por WiFi con `updater`, "HKFL"). Se descomprime en `update()`; la interrupción solo entrega búferes | `play/stop/time` (intro), `menu(bool)`; una escena la pide con `Scene::menuMusic()` |
| `save` | `save.dat` junto al `boot.dol` (USB o SD), versión 4 con migración (v1–v3 se leen) | `save::data()` (`profiles`, `records` de aizkolaritza, `settings`, `pala`), `save::write()`, `save::directory()` |
| `ui` | Elementos estilo Wii manejados con cruceta **y puntero IR** (mano por mando, vibración al pasar por un botón) | `background`, `header`, `panel`, `row`, `button`, `menuButton(ListMenu&, i, …)`, `buttonIcon`, `hints`, `fade`, `colorDot`, `battery`, `formatTime`, `ListMenu` (`place` para el puntero), `pointer()`, `usePointer()` |
| `scene` | Escenas con fundido y diálogo de HOME global | `class Scene { update(dt); draw(); }`, `scenes::go(new X)`, `scenes::goMatch(make, cfg)` (la partida se construye con la pantalla en negro), `scenes::openExitDialog()` |
| `tuning.h` | **Todas** las constantes ajustables (gesto, juego) | — |
| `telemetry` | Hilo de red único: telemetría TCP 4300 + servidor de actualización | `telemetry::push`, `note`, `status`, `ip`, `netListen`, `readable` |
| `updater` | Actualización en caliente (TCP 4301) y salto al cargador `tools/booter` | `updater::open/poll/ready/launch` |
| `ws` | Cliente WebSocket (solo lo usa el hilo de red) | `ws::open`, `send`, `receive` |

## Común a los deportes (`src/game/`)
- **`online`** — sesión online: conexión, salas, jugadas, reloj común. Su parte de red corre en el hilo de `telemetry`. Ver `docs/ONLINE.md`.
- **`remote3d`** — malla del Wii Remote en 3D para los tutoriales animados (`remote3d::mesh()`).
- **`sports.h/.cpp`** — registro de deportes y `MatchConfig` (deporte, entrenamiento/lehiaketa, jugadores, rondas,
  perfiles, CPU, nivel de la CPU, `demo` = de fondo sin HUD, `doubles` = binaka, `slot[k]` = hueco elegido en Posizioak por cada
  humano; `teamSlots()` dice quién juega en cada hueco, con la CPU en los libres). Cada `Sport` puede limitar los jugadores (`maxPlayers`), con `teams`, la
  lehiaketa acaba en **Posizioak** (`scenes/positions.cpp`: banaka/binaka, cada humano mueve su Mii de hueco, y los tantos
  empiezan la partida; B vuelve al último pelotari con `makeSetupScene(&cfg)`), enseñar otros valores en las rondas
  (`roundValues`, p. ej. 10/15/22 tantos) y cambiar el título de elegir personaje (`chooseChar`). El menú "preparar partida" se construye con esta lista. Ver `docs/NUEVO-JUEGO.md`.
- **`character`** — Mii calcado a los de la Wii: cabeza de huevo con barbilla en punta, cara pintada con trazos sobre la
  superficie (`decalStroke`/`decalEllipse`: ojos, cejas, nariz de gancho, boca de raya), pelo de casco con flequillo en
  picos (4 peinados, `Profile::hairStyle`), cuerpo estrecho con brazos de manga larga y manos de bola, txapela.
  `Appearance::casual` = público (pantalón gris, menos polígonos). Con el cuerpo de Resort, `CharacterPose` también
  mueve las piernas (`legL/legR` muslo hacia delante, `kneeL/kneeR` rodilla; huesos `leg_l1/leg_l2/...`). `Appearance::mood` = cara contenta o triste. `characterCache(Appearance)` (56 huecos),
  `drawCharacter(model, CharacterPose)`. Mira hacia +Z con yaw 0.
- **`world`** — escenario de aizkolaritza: **el probaleku de Usurbil** (empedrado, muros de cantos con albardilla, gradas
  con toldo, porterías, iglesia de San Salvador con la torre, frontón cubierto, casas de Etxebeste e Irazu, montes;
  72 espectadores con `CROWD_LOOKS` aspectos). −Z = sur (iglesia), +X = oeste (Etxebeste); la plataforma a y = 0, calles a −1.
- **`party`** — la fiesta al ganar, común a todos los deportes. `party::dance/lament/fan`: posturas en función del tiempo, todas al compás de
  `PARTY_BEAT`. `Victory`: `begin(sitio, hacia dónde miran)`, `add(aspecto, ¿gana?)`, `start()` con la pantalla en negro; mientras `active()`, la
  escena usa su `camera()`, `draw()`, `drawConfetti()`, `drawTitle()` y `cut()`; `showResults()` deja sitio al panel. `World::party` y
  `Fronton::party` ponen a bailar al público y lo juntan. `crowdLook(k)`: aspectos del público, los mismos en los dos escenarios (comparten
  caché); `onScreen` evita dibujar a los que no se ven. Constantes `PARTY_*`. Mientras `active()`, la escena
  devuelve `menuMusic()` = true y un `musicVolume()` más alto: suena una canción de los menús al azar.
- **`mii/`** — **Miis de verdad**: piezas (modelos y texturas) de `RFL_Res.dat`: primero la NAND
  (`/shared2/FaceLib/`, así está en Dolphin) y si no, `RFL_Res.dat` en la carpeta del juego del USB/SD (`save::directory()`;
  en la Wii real no está en la NAND). Miis del Canal Mii de `/shared2/menu/FaceLib/RFL_DB.dat` con `engine/nand`. `MiiHead` monta la cabeza como
  la RVLFaceLib (referencia: decompilación pública SMGCommunity/Petari): contorno, máscara, pelo, gorra, frente, nariz,
  raya de la nariz, barba y gafas con display lists indexadas (formato de vértices 2, s16), y la cara (ojos, cejas,
  boca, bigote, lunar) pintada en una textura RGB5A3 al empezar el frame (`gfx::offscreen*`, cola `mii::processPending`).
  Si no hay piezas (Dolphin sin copiarlas), `CharacterModel` usa nuestra cabeza de siempre. **Nada de esto va al repo.**
- **`mii/body`** — cuerpo de Wii Sports Resort leído de `hk_body.bin` v2 (`mii::readAsset`; lo genera
  `tools/mii_body.py`): los de los bolos, A6 (hombre) y B6 (mujer) según `MiiInfo::female`, C1 (público) y la mano
  `hand1`. La geometría es común (una display list por hueso, formato de vértices 4: posición, normal, alfa de oclusión
  y UV) y `Body` solo guarda colores (camiseta = C0, piel = C1) y si la camiseta es clara (ropa `_awy`). Se dibuja con
  el **TEV de Resort** (`setMaterial`: ropa = textura + color favorito, piel por máscara; luego la luz). La pose se
  calcula en espacio del modelo: inclinación del pecho y cabeza. Sin brazos: las manos son la bola de Resort en
  `handL/handR` (la derecha en espejo) con la ropa del cuerpo; el público mueve sus manos (`handL/handR` del modelo).
  `draw()` devuelve dónde van la cabeza (`head_set`) y el gerriko. Unidades de Resort × `MII_BODY_UNIT` (tuning.h).
  Sin escala por altura ni complexión (Resort no la usa). `CharacterModel::body` lo usa si existe; si no, el cuerpo
  propio de antes.
  Ropa de los jugadores: la pinta `tools/mii_outfit.py` (UV propias: ángulo alrededor del cuerpo × altura; mitad de
  textura para el cuerpo y mitad para la chaqueta del hombre), con el mismo material: alfa = color del jugador.
- **Caché de personajes** (`characterCache`): desaloja el menos usado; **pedir el modelo en cada frame** que se
  dibuje, nunca guardar el puntero entre frames.
- **`mii/light`** — la luz de los Miis de Resort: dos lightmaps de 32×32 (lm0 difusa, lm1 brillos y borde) indexadas
  por la normal en cámara (`GX_TEXCOORD1`, `GX_TEXMTX0` + post-matriz "env camera"), que se repintan en la CPU cuando
  gira la cámara con el algoritmo de `EGG::LightTexture` y las luces de la bolera (`tuning::MII_LIGHTS`). Cuerpo,
  manos y cabeza (`MiiHead::draw`) hacen `albedo × (lm0·oclusión + ambiente) + lm1·oclusión`. Usar
  `miilight::loadModelMtx` en vez de `gfx::loadModelMtx` para todo lo que lleve lightmaps.
  Jugadores = Miis de la consola: `Profile::mii` (índice + 1) → `Appearance::user`; `linkProfilesToMiis()` (al arrancar)
  y `setProfileMii()` en `scenes/common`. El público usa también esos Miis (`World::build`).
- **Fondo de menús**: `ui::setBackground(drawMenuBackdrop)` (en `main.cpp`) pinta el escenario 3D detrás de los paneles
  de cristal (estilo Wii Sports Resort); `gfx::clearDepth()` borra el Z antes del personaje de vista previa.
  `sharedWorld()` (una sola instancia), `drawSky()` (2D, antes de 3D), `draw()`, `cheer(s)`, `clapLight(s)`,
  `drawShadow(pos, rx, rz)`, `setCameraHide(eye, on)` (oculta el público entre una cámara lejana y la plaza).
- **`palette.h`** — colores favoritos, piel, pelo, colores de UI y madera.
- **`text.h`** — **todos** los textos en euskera (nada de cadenas sueltas en el código).

## Menús (`src/scenes/`)
`title` (de fondo, por turnos de 22 s: la CPU cortando y un partido de pala CPU contra CPU con `MatchConfig::demo`) → `menu` (Jokatu / Online / Errekorrak / Aukerak / Irten; Online → `online_menu`: cuántos sois → Miis → sala, código o buscar → partido) → `setup` (deporte → modo →
jugadores → rondas → [maila] → Miis; pala: jugadores → [maila] →
Miis → `positions`) → escena del deporte. `dev` (escenas de prueba `START_SCENE`, recorrido `SCENE_TOUR` y medidor; no hace nada en la versión normal),
`miiselect` (paso de `setup`: todos los Miis de la consola en cuadrícula con páginas; eligen uno por uno, sin repetir; − = CPU,
+ = txapela. El Mii del jugador i se guarda en `profiles[i]`, y los huecos de la CPU reciben Miis libres),
`records` (páginas aizkolaritza / pala), `settings` (Aukerak; su última fila abre la prueba del gesto de cada deporte), `swingtest` (Kolpe proba: gráficas del mando, grabación guiada), `common` (`drawCharacterPreview`).

Pala, dar a la pelota (`pala_scene.cpp`): `tryHit` usa `Player::assist` (`ASSIST_HUMAN` o `ASSIST_CPU`, `tuning.h`);
`updateAimHeight` calcula la altura de la mira simulando el tiro.

## Aizkolaritza (`src/games/aizkolaritza/`)
- `log` — `Log`: tronco tumbado sobre X con dos V (delante +Z, detrás −Z), malla regenerada al cambiar la profundidad,
  partido en dos al final. `Chips`: astillas con física simple.
- `aizkolari` — `Aizkolari`: personaje + hacha encima del tronco; fases IDLE/READY/SWING/STUCK/RECOVER/TURN/CELEBRATE.
  La bajada empieza con `startSwing()` (gesto) y se resuelve con `chop(fuerza, lado)`; `impact()` es el evento de corte.
- `aizko_scene` — la partida. `Player` guarda el estado de cada jugador (tronco, aizkolari, tiempo, puesto…).
  Entrenamiento: 1 jugador, cámara que gira con él. Lehiaketa: hasta 4 a la vez en fila (`SPACING` 2.1 m), cámara fija,
  un panel por jugador.

## Pala (`src/games/pala/`) — diseño v2 de habilidad (SPEC §6), frontón de Urteta (Zarautz)
- `fronton` — el frontón de Urteta, estilo Wii Sports, en tres mallas: `mesh_` (suelo con oclusión suave, frontis verde
  enmarcado en rosa con la pilastra y el escudo, pared izquierda con postes numerados —falta y pasa en rosa fuerte—,
  gradas de hormigón con bancos de madera y barandillas, escalinata del fondo, terreno, camino y valla), `roof_`
  (cubierta de madera a dos aguas, vigas curvas laminadas, pies sobre la pared izquierda, columnas blancas y farolas) y
  `far_` (árboles de bolas, baserris y montes). Columnas y farolas van aparte (`drawColumns(eye)`): cuando la cámara sale
  fuera de su fila, las cercanas se desvanecen para no tapar la cancha (`COLUMN_*`). Público Mii sentado en las gradas (`cheer`, `clap`). En 2D
  (`drawLabels`): números de los postes y URTETA / 1997, proyectados y escalados con la distancia. Medidas de juego en
  `tuning.h` (sección Palas); las del decorado, constantes arriba de `fronton.cpp`. La forma de la grada está en `court.h` (`floorY(x, z)` = altura del
  suelo): la usan el dibujo, la pelota (`Ball::step`), los pelotaris (`PalaScene::climb`, `CLIMB_*`), las sombras y las dianas; las alturas de golpe se miden
  sobre ese suelo (`overFloor`). El público se aparta (`Fronton::dodge`). El ancho entre la raya y la grada es `SIDE_W`; mueve grada, columnas y cubierta. Los árboles del fondo van más allá
  de z ≈ 44 para no tapar la cámara (que llega a z ≈ 42), y la cubierta está por encima de su altura máxima (~10,6 m).
- `ball` — `Ball`: física a **pasos fijos** de 1/240 s (`acc` guarda lo que sobra), así la trayectoria prevista es exactamente la que hará la pelota (suelo, frontis, pared izquierda, rebote) y estado de la jugada (`needFrontis`,
  `bounces`, `drop` = saque botado). `step()` devuelve eventos con el estado de ese instante; las reglas las aplica la
  escena. `BallPath::predict()` simula hacia delante (con botes y tiempo desde el bote: volea / bote pronto).
- `pelotari` — `Pelotari`: Mii mirando al frontis (−Z) con la pala en la mano derecha (`buildPala`: contorno por filas; agujeros y
  sello, en malla aparte que solo se dibuja de cerca, `MARKS_MIN_PX`). Piernas con los huesos del cuerpo
  de Resort (`CharacterPose::legL/legR/kneeL/kneeR`): espera flexionado, carrera, plantado (ya no se usa en la partida), paso al golpear.
  `swing(lado, altura, contactoEn, fuerza)` hace que la pala llegue a la pelota justo en el impacto (se reajusta si ya
  iba). Celebración y lamento tras cada tanto (`setMood`); al ganar el partido, `Victory`. `palaTip()/palaCenter()` para la estela.
- `pala_net.inc` (incluido al final de `pala_scene.cpp`) — la pala en red: cola de jugadas por pasos, turno, vuelta tras un corte.
- `pala_scene` — la partida. **Equipos**: banaka huecos 0 contra 1; binaka 0-1 contra 2-3 (`team()`, `member()`); cada
  humano va en el hueco que eligió en Posizioak (`teamSlots`) y el resto es CPU. El tanto, el saque y
  el turno son **del equipo** (`teamScore_`, `mustTeam_`): cualquiera de los dos puede golpear. `pickHitter()` decide tras
  cada golpe quién del equipo va a por la pelota (`teamHitter_`, el más cerca del punto de golpe; los humanos con
  ventaja `DOUBLES_HUMAN_PREF`): la CPU solo va si es ella; si no, espera delante o atrás (`rolePos`, al revés que su
  compañero humano). Al recuperar el saque, binaka saca el otro del equipo (`nextServer_`). Cada jugador rellena un `Ctl` (stick, mira → `aimNudge`/`aimMove`, A, B, latigazo) desde el
  mando (`readHuman`) o la CPU (`updateBot`), y el resto del código es el mismo para los dos.
  - **Mira**: `readHuman` convierte cada toque de flecha en `aimNudge` (`AIM_STEP`); la CPU la lleva con `aimMove` a
    `AIM_BOT_SPEED`. `updatePlayer` mueve `aimTarget` (en `AIM_MIN..AIM_MAX`) y suaviza `aim`; `aimGlow` = se está moviendo
    (se dibujan las posiciones). Solo se dibujan las del equipo `mustTeam_`. No suben de `AIM_TOP_Y` en pantalla.
  - **Saque**: A pone `serveT_` a 0 (carrerilla), a `SERVE_RUN_T` bota (`startDrop`) y `serveLeft()` dice cuánto falta para el
    momento bueno.
  - **Guía del suelo** (`updateGuide` / `drawGuides`, solo `guide` = humanos; escena 18, la CPU del jugador 1):
    `planGuide()` calcula **una sola vez**, al golpear el rival, las dos ocasiones (`Player::ch`): `plannedContact()`, el punto
    "normal" (tras el bote, media altura), y `secondContact()`, el siguiente paso bueno. Cada una con su sitio (a `SWEET_DIST` del
    lado más cercano; pegado a la pared, de revés) y su hora en `ballT_` (reloj que solo corre con la pelota). **No recalcular el
    sitio en cada frame: era lo que hacía saltar la diana.** `pickChance()` elige cuál manda (`guideTry`: la que pisa; si no, la
    primera a la que llegue); la otra se dibuja con `GUIDE_GHOST_A`. `guideT` = cuánto falta. Se
    dibuja en 3D antes de los pelotaris (no los tapa) y sin mirar la profundidad (el decorado no la tapa), con mallas blancas teñidas con `gfx::setTint`. `guideDone` al
    golpear o al cerrarse (`guideFlash`); se reinicia en cada golpe nuevo.
  - **Golpe** (`tryHit`): `closest()` busca cuándo pasa la pelota más cerca (historial hacia atrás + `BallPath`); calidad
    = tiempo × sitio × altura con ventanas que se estrechan con la fuerza y en volea/bote pronto. Si llega pronto,
    queda pendiente hasta que la pelota llega.
  - **Tiro** (`doHit` + `solveShot`): la mira `u` (frontis −1..1, pared izquierda < −1) da el punto; el botón
    (B / nada / A) la profundidad; la fuerza la velocidad; `solveShot` prueba alturas simulando `Ball` y elige la que
    bota más cerca de la profundidad pedida (las biparetas salen solas de la física). La calidad mete error y quita
    velocidad. El peloteo se acelera: `heat_` suma `RALLY_GAIN` según la zona del golpe y multiplica la velocidad (entera desde fuerza `RALLY_FULL_S`). En morado, `inShot` busca
    la mira más cercana con la que bota dentro (`landX`, sin simular) y lo comprueba simulando.
  - **CPU** por niveles (`tuning::BOT_LEVELS`, `MatchConfig::level`): elige dónde golpear en la trayectoria, se coloca a
    `SWEET_DIST`, lleva la mira con sus "flechas" (`aimMove`) adonde quiere, elige tipo de golpe según el rival y golpea con su error de tiempo.
  - **Cámara** (`updateCamera`): dirección fija desde atrás-derecha; objetivo entre el pelotari que golpea y la pelota;
    distancia según la z de la pelota (cerca del frontis = cerca); si no caben el que golpea, la pelota y los humanos,
    primero abre el FOV (hasta `CAM_FOV_MAX`) y luego se aleja (hasta `CAM_DIST_MAX`).
    Presentación (`draw`, `PALA_INTRO_T`): desde lo alto de las gradas, junto a las columnas, mirando al frontis con la
    cubierta encima, y baja a la cámara de juego; abajo, el nombre del frontón (`txt::PALA_PLACE`).
  - Efectos 2D: estela de la pala, anillo en el frontis, chispa del golpe, mira; HUD con marcador, tiempo/sitio del
    último golpe, tipo de golpe según los botones y tarjeta "Nola jo" (entrenamiento).
- `whiptest` — "Pala: kolpe proba": el latigazo en directo y grabación guiada para calibrarlo.
- `pala_howto` — "Nola jokatu" animado (estilo Resort, como el de aizkolaritza) al empezar el entrenamiento: moverse,
  apuntar con las flechas (bipareta), latigazo (Wii Remote 3D de `game/remote3d`), tipos de golpe y punto dulce.
- `showcase` — escena de prueba 16: un pelotari de cerca repitiendo todas sus animaciones.

## Puntero y mandos (experiencia de uso)
- `input`: el IR se lee de todos los mandos (`WPAD_FMT_BTNS_ACC_IR`, `setPointerArea` con el tamaño de la pantalla
  virtual); `Pad::irValid/irX/irY`, pilas en % (`battery`, `batteryBars`, `batteryLow`).
- `ui`: `updatePointer()` y `drawPointers()` los llama `scenes::frame`; la mano solo se dibuja si la escena llamó a
  `usePointer()` ese frame (lo hace `ListMenu::update`). Para que un botón responda al puntero, dibujarlo con
  `ui::menuButton(menu, i, …)` o apuntar su rectángulo con `menu.place(i, …)`; pantallas con interacción propia usan
  `ui::pointerOver(x, y, w, h)` + A.
- Aspecto (diseño propio, 2026-12): `ui::glassEx` (panel de cristal: sombra doble, halo que respira si está elegido,
  brillo arriba, destello al pulsar), `ui::buttonEx(…, appear, press)` (aparece con rebote y se aplasta al pulsar);
  `ListMenu` lleva `age` (entrada en cascada de `menuButton`) y `press[]`. La mano es la textura RGBA8 `data/hand.bin` (de
  `tools/gen_hand.py` desde `assets/ui/hand_source.png`; imprime la punta del índice y el número para `HAND_*` de `ui.cpp`); se suaviza, se levanta y crece
  sobre un botón (`hovered()`), y A deja una onda. La portada es `scenes/title.cpp`, y si hay canción antes va la intro (`scenes/intro.cpp`: planos en pulsos de la canción, `INTRO_*` en `tuning.h`; manda `music::time()`); el logo, una textura (`TEX_LOGO`, `gfx::beginImage`) con una casilla por letra: `tools/gen_logo.py`.
- `ui::Confirm`: diálogo "¿Seguro?" (Bai/Ez, empieza en Ez) para acciones que tiran algo (pausa de la lehiaketa).
- `Settings::seenHowTo[]`: el tutorial de cada deporte solo sale solo la primera vez; `ui::hints(a, b, plus)` admite
  una tercera pastilla (+ Saltatu).
- `scenes/common`: `missingRemote()` y `drawConnectOverlay()` — en partida, si falta el Wii Remote de un humano (o el
  Nunchuk en la pala), todo se para con el aviso. `scenes::frame` avisa una vez de las pilas bajas y el diálogo de HOME
  enseña las pilas de cada mando.

## Convenciones
- Caras en orden antihorario → `GX_CULL_FRONT`; `MeshBuilder::tri()` orienta las caras solo con un vector "hacia fuera".
- Unidades: metros. El suelo es y = 0.
- Las mallas no tienen destructor: se liberan con `release()` o viven toda la partida.
- Los textos con `font::draw` llevan contorno; `font::plain` sin contorno.
- Recursos nuevos: generarlos con un script en `tools/` (nunca binarios hechos a mano) y apuntarlos en `ASSETS.md`.
