# Cómo crear un deporte nuevo

Objetivo: que cada deporte sea una carpeta y una línea en el registro, reutilizando motor, personajes y UI.
**Suelos, paredes, tejados y hierba, con textura** (`b.mat(TEX_…, metros)`), no con geometría repetida; si falta una, añadir su función a
`tools/gen_textures.py` (`python tools/gen_textures.py data build/review/texturas.png`), a `texture.h/.cpp` y a la panorámica (escena 22+).
**Cada deporte va en un sitio real que elige el usuario** (aizkolaritza = probaleku de Usurbil, `src/game/world.cpp`):
preguntarle dónde, mirar satélite y Street View (las miniaturas `streetviewpixels-pa.googleapis.com/v1/thumbnail?panoid=…&yaw=…`
se ven en el navegador aunque el visor 3D no cargue) y modelar lo reconocible desde donde mira la cámara.
Referencia completa: Aizkolaritza (`src/games/aizkolaritza/`). Juego de pelota con Nunchuk y CPU que se mueve: Pala
(`src/games/pala/`). Si el sitio real aún no está decidido, se puede empezar con un escenario provisional propio
(la pala usa un frontón genérico y no `sharedWorld()`, salvo el cielo y las sombras).

## 0. Antes de programar (con el usuario)
1. **El deporte real**: cómo se hace, cómo se gana, qué hace el cuerpo. Escribirlo en `docs/SPEC.md` (nueva sección).
2. **El gesto con el Wii Remote** (lo más importante). Diseñarlo con `docs/GESTOS.md`:
   - qué mide el acelerómetro y qué no (no sabe la posición de la mano; solo orientación cuando está quieto y
     aceleración cuando se mueve fuerte),
   - definir **agarre + fases** del gesto por escrito, igual que el hachazo, y apuntarlo en `docs/DECISIONES.md`.
3. **Modos**: Entrenamendua (1 jugador, con tarjeta "Nola jo") y Lehiaketa (1–4 **a la vez**, cada uno con su
   mando, puestos en fila o enfrentados según el deporte). Qué son las "rondas" del deporte.

## Orden: cuatro puertas, sin saltarse ninguna
Cada una se enseña al usuario (lámina de `review.ps1` o vídeo) y no se pasa a la siguiente hasta que la aprueba.
1. **Bloques**: cajas y colores planos, cámara definitiva, un jugador y la CPU. ¿Se entiende qué pasa sin leer nada?
2. **Tacto**: gesto calibrado, respuesta al impacto, sonido. ¿Dan ganas de repetir? Si no es divertido en bloques, el arte no
   lo arregla: volver a la puerta 1.
3. **Arte**: escenario y animación con el presupuesto de `docs/CALIDAD.md`. La cámara ya no cambia, así que solo se detalla
   lo que ella ve.
4. **Remate**: menús, tutorial, pantalla de victoria (`game/party`, `Victory`; con `menuMusic()` y `musicVolume()` como en la pala), resultados, récords, 1-4 jugadores, y rendimiento medido en la Wii.

## 1. Código
```
src/games/<nombre>/
  <objeto>.h/.cpp          lo que se manipula (piedra, cuerda, sierra…) con su malla y física
  <personaje>.h/.cpp       rig de animación encima de game/character (como Aizkolari)
  <nombre>_scene.cpp       la partida: struct Player por jugador, estados INTRO→COUNTDOWN→PLAY→FINISH→RESULTS
```
1. Añadir la carpeta a `SOURCES` en el `Makefile`.
2. Declarar la fábrica en `src/scenes/scenes.h`: `Scene* make<Nombre>Scene(const MatchConfig& cfg);`
3. Registrar el deporte en `src/game/sports.cpp` (sustituye su entrada "Laster!"):
   `{txt::NOMBRE, txt::NOMBRE_DESC, txt::NOMBRE_ROUNDS_Q, 3, make<Nombre>Scene, make<Gesto>TestScene}`.
   Opcionales al final: jugadores máximos, valores a enseñar en las rondas y título de "elegir personaje"
   (ejemplo: la pala, `4, PALA_POINTS, txt::CHOOSE_PELOTARI, true, true, true`: nivel de la CPU, Nunchuk y **binaka**).
   Con `teams` la lehiaketa acaba en Posizioak (banaka/binaka, quién contra quién y los tantos: `MatchConfig::doubles`,
   `slot`) y la escena coloca a cada uno con `teamSlots()`, la CPU en los libres (ver `pala_scene`).
4. Textos en euskera en `src/game/text.h`.
5. Constantes ajustables en `src/engine/tuning.h` (sección del deporte).
6. **Gesto**: si es distinto del hachazo, añadir un detector propio en `src/engine/input.cpp` (otra máquina de estados,
   con sus eventos en `Pad`) y su réplica en `tools/replay_detector.py` (o un `replay_<gesto>.py`).
7. Récords: `SaveData.records` es de aizkolaritza y `SaveData.pala` de la pala; añadir el bloque del deporte nuevo al final
   (subir `VERSION` y migrar la anterior en `save.cpp`).

## 2. Plantilla de la escena (resumen de aizko_scene.cpp)
- `Player { pad, bot, prof, <objetos>, estado propio, timer, rank, … }` y `Player pl_[MAX_PLAYERS]`.
- Entrenamiento: cámara cercana; Lehiaketa: cámara que encuadra a todos + `sharedWorld().setCameraHide(eye, true)`.
- HUD: entrenamiento con indicadores grandes; lehiaketa con un panel por jugador abajo y avisos sobre cada cabeza
  (`gfx::project`). Nada de textos que roten (ver DECISIONES).
- Pausa con +, resultados con "Berriro jokatu / Menura itzuli", récord con `save::write()`.
- CPU: un `updateBot()` que haga el gesto "de mentira" con tiempos humanos.
- Sensación: pausa de impacto, temblor según la fuerza, partículas según la calidad, vibración del mando.

## 3. Pruebas (ver `docs/HARNESS.md`)
1. Añadir valores a `START_SCENE` en `src/scenes/dev.cpp` para arrancar directo en la partida (con CPU) y en la prueba del gesto.
2. `scripts/review.ps1 -Scenes "N:20"` y pasar la lista de `docs/CALIDAD.md` (skill `pulir`).
3. Wii real: `scripts/deploy.ps1` (en caliente) y grabación guiada en la pantalla de prueba del gesto → calibrar con
   datos (`docs/GESTOS.md`) → comprobar con la réplica → mandar.

## Checklist de "deporte terminado"
- [ ] Gesto definido por escrito y calibrado con grabaciones reales (aciertos medidos con la réplica)
- [ ] Entrenamendua con tarjeta "Nola jo"
- [ ] Lehiaketa 1–4 a la vez + CPU + resultados + récord
- [ ] Lista de `docs/CALIDAD.md` pasada con láminas de todas sus pantallas
- [ ] Probado en Wii real (con varios mandos en lehiaketa) y a 60 fps (`# perf`)
- [ ] SPEC, ROADMAP, DECISIONES y GESTOS actualizados; capturas en README
