# Herri Kirolak Wii — instrucciones para agentes

Juego homebrew para la **Wii real** del usuario, estilo **Wii Sports**, con deportes rurales vascos (herri kirolak).
C++17 + libogc (devkitPro). Se prueba en Dolphin y en la Wii por WiFi. Repo público: github.com/izeta8/herri-kirolak.
Estado: **Aizkolaritza terminado** y **Pala** implementada (banaka/binaka, pendiente de validar en Wii real). Siguiente: ver `docs/ROADMAP.md`.

## Qué leer y cuándo
| Vas a… | Lee |
|---|---|
| empezar cualquier tarea | este fichero + `docs/ROADMAP.md` (por dónde vamos) |
| tocar algo que el usuario ya decidió (controles, UI, modos) | `docs/DECISIONES.md` — **no deshacer decisiones sin preguntar** |
| entender el código / el motor | `docs/ARQUITECTURA.md` |
| crear un deporte nuevo | `docs/NUEVO-JUEGO.md` (+ skill `nuevo-juego`) |
| diseñar o ajustar un gesto del mando | `docs/GESTOS.md` (+ skill `calibrar-gesto`) |
| compilar, probar en Dolphin, mandar a la Wii, telemetría | `docs/HARNESS.md` (+ skills `probar-en-dolphin`, `mandar-a-wii`) |
| algo raro con la Wii, la red, Dolphin o Windows | `docs/WII-NOTAS.md` |
| tocar el online (red, salas, servidor) | `docs/ONLINE.md` |
| qué es el juego (specs) | `docs/SPEC.md` |
| **cualquier cosa que se vea** (gráficos, UI, cámara, animación) | `docs/CALIDAD.md` (+ skill `pulir`) |

## Reglas de trabajo
- El usuario habla **castellano**; los textos del juego van en **euskera** y todos en `src/game/text.h`.
- **Lo visual no está hecho hasta verlo**: `scripts/review.ps1` antes y después, abrir las láminas y pasar la lista de
  `docs/CALIDAD.md`. Que compile o que "debería verse bien" no cuenta. Decir también lo que ha quedado mal.
- Tareas medianas: implementar → compilar → revisar con `review.ps1` → si hace falta, Wii real con
  `scripts/deploy.ps1` → commit + push. Comprobar siempre también la CPU (escenas 6 y 7 en aizkolaritza; 11 y 13 en pala).
- Todo lo que afecta al tacto (gestos, tiempos) se decide **con datos reales** (telemetría + réplica), no a ojo.
- Rendimiento: lo mide la Wii (`# perf` en la telemetría), no Dolphin. Presupuesto en `docs/CALIDAD.md`.
- Constantes ajustables en `src/engine/tuning.h`; nada de números mágicos sueltos.
- El repo es **público**: solo assets propios o CC0/OFL (apuntarlos en `ASSETS.md`). Nada de Nintendo ni ISOs.
- No pedir al usuario usar la SD (no tiene lector). Instalar con USB o mandar por WiFi.
- Al pedir algo al usuario en la Wii: instrucciones cortas y numeradas (lo lee en el móvil con la tele delante).

## Mantener el harness al día (obligatorio al terminar cada tarea)
1. `docs/ROADMAP.md`: marcar lo hecho y añadir lo nuevo pendiente.
2. `docs/DECISIONES.md`: cualquier decisión nueva del usuario (con fecha y motivo).
3. `docs/ARQUITECTURA.md` / `docs/NUEVO-JUEGO.md`: si cambia la estructura, un módulo o la forma de añadir cosas.
4. `docs/GESTOS.md`: si cambia un detector o sus constantes (con los aciertos medidos) y nuevos `tuning-data/`.
5. `docs/WII-NOTAS.md`: cada trampa nueva descubierta.
6. `docs/HARNESS.md` y las skills (`.claude/skills/`): si cambia un script, una escena de prueba (`START_SCENE`) o el flujo.
7. Si los docs y el código no coinciden, manda el código: corregir los docs.

## Entorno (Windows, torre del usuario)
- Proyecto en `D:\PROYECTOS\herri-kirolak`; devkitPro en `C:\devkitPro` (C: casi lleno: todo lo demás en D:).
- Dolphin portable en `D:\Tools\Dolphin\Dolphin-x64`.
- Wii en la WiFi de casa (MAC 78-a2-a0-91-11-36; `deploy.ps1` la encuentra). Torre por cable: 192.168.1.129.
- Blender: hay un servidor MCP configurado, pero el 23/12/2026 no respondía ni se encontró instalado. Comprobarlo antes de contar con él.
- D: también va justo de espacio (6,8 GB libres el 23/12/2026): no dejar vídeos ni volcados en `build/`.

## Comandos rápidos
```
scripts/build.ps1                             # build/boot.dol
scripts/build.ps1 -Test -Scene 6              # build-test/boot.dol, escena directa + golpes con botones
scripts/build.ps1 -Scene 8 -OutDir build-rec  # escena directa sin DEBUG_INPUT (para grabar en la Wii)
scripts/review.ps1 -Scenes "6:20,11:25" -Name despues -Compare antes   # láminas de varias escenas de una vez
scripts/run.ps1 [-Dol ruta] [-Wait]           # Dolphin (-Wait espera a que aparezca la ventana)
scripts/screenshot.ps1 -Name x                # build/screenshots/x.png
scripts/keys.ps1 X,DOWN,X                     # teclas en Dolphin
scripts/online-test.ps1 -People "1,1" -Shots 5  # online: servidor local y varios Dolphin jugando solos
scripts/build.ps1 -Wii                        # build-wii/boot.dol: con los Miis dentro, para la Wii (no repartir)
scripts/deploy.ps1 [-Dol ruta]                # a la Wii (en caliente o wiiload)
scripts/install-usb.ps1 -Drive F              # instalar en el USB de la Wii
scripts/install-wifi.ps1                      # instalar en la SD de la Wii por WiFi (Homebrew Channel abierto)
python tools/replay_detector.py tuning-data/*.csv
```
