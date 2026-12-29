# Gestos con el Wii Remote: método y datos

## Lo que el Wii Remote puede y no puede medir (sin MotionPlus ni puntero)
- **Acelerómetro de 3 ejes** a ~100 lecturas/s (se leen todas con `WPAD_ReadPending`, no una por frame).
- **Quieto**: solo mide la gravedad → sabe hacia dónde apunta (no el giro alrededor de la vertical).
- **Moviéndose**: gravedad + aceleración del movimiento mezcladas. Los movimientos fuertes se ven muy bien; los lentos
  casi no.
- **No sabe dónde está la mano.** Arriba a la derecha y arriba a la izquierda con la misma inclinación dan lecturas
  idénticas (comprobado con datos: diferencia nula). Cualquier "lado" se decide por el movimiento, no por la posición.
- **Satura en ~±5 g por eje** (|a| máx. ≈ 8,7 g): los golpes fuertes llegan al tope.
- Ejes del mando real: X a lo ancho (cruceta), Y a lo largo, Z hacia los botones. **Punta hacia arriba = gravedad en
  −Y** en el mando real; en Dolphin es al revés (para "subir" en Dolphin se usa la tecla K).

## Método para diseñar y calibrar un gesto (lo que funcionó con el hachazo)
1. **Definir el gesto por escrito con el usuario**: agarre + fases (p. ej. subir / bajar). Un gesto concreto y siempre
   igual es mucho más fácil de detectar que uno libre. Apuntarlo en `docs/DECISIONES.md`.
2. **Grabar datos reales etiquetados** con la telemetría (`docs/HARNESS.md`): en la pantalla de prueba del gesto, botón 1
   = **grabación guiada** (la pantalla pide el gesto a hacer y etiqueta cada uno). Mínimo ~15 por clase; mejor 30.
   Guardar el CSV en `tuning-data/AAAA-MM-DD-<qué>.csv`.
3. **Mirar los datos** antes de programar: `tools/analyze_gestures.py`, `tools/compare_sides.py`, o un script de rasgos
   (ver más abajo). Preguntas clave: ¿qué separa las clases?, ¿cuánto margen hay?, ¿cuándo pasa cada fase (ms)?
4. **Detector simple con rasgos físicos** (máquina de estados + pocos rasgos), constantes en `tuning.h`.
   Para separar clases, un discriminante lineal (LDA) con 2–4 rasgos y **validación dejando uno fuera**.
5. **Réplica en Python** (`tools/replay_detector.py`) idéntica a `input.cpp`: medir aciertos sobre todos los CSV
   antes de mandar nada a la Wii. Mantenerlas sincronizadas.
6. Probar en la Wii (actualización en caliente), recoger la impresión del usuario y volver a grabar si hace falta.

## El hachazo (aizkolaritza) — estado actual
Gesto oficial: pulgar en 1-2 · subir por un lado hasta "JO!" · bajar en diagonal al centro **sin girar la muñeca**.

| Fase | Cómo se detecta | Constantes (`tuning.h`) |
|---|---|---|
| Subir | ángulo = atan2(−ay, az) con la lectura directa (si 0,5 < \|a\| < 3 g) o la gravedad filtrada; arriba del todo son 240–270° | `RAISE_ON_DEG` 120°, `RAISE_HOLD` 50 ms acumulados, `RAISE_RAW_*` |
| Armado | estado ARMED (la barra *Altuera* se pone verde con "JO!") | — |
| Bajar | \|a\| > 3 g desde ARMED **o desde RAISING** (golpeando seguido no se para arriba) | `SWING_START_G` |
| Resolver | en el **pico**: pico ≥ `CHOP_MIN_G` y \|a\| < 0,85 × pico (≈30 ms tras el pico); si no, al bajar de 1,4 g | `PEAK_DROP`, `CHOP_MIN_G[3]` (sensibilidad) |
| Fuerza | (pico − mín) / (8,5 − mín) → 0,25..1; en el juego corta 0,3 + 0,7·fuerza² | `CHOP_FULL_G` |
| Lado | ∫ax e ∫ax de la 1.ª mitad, desde el inicio de la bajada hasta el pico: puntos = −1,72·∫ax − 10,74·∫ax₁ − 1,32 (> 0 = derecha) | `SIDE_W_*`, `SIDE_CUT` |

Resultados con la réplica: grabación guiada con el agarre oficial (`2026-10-13-gidatua3.csv`) **15/16**; el golpe se
resuelve 11–58 ms después del pico.

### Lo aprendido con el hachazo
- Primer intento ("punta arriba" = armado) fallaba: al subir un hacha el mando sigue girando hasta ~250°.
- La gravedad filtrada no ve la subida si el gesto es rápido → usar la lectura directa cuando \|a\| es razonable.
- Subiendo con energía, arriba del todo ya hay 2–3 g → la bajada empieza a 3 g, no a 2.
- El lado: la inclinación arriba no sirve; el empuje lateral sí, pero depende del agarre (con el agarre nuevo cambió de
  signo) → por eso el agarre está fijado y el clasificador se ajusta con datos del agarre oficial.
- Tiempos medidos: inicio de la bajada → pico ≈ 170 ms; → fin ≈ 350 ms. Resolver al final metía ≈ 180 ms de retraso
  (se notaba: "el hacha toca la madera antes que yo"). Ahora la animación espera justo encima y entra en el pico.
- Sin pausa en el impacto ni temblor, el golpe "no pesa".

## El latigazo (pala) — sin calibrar con gestos de pala
Golpe de pala: un latigazo con el Wii Remote, **sin subirlo antes** (independiente del hachazo, en `stepWhip`).
Decide el **momento** (el pico es el instante del golpe), la **fuerza** y el **lado**: tiene que venir del lado de la
pelota (derecha o revés). El tipo de golpe va con las flechas arriba/abajo, no con el gesto.

| Fase | Cómo se detecta | Constantes (`tuning.h`) |
|---|---|---|
| Empieza | \|a\| > `WHIP_START_G` (2,2 g) → evento `whipStart` (para animar) | `WHIP_START_G` |
| Resolver | en el pico (\|a\| < 0,85 × pico, o 50 ms sin subir 0,3 g más: dando fuerte el mando satura en 7-8 g y se queda plano) si el pico ≥ `WHIP_MIN_G` (2,6 g) → evento `whip` | `WHIP_MIN_G`, `PEAK_DROP`, `WHIP_PLATEAU`, `WHIP_RISE_G` |
| Lado | media de la aceleración X sin gravedad en las 4 primeras lecturas: de derecha sube primero (> 0,5 g), de revés cae desde el principio (< −0,5 g); entre medias, o si cae y luego sube de 1 g (la mano atrás), no está claro (en juego, rojo) → `whip.side` | `WHIP_SIDE_*` |
| Rearmar | 0,12 s después y \|a\| < 2,2 g: echar la mano atrás no se come el golpe | `WHIP_COOLDOWN`, `WHIP_REARM_G` |
| Fuerza | (pico − 6) / (7,5 − 6) → 0..1: normales y fuertes, a tope; solo baja lo suave | `WHIP_SOFT_G`, `WHIP_FULL_G` |

Pantalla de prueba: Aukerak → Kolpe proba (Pala) (`games/pala/whiptest.cpp`, escena 14): gráfica de los 3 ejes y de
\|a\| con las líneas de inicio y de golpe mínimo, fuerza y pico del último latigazo. **Botón 1 = grabación guiada**:
pide por turnos LEUN eskuinetik / GOGOR eskuinetik / EZKERRETIK (revés) y etiqueta las lecturas con `S` / `F` / `B`.

**23/12/2026** (el usuario: "le daba y el personaje no le daba"), con los hachazos de `tuning-data/` como aproximación y
`tools/replay_whip.py`: golpes de ≥ 5 g detectados cerca de su pico 35/88 → **66/88**; retraso medio 83 → **45 ms**. En la
partida, a las personas se les perdona más (`ASSIST_HUMAN` en `tuning.h`; la CPU sigue con `ASSIST_CPU`): 0,30 s pronto /
0,25 s tarde, alcance 2 m, y un golpe mejor sustituye al que está en camino. Con la escena 24 (la CPU imita a una persona,
con errores supuestos) le da al 64 % → 86 % de las pelotas y el desvío de la mira baja de 0,30 a 0,06 (medio frontis = 1).
Cada golpe de una persona sale en la telemetría: `# pala tau=… dist=… f=… q=… mira=… va=…`.

**Lado, precisión** (23/12, `replay_whip.py --lado`, `tuning-data/pala/`): grabación guiada (17 golpes) 15 bien, 1 mal, 1 en duda;
partidas (44 golpes, lado real = dónde estaba la pelota) 33 bien, 5 mal, 6 en duda. Casi todos los "mal" de partida tienen la
forma clara del otro lado: probablemente dio de verdad por el lado contrario. Son golpes de una sola persona (diestra, por
cómo se mueve): falta probar con otros jugadores y con zurdos. Picos: suaves 6,4-8,5 g, fuertes 8,7-8,8 g (el mando satura).
**Regla en juego**: del lado contrario claro (y pico ≥ `WHIP_SIDE_CLEAR_G`) no le da; dudoso o flojo, rojo; en el saque no se mira.
Con el detector completo sobre esas partidas (46 golpes): 29 bien, 10 dudosos, 5 no le habría dado, 2 sin emparejar; guiada 15 / 1 / 1.
Ojo al analizar telemetría: el reloj vuelve a cero en cada arranque; separar por sesión antes de comparar tiempos.
**Fuerza** (29/12, mismos datos): antes iba de 2,6 a 7,5 g y los suaves salían con 0,78-1. Picos: suaves (7 golpes) 6,4-8,0 g, fuertes (5) 8,6-8,9;
partidas (122) mediana 7,85. Con 6 → 7,5 g: suaves 0,28 · 0,5 · 0,5 · 0,64 · 0,93 · 1 · 1, fuertes 1; en partida, los 77 de 122 que iban a tope siguen igual.
Si los suaves siguen saliendo rápidos, subir los dos (6 → 8,8 separa del todo suave y fuerte, pero frena también los normales).
**Diana**: morado / verde / amarillo / rojo = hasta 0,06 / 0,12 / 0,20 / 0,30 s antes (tarde, × 0,83): `ZONE_T`, `ZONE_Q`.

Valores puestos a ojo a partir del hachazo: **falta grabar latigazos reales** (suaves, normales, fuertes; de derecha
y de revés) y ajustar con datos. También: comprobar el retraso entre el golpe real y el evento.
- La **guía del suelo** de la pala se cierra `GUIDE_LEAD` (45 ms) antes del contacto porque el evento `whip`
  llega ≈ 45 ms después de que el golpe llegue arriba (medido con los hachazos). **A calibrar**: con telemetría en la
  Wii, mirar el `tau` de los golpes hechos "al cerrarse el anillo" y llevar `GUIDE_LEAD` a que la media sea ≈ 0.

### Datos (`tuning-data/`)
| Fichero | Contenido |
|---|---|
| `2026-10-13-eskuina.csv` | 6 gestos derecha (+/−), agarre antiguo |
| `2026-10-13-ezker-eskuin.csv` | 18 gestos etiquetados con ←/→, agarre antiguo, gestos sueltos |
| `2026-10-13-gidatua2.csv` | grabación guiada, golpes seguidos, agarre antiguo |
| `2026-10-13-gidatua3.csv` | grabación guiada con el **agarre oficial** (la que manda) |

Formato de cada línea: `mando,ms,ax,ay,az,gx,gy,gz,egoera,kolpea,botoiak,etiketa` (g = gravedad filtrada;
egoera 0 idle, 1 subiendo, 2 armado, 3 bajando, 4 enfriando; botoiak en hex; etiqueta R/L/-).
Las líneas `# conexion …` separan sesiones; puede haber líneas rotas (los scripts las descartan).
