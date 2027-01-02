#pragma once
// Constantes de ajuste fino. Casi todo esto hay que afinarlo probando con un Wiimote real.
namespace tuning {

// --- Detector de hachazo. Valores sacados de gestos reales grabados por telemetría (tuning-data/) ---
// Subir: el mando gira sobre su eje X desde "apuntando a la tele" (0°) hasta quedar por encima
// del hombro (unos 240-270°: la punta hacia abajo por detrás). Se mide con la lectura directa del
// acelerómetro, porque la gravedad filtrada no llega a verlo si el gesto es rápido.
constexpr float RAISE_SIGN = -1.0f;     // en el mando real, punta arriba = gravedad en -Y
                                        // (en Dolphin es al revés: para "subir" usar la tecla K, no I)
constexpr float RAISE_ON_DEG = 120.0f;  // ángulo para considerar el hacha arriba
constexpr float RAISE_OFF_DEG = 70.0f;  // con la gravedad filtrada por debajo: deja de estar armado
constexpr float RAISE_HOLD = 0.05f;     // s acumulados por encima de RAISE_ON_DEG para armar
constexpr float RAISE_RAW_MIN_G = 0.5f; // la lectura directa solo cuenta si |a| está entre estos valores
constexpr float RAISE_RAW_MAX_G = 3.0f;  // golpeando seguido, arriba del todo el mando ya va a 2-2.5 g
// Bajar: los hachazos reales dan picos de 7-8.7 g (el mando satura en ~5 g por eje);
// subir el mando no pasa de ~2.4 g
constexpr float SWING_START_G = 3.0f;   // |a| que inicia la bajada (arriba del todo puede haber 2.5 g)
constexpr float SWING_END_G = 1.4f;     // |a| por debajo del cual la bajada ha terminado
constexpr float SWING_MAX_TIME = 0.45f; // s
constexpr float CHOP_MIN_G[3] = {2.6f, 3.6f, 4.6f};  // pico mínimo según sensibilidad (suave/normal/fuerte)
constexpr float CHOP_FULL_G = 8.5f;     // pico que da fuerza máxima (los hachazos reales dan 5-8.8 g)
constexpr float CHOP_COOLDOWN = 0.2f;   // s
// El golpe se resuelve en el pico de fuerza (cuando |a| baja de PEAK_DROP × pico), que es cuando el
// jugador "golpea" (≈170 ms tras empezar a bajar); esperar al final de la bajada metía ≈180 ms de retraso.
constexpr float PEAK_DROP = 0.85f;
// Lado de la V con el gesto oficial (pulgar en 1-2, bajar en diagonal sin girar la muñeca), con la
// aceleración X desde que empieza la bajada (|a| > 3 g) hasta el pico. Desde la derecha la mano acelera
// primero hacia un lado; desde la izquierda, hacia el otro. Ajustado con tuning-data/2026-10-13-gidatua3.csv
// (15 de 16 en validación cruzada):
//   puntos = W_IX·∫ax + W_IX1·∫ax(1ª mitad) + W_MINX·min(ax) + W_MAXX·max(ax) - CUT   (> 0 = derecha)
constexpr float SIDE_W_IX = -1.72f;
constexpr float SIDE_W_IX1 = -10.74f;
constexpr float SIDE_W_MINX = 0.0f;
constexpr float SIDE_W_MAXX = 0.0f;
constexpr float SIDE_CUT = 1.32f;
constexpr float SIDE_SCALE = 1.0f;      // puntos que cuentan como lado claro
// (antes: solo el empuje lateral, integral de la aceleración X durante la bajada, en g·s)
// Datos reales (golpeando seguido): desde la derecha -0.33..-0.94; desde la izquierda -0.24..+0.02
constexpr float LAT_MID_GS = -0.30f;    // frontera entre izquierda y derecha (37 de 38 bien en tuning-data)
constexpr float LAT_SCALE_GS = 0.15f;   // distancia a la frontera que cuenta como lado claro
constexpr float TILT_SIGN = 1.0f;       // signo global izquierda/derecha (también hay ajuste en Kolpe proba)
constexpr float TILT_FULL_G = 0.5f;     // (indicador en pantalla) g lateral de la gravedad = inclinación completa
constexpr float TILT_STRAIGHT = 0.03f;  // |tilt| menor = golpe recto (poco eficaz); casi nunca

// --- Aizkolaritza ---
constexpr float LOG_RADIUS = 0.24f;     // m
constexpr float LOG_LENGTH = 1.5f;      // m
constexpr float CUT_PER_CHOP = 0.105f;  // fracción del radio por golpe perfecto
constexpr float REPEAT_SIDE_FACTOR = 0.35f;  // golpe por el mismo lado de la V que el anterior
constexpr float STRAIGHT_FACTOR = 0.5f;      // golpe sin inclinar
constexpr bool FATIGUE_ON = false;          // de momento sin cansancio (se recuperaba demasiado rápido)
constexpr float FATIGUE_PER_CHOP = 0.1f;
constexpr float FATIGUE_RECOVER = 0.14f;     // por segundo
constexpr float FATIGUE_HEAVY = 0.7f;        // a partir de aquí los golpes pierden fuerza
constexpr float TURN_ALLOWED = 0.6f;         // profundidad (× radio) para poder darse la vuelta
constexpr float TURN_PROMPT = 0.9f;          // profundidad para mostrar "Buelta eman!"
constexpr float SIDE_MAX = 1.3f;             // profundidad máxima por lado (× radio)

// --- Palas: latigazo y nunchuk (sin latigazos reales todavía: ajustado con los hachazos de tuning-data y
// tools/replay_whip.py; calibrar con telemetría) ---
constexpr float WHIP_START_G = 2.2f;    // |a| que inicia el latigazo
constexpr float WHIP_MIN_G = 2.6f;      // pico mínimo para que sea golpe
// Fuerza 0..1 según el pico. Medido (tuning-data/pala, 23/12): suaves 6,4-8,0 g, fuertes 8,6-8,9; la mitad de los de partida, más de 7,85.
// De WHIP_FULL_G para arriba (normales y fuertes) es todo lo mismo; por debajo baja deprisa, para poder hacer dejadas lentas
constexpr float WHIP_SOFT_G = 6.0f;     // pico que da fuerza 0
constexpr float WHIP_FULL_G = 7.5f;     // pico que da fuerza máxima
constexpr float WHIP_COOLDOWN = 0.12f;  // s entre latigazos: corto, para que echar la mano atrás no se coma el golpe
constexpr float WHIP_REARM_G = 2.2f;    // |a| por debajo del cual puede empezar otro
constexpr float WHIP_PLATEAU = 0.05f;   // s sin subir más: ya es el pico (dando fuerte el mando satura en 7-8 g y se queda ahí)
constexpr float WHIP_RISE_G = 0.3f;     // g que tiene que subir para contar como "sigue subiendo"
// De qué lado viene el golpe: media de la aceleración X (sin gravedad) en las primeras WHIP_SIDE_N lecturas. De derecha X
// sube primero (+) y luego cae; de revés cae desde el principio (−). Si empieza cayendo pero luego sube de WHIP_SIDE_BACK_G,
// era la mano echándose atrás: no está claro. Medido el 23/12/2026 (ver docs/GESTOS.md)
constexpr bool WHIP_SIDE_COUNTS = true;  // por el lado contrario claro no le da; dudoso, en rojo (en el saque no se mira)
constexpr int WHIP_SIDE_N = 4;
constexpr float WHIP_SIDE_BACK_G = 1.0f;
constexpr float WHIP_SIDE_AGAIN = 0.35f;  // s: otro pico tan seguido es el final del mismo gesto; si contradice al primero, no está claro
constexpr float WHIP_SIDE_CLEAR_G = 4.5f;  // pico mínimo para decir "claramente por el otro lado"; más flojo es dudoso (rojo)
constexpr float WHIP_SIDE_G = 0.5f;     // g: por debajo de esta media no está claro
constexpr float STICK_DEADZONE = 0.15f;

// --- Palas: frontón (m). El frontis está en z = 0 y la cancha va hacia +z; pared izquierda en x = -COURT_W/2 ---
constexpr float COURT_LEN = 30.0f;      // largo de la cancha (frontón corto)
constexpr float COURT_W = 10.0f;        // ancho (de la pared izquierda a la línea del lado abierto)
constexpr float SIDE_W = 5.0f;          // contracancha: de la raya de fuera a la grada (que también se pisa, ver court.h)
constexpr float HIT_OUT_X = 7.6f;       // m por fuera de la raya hasta donde se da por alcanzable una pelota ya botada: hasta lo alto de la grada
// Subir a la grada (court.h): se sube corriendo, sin frenarse, a saltos
constexpr float CLIMB_LOOK_T = 0.15f;   // s: salta cuando el escalón está a esto de distancia
constexpr float CLIMB_RISE_T = 0.12f;   // s que tarda en llegar a su altura
constexpr float CLIMB_G = 17.0f;        // m/s²: gravedad del salto (más que la de verdad: saltos cortos)
constexpr float FAN_DODGE_R = 0.95f;    // m: el público se aparta cuando un pelotari llega a esto
constexpr float CUADRO = 3.5f;          // separación de las rayas de la pared izquierda
constexpr float WALL_H = 10.0f;         // altura del frontis y de la pared izquierda
constexpr float CHAPA_H = 0.9f;         // chapa: la pelota tiene que dar por encima
constexpr float TOP_LINE = 9.5f;        // línea de arriba del frontis
constexpr float FALTA_Z = 14.0f;        // saque: tiene que botar entre falta (cuadro 4)…
constexpr float PASA_Z = 24.5f;         // …y pasa (cuadro 7)
constexpr float SERVE_Z = 29.0f;        // desde donde arranca la carrerilla: la pelota tiene que botar DETRÁS del 7 sin pisarlo (z ≈ 25,2)
constexpr float SERVE_RUN_T = 1.1f;     // s de carrerilla desde que se pulsa A hasta que bota la pelota
constexpr float SERVE_RUN_V = 3.4f;     // m/s
constexpr float SERVE_HIT_T = 0.64f;    // s desde que la suelta hasta lo más alto del bote: ahí se le da
constexpr float SERVE_RUN_D = SERVE_RUN_V * (SERVE_RUN_T - 0.125f + SERVE_HIT_T / 2);  // m que avanza en total (~4,4)
constexpr float SERVE_BALL_VZ = SERVE_RUN_V * SERVE_HIT_T / 2 / 0.569f;  // para que la pelota avance lo mismo que él
constexpr float RECEIVE_Z = 23.0f;      // donde espera el que resta
constexpr float POINT_T = 2.2f;         // s de pausa tras cada tanto
constexpr float PALA_INTRO_T = 4.0f;    // s de presentación del frontón al empezar la partida

// --- Palas: pelota ---
constexpr float BALL_R = 0.035f;        // radio real
constexpr float BALL_DRAW_R = 0.11f;    // radio con el que se dibuja (si no, no se ve desde la cámara)
constexpr float BALL_G = 9.8f;
constexpr float FLOOR_E = 0.62f;        // rebote vertical en el suelo
constexpr float FLOOR_F = 0.86f;        // y lo que conserva en horizontal
constexpr float FRONTIS_E = 0.62f;      // rebote en el frontis (velocidad normal)
constexpr float FRONTIS_F = 0.9f;       // y lo que conserva en tangencial
constexpr float WALL_E = 0.7f;          // pared izquierda
constexpr float DROP_VY = -6.8f;        // saque: velocidad con la que el pelotari bota la pelota (m/s)
constexpr float DROP_Y = 1.0f;          // altura desde la que la suelta

// --- Palas: golpe (diseño v2 de habilidad, SPEC §6) ---
// Tipo de golpe según el botón pulsado al hacer el latigazo: 0 = B dejada, 1 = nada (media), 2 = A largo.
// Velocidad horizontal hacia la mira (m/s) con la fuerza mínima y máxima, y dónde bota al volver (z)
// La velocidad la pone la fuerza del golpe, no el tipo: a tope, los tres igual (el mínimo es el que hace falta para llegar a su sitio)
constexpr float SHOT_SPEED[3][2] = {{8.5f, 24.0f}, {12.0f, 24.0f}, {15.0f, 24.0f}};
constexpr float SHOT_DEPTH[3][2] = {{4.5f, 7.0f}, {13.0f, 17.5f}, {24.0f, 28.5f}};
constexpr float SERVE_DEPTH[3] = {16.0f, 19.0f, 22.3f};  // saque: siempre entre falta y pasa (más o menos al límite)…
constexpr float SERVE_BAD_DEPTH = 10.5f;   // …menos si se le da en rojo: no llega al 4 y es falta (solo hay un saque)
constexpr float SERVE_BAD_SPEED = 20.0f;
// Del saque depende de lo lejos que tiene que botar: más despacio no llegaría desde detrás del 7
constexpr float SERVE_SPEED[3][2] = {{21.5f, 24.0f}, {24.5f, 27.0f}, {27.0f, 30.0f}};
constexpr float SERVE_HEIGHT_ERR = 0.3f;   // × el error vertical en el saque: casi nunca falla por un mal gesto
// Riesgo: el golpe largo (flecha arriba) dado así de fuerte y en rojo se va fuera por el fondo con esta probabilidad
constexpr float RISK_STRENGTH = 0.75f, RISK_OUT = 0.33f;
constexpr float RISK_LONG = 1.8f;          // m que se pasa de la raya del fondo
constexpr float SHOT_MIN_SPEED_Q = 0.72f;  // con calidad 0 la pelota sale a este × la velocidad
// Mira (flechas izquierda/derecha del Wii Remote; se queda donde se deja): recorrido continuo. u en [-1, 1] = frontis (de la esquina con la pared al lado abierto);
// u en [-2, -1) = pared izquierda, hasta AIM_WALL_LEN m desde el frontis (biparetas)
constexpr float AIM_WALL_LEN = 7.0f;
constexpr float AIM_RATE = 24.0f;          // suavizado de la mira
constexpr float AIM_H_EVERY = 0.15f;       // s entre cálculos de la altura de la mira
constexpr float AIM_H_STRENGTH = 0.6f;     // fuerza con la que se calcula (un golpe normal)
constexpr float AIM_ERR = 0.9f;            // error de la mira (en u) con calidad 0
constexpr float AIM_ERR_TIMING = 0.5f;     // y cuánto lo desvía pegar pronto (hacia el ancho) o tarde (hacia la pared)
constexpr float HEIGHT_ERR = 3.5f;         // error vertical (m/s) con calidad 0: puede acabar en la chapa o alta
constexpr float AIM_MIN = -2.0f, AIM_MAX = 1.0f;  // fondo de la pared izquierda … lado abierto del frontis
constexpr float AIM_STEP = 0.5f;          // u por toque de flecha: 7 posiciones, 5 en el frontis y 2 en la pared (mantener no mueve)
constexpr float AIM_BOT_SPEED = 2.2f;     // u/s con la que mueve su mira la CPU
// Guía en el suelo (humanos): un anillo donde ponerse para que la pelota pase a la distancia de la pala, y otro que
// se va cerrando sobre él y se cierra en el momento de golpear
constexpr float GUIDE_R = 1.5f;            // m: radio de la diana (borde del rojo)
constexpr float GUIDE_CLOSE_T = 1.2f;      // s: el anillo del momento aparece esto antes y se va cerrando
constexpr float GUIDE_CLOSE_R = 2.0f;      // × GUIDE_R: tamaño del anillo del momento al aparecer
constexpr float GUIDE_AGAIN_T = 0.3f;      // s que tiene que faltar para la siguiente ocasión legal: si se pasó la primera, sale otra diana
constexpr float GUIDE_NEXT_Y = 0.95f;       // m: altura a la que se busca la segunda ocasión (cómoda)
constexpr float GUIDE_GHOST_A = 0.38f;     // opacidad de la otra ocasión: se ve dónde será, pero manda la primera
constexpr float GUIDE_PASS_T = 0.35f;      // s: el paso de la pelota junto al jugador es el de su diana si no difiere más que esto
constexpr float GUIDE_NEAR = 1.5f;         // m: así de cerca del sitio, el momento se calcula para donde está el jugador
constexpr float GUIDE_LEAD = 0.045f;       // s: se cierra esto antes del contacto (el latigazo se resuelve ~45 ms tras
                                           // el pico; A CALIBRAR con telemetría en la Wii)
// Punto dulce: tiempo (pico del latigazo frente al momento en que la pelota pasa a su lado) y sitio (distancia)
constexpr float HIT_WINDOW = 0.16f;        // s: fuera de esto, ni la toca
constexpr float SWEET_TIME = 0.035f;       // s: dentro de esto, tiempo perfecto
constexpr float SWEET_DIST = 0.78f;        // m: distancia ideal del cuerpo a la pelota (brazo + pala)
constexpr float SWEET_DIST_TOL = 0.2f;     // m: dentro de esto, sitio perfecto
constexpr float SWEET_DIST_FALL = 0.5f;    // m más allá de la tolerancia hasta calidad mínima
constexpr float SWEET_DIST_MIN_Q = 0.15f;  // calidad de sitio al límite del alcance
constexpr float REACH = 1.4f;              // m: más lejos, no llega
constexpr float REACH_Y_MIN = 0.1f, REACH_Y_MAX = 2.4f;
constexpr float SWEET_Y_LO = 0.35f, SWEET_Y_HI = 1.55f;  // alturas cómodas; fuera, peor calidad
constexpr float WINDOW_STRONG = 0.7f;      // con fuerza máxima las ventanas se estrechan a esto…
constexpr float WINDOW_SOFT = 1.25f;       // …y con la mínima se ensanchan a esto
constexpr float WINDOW_VOLLEY = 0.75f;     // volea y bote pronto: ventana más corta…
constexpr float SPEED_VOLLEY = 1.12f;      // …pero la pelota sale más rápida
constexpr float BOTE_PRONTO_T = 0.09f;     // s tras el bote que cuentan como bote pronto
constexpr float Q_GREAT = 0.85f, Q_GOOD = 0.5f;  // Bikain! / Ondo / Txarto
// Ayuda: cuánto perdona el golpe. La CPU juega con las constantes de arriba (sus niveles están ajustados con ellas); a
// las personas se les perdona más: el gesto real no es tan exacto, y la tele y el mando meten retraso
struct HitAssist {
    float early, late;       // s antes / después del momento ideal en que el golpe aún le da
    float sweetT;            // s: tiempo perfecto
    float soft, strong;      // × las ventanas con fuerza mínima / máxima
    float volley;            // × las ventanas en volea y bote pronto
    float reach;             // m: alcance (si llega pronto, el pelotari da el paso que falta)
    float distTol;           // m: sitio perfecto
    bool zones;              // la calidad del momento va por zonas de color (ZONE_T)
    float aimErr, aimTiming; // desvío respecto a la mira con calidad 0: al azar, y por pronto / tarde
    float heightErr;         // m/s: error vertical con calidad 0
};
constexpr HitAssist ASSIST_CPU = {HIT_WINDOW, HIT_WINDOW, SWEET_TIME, WINDOW_SOFT, WINDOW_STRONG, WINDOW_VOLLEY, REACH,
                                  SWEET_DIST_TOL, false, AIM_ERR, AIM_ERR_TIMING, HEIGHT_ERR};
// Las personas solo le dan estando dentro de la diana (GUIDE_R, tryHit); el alcance cubre la diana entera
// (a las personas no se les estrecha la ventana ni por fuerza ni por volea: la diana del suelo diría mentira)
constexpr HitAssist ASSIST_HUMAN = {0.30f, 0.25f, 0.06f, 1.0f, 1.0f, 1.0f, 2.6f, 0.45f, true, 0.15f, 0.15f, 1.2f};
// Zonas de la diana, de dentro afuera: morado, verde, amarillo, rojo. Hasta qué parte de la ventana llega cada una (dar
// antes: 0,06 / 0,12 / 0,20 / 0,30 s; tarde, algo menos) y la calidad en su borde
constexpr int ZONES = 4;
constexpr float ZONE_T[ZONES] = {0.2f, 0.4f, 0.667f, 1.0f};
constexpr float ZONE_Q[ZONES + 1] = {1.0f, 0.85f, 0.65f, 0.45f, 0.3f};
constexpr float BAD_PLACE_Q = 0.7f;        // peor sitio que esto: baja una zona
constexpr float WRONG_SIDE_Q = 0.4f;       // × la calidad si el gesto viene claramente del lado contrario a la pelota
constexpr float SIDE_NEUTRAL = 0.25f;      // m: con la pelota así de centrada vale cualquier lado
constexpr float STEP_IN_SPEED = 5.0f;      // m/s: el paso hacia la pelota mientras espera a que llegue
constexpr float WHIP_TO_HIT = 0.17f;       // s que tarda un golpe de verdad desde que arranca hasta el pico (animación)
// Peloteo que se acelera: cada golpe bueno suma velocidad a la jugada y el siguiente ya sale más fuerte, lo dé quien lo dé
constexpr float RALLY_GAIN[4] = {0.12f, 0.06f, 0.0f, 0.0f};  // morado, verde, amarillo, rojo
constexpr float RALLY_GAIN_SOFT = 0.7f, RALLY_GAIN_STRONG = 1.3f;  // × lo que suma, según la fuerza del golpe
constexpr float RALLY_RED_KEEP = 0.5f;     // un golpe en rojo se queda con esta parte de lo acumulado
constexpr float RALLY_FULL_S = 0.5f;       // fuerza desde la que el golpe lleva toda la velocidad acumulada; más flojo, menos: la amortigua
constexpr float RALLY_MAX = 0.8f;          // tope: +80 %
constexpr float RALLY_CPU[3] = {0.3f, 0.6f, 1.0f};  // × lo que suma la CPU: en Erraza no acelera apenas a quien empieza
constexpr float PLAYER_SPEED = 6.5f;       // m/s corriendo con el stick
constexpr float PLAYER_ACCEL = 14.0f;      // suavizado de la carrera
constexpr float PLAYER_GAP = 0.8f;         // m: los dos pelotaris no se acercan más que esto
// Binaka (2 contra 2): dónde espera cada uno, y a quién le toca la pelota
constexpr float DOUBLES_FRONT_Z = 12.5f;   // m: el de delante (aurrelaria) espera aquí
constexpr float DOUBLES_BACK_Z = 23.0f;    // m: el de atrás (atzelaria)
constexpr float DOUBLES_MID_Z = 18.5f;     // m: un humano más atrás que esto juega "atrás" (su CPU se pone delante)
constexpr float DOUBLES_HUMAN_PREF = 4.0f; // m: ventaja de la persona sobre su CPU al decidir quién va a por la pelota (entre personas, el más cerca)
constexpr float CLAIM_MIN_T = 0.3f;        // s: con Z se pide la pelota si aún se le puede dar dentro de esto o más
// Online
constexpr float ONLINE_SMOOTH = 14.0f;     // 1/s: un golpe ajeno que llega tarde mueve la pelota; el dibujo la alcanza así de rápido
constexpr float ONLINE_POSE_EVERY = 0.05f; // s entre envíos de dónde está cada jugador
constexpr float ONLINE_POSE_AHEAD = 0.25f; // s: lo más que se adivina por dónde sigue uno de otra consola
constexpr float ONLINE_POSE_RATE = 14.0f;  // 1/s: cómo de rápido va a su sitio
constexpr float ONLINE_DROP_LEAD = 0.15f;  // s: el bote del saque se avisa antes de que pase
constexpr float CLAIM_EARLY_T = 0.6f;      // s: pedirla un poco antes de que golpee el rival también vale
// Que la pelota y su caída se vean desde el sofá: tamaños mínimos en píxeles (pantalla de 480 líneas)
constexpr float BALL_MIN_PX = 6.5f;        // radio de la pelota
constexpr float LAND_R = 0.25f;            // m: radio de la marca de bote…
constexpr float LAND_MIN_PX = 10.5f;       // …y su mínimo en pantalla
constexpr float LAND_FILL_T = 1.0f;        // s: la sombra de dentro empieza a crecer esto antes del bote y lo llena justo al botar
constexpr int ARC_STEP = 8;                // × BallPath::DT: separación de los puntos del camino hasta el bote
constexpr int ARC_DOTS = 14;               // puntos como mucho
constexpr float ARC_R = 0.06f;            // m: radio de cada punto…
constexpr float ARC_MIN_PX = 3.4f;         // …y su mínimo en pantalla
constexpr bool SHOW_LANDING = true;        // marca dónde va a botar la pelota (ayuda; se puede quitar en Aukerak)
// --- Intro con música (scenes/intro, tools/make_music.py). Medido en la canción ya recortada ---
constexpr float INTRO_BEAT0 = 0.296f;      // s: entra la guitarra (pulso 0)
constexpr float INTRO_BEAT = 0.4612f;      // s por pulso (130 por minuto)
constexpr float INTRO_DROP_BEAT = 36;      // 4 vueltas de guitarra de 2 compases y 1 compás de redoble: entra la banda
constexpr float INTRO_DROP = INTRO_BEAT0 + INTRO_DROP_BEAT * INTRO_BEAT;
constexpr float MUSIC_VOL = 0.75f;
constexpr float MENU_MUSIC_VOL = 0.45f;    // canciones de los menús: de fondo, por debajo de la intro
constexpr float MENU_MUSIC_FADE = 0.6f;    // s: se apagan al entrar en la partida
// CPU por niveles (0 erraza, 1 normala, 2 zaila: casi nunca falla)
struct BotLevel {
    float timingNoise;  // s de error en el momento del golpe
    float distNoise;    // m de error al colocarse
    float speed;        // × PLAYER_SPEED
    float mistake;      // probabilidad de un golpe muy a destiempo
    float risk;         // 0..1: cuánto busca la pared, el ancho y las dejadas
    float sure;         // probabilidad de que un golpe suyo vaya seguro dentro (el resto, con todo su error)
    float smart;        // probabilidad de elegir la ocasión a la que llega (tras la pared de atrás, en la grada…), no la primera
};
constexpr int NUM_LEVELS = 3;
constexpr BotLevel BOT_LEVELS[NUM_LEVELS] = {
    {0.07f, 0.35f, 0.75f, 0.14f, 0.15f, 0.0f, 0.0f},
    {0.05f, 0.2f, 0.85f, 0.08f, 0.45f, 0.65f, 0.8f},
    {0.012f, 0.05f, 1.0f, 0.0f, 0.8f, 1.0f, 1.0f},
};
constexpr float BOT_MISTAKE_NOISE = 0.13f;
constexpr float BOT_SURE_MARGIN = 0.2f;   // s de sobra con los que quiere llegar la CPU lista
// Cámara isométrica (desde atrás a la derecha, en alto) con zoom según la distancia de la pelota al frontis
constexpr float CAM_DIR_X = 0.3f, CAM_DIR_Y = 0.38f, CAM_DIR_Z = 0.8f;  // del objetivo a la cámara (se normaliza)
constexpr float CAM_FOV = 30.0f;
constexpr float CAM_FOV_MAX = 44.0f;      // para que quepa todo se abre el ángulo antes de alejarse (más perspectiva)
constexpr float CAM_LOOK_UP = 1.6f;       // m por encima del objetivo a los que mira (para ver el frontis)
constexpr float CAM_DIST_NEAR = 7.0f;      // pelota junto al frontis
constexpr float CAM_DIST_FAR = 12.0f;      // pelota al fondo
constexpr float CAM_DIST_MAX = 19.0f;      // tope al abrirse para no perder al pelotari
constexpr float CAM_BALL_WEIGHT = 0.6f;    // el objetivo es la pelota con este peso; el resto, el pelotari que golpea
constexpr float CAM_RATE = 2.6f;           // suavizado
constexpr float CAM_MARGIN = 0.85f;        // fracción de la pantalla en la que tiene que caber el pelotari
constexpr float CAM_HIT_MARGIN = 0.7f;     // y en la que tiene que caber el sitio donde se va a golpear (más margen)
constexpr float CAM_OUT_X = 0.8f;           // m: la cámara no sigue la pelota más allá de esto a la derecha de la raya
constexpr float CAM_HIT_WEIGHT = 0.3f;     // cuánto se acerca el objetivo de la cámara a ese sitio
// Columnas del frontón entre la cámara y la cancha: con la cámara fuera de la fila, invisibles hasta HIDE m y enteras a HIDE + FADE
constexpr float LAMP_HIDE_DIST = 6.0f, LAMP_FADE_DIST = 3.0f;  // m: la farola junto a la cámara (pelota en la grada) taparía media pantalla
constexpr float COLUMN_FADE_IN = 1.2f, COLUMN_HIDE_DIST = 13.0f, COLUMN_FADE_DIST = 6.0f;

// --- Cuerpo de Mii (Wii Sports Resort, game/mii/body) ---
// Unidades del modelo de Resort: hombros a 9.25 sobre los pies, cuello a 9.7
constexpr float MII_BODY_UNIT = 0.0886f;     // m por unidad: hombros a 0.82 m (como el cuerpo anterior)
constexpr float MII_HEAD_UNITS = 3.9f;       // ancho de la cara en unidades del cuerpo (bolos de Resort: como el torso)
constexpr float MII_HEAD_DY = 0.0f;          // barbilla respecto a head_set (unidades)
constexpr float MII_HEAD_DZ = 0.0f;
// Sin proporciones por altura ni complexión: Resort no las lee nunca (main.dol: ninguna instrucción extrae esos campos de
// RFLAdditionalInfo y su GetBodyModelIndex solo mira el tipo de cuerpo y el sexo). Todos los Miis, el mismo cuerpo.
// Manos sueltas (bola de Resort, 1.6 unidades de diámetro, centro en x = 0.6 de su modelo)
constexpr float MII_HAND_SCALE = 1.3f;       // en los bolos de Resort la mano mide ~0.55 del ancho de la cara
constexpr float MII_HAND_CX = 0.6f;
constexpr float MII_SASH_Y = 5.65f;          // altura del gerriko: donde acaba la camiseta (unidades)
constexpr float MII_SASH_UNITS = 1.78f;      // su radio: lo más ancho del torso es 1.69 (unidades)
constexpr float MII_SASH_DEPTH = 1.0f;       // y su fondo respecto al ancho
// Ropa: Resort usa la textura "_aw"/"_ay"/"_awy" (dibujos oscuros) con el color favorito blanco (10), amarillo (2) o
// verde lima (3). Con camisetas que no son el color favorito del Mii (CPU de colores), a partir de esta luminancia
constexpr float MII_SHIRT_LIGHT_LUMA = 0.7f;
// Público (C1): su textura reparte color favorito y "segundo color" (la base); en los bolos de Resort la base es casi
// negra (medida en una captura: 0..20 con la luz)
constexpr int MII_CROWD_BASE_R = 16, MII_CROWD_BASE_G = 16, MII_CROWD_BASE_B = 16;

// --- Luz de los Miis estilo Wii Sports Resort / Wii Party al aire libre (game/mii/light) ---
// Dos lightmaps de EGG (lm0 difusa, lm1 brillos y contraluz). Ambiente y relleno frontal cálido para evitar sombras
// grises en las caras y lograr el aspecto luminoso y soleado de Wii Sports / Wii Party.
constexpr int MII_LM_SIZE = 32;              // lado de las lightmaps (EGG::LightTexture, 32 por defecto)
constexpr int MII_AMBIENT = 100;             // ambiente (0..255). Con 134 la piel clara y la ropa blanca salían quemadas
struct MiiLight {
    int map;           // 0 = lm0, 1 = lm1
    int type;          // 0 dirección de mundo, 1 brillo (medio ángulo con la cámara), 2 fija en la cámara, 4 contraluz
    float x, y, z;     // posición de la luz; alumbra hacia el origen
    int gradient;      // degradado de EGG (0..9) en función de n·L
    float intensity;
    int r, g, b;
};
constexpr MiiLight MII_LIGHTS[] = {
    {0, 0, 15000, 100000, 25000, 1, 0.88f, 255, 252, 244},   // sol principal cálido en media lambert
    {0, 2, 0, 2500, 10000, 1, 0.12f, 245, 250, 255},         // relleno frontal suave de cielo (caras siempre claras)
    {1, 4, 0, 0, 0, 7, 0.45f, 255, 252, 215},                // contraluz solar cálido en el borde de la silueta
    {1, 2, 0, 5000, 8000, 4, 0.08f, 255, 255, 255},          // brillo sutil desde la cámara
    {1, 1, -50000, 100000, -30000, 6, 0.34f, 255, 255, 255}, // reflejo especular superior
    {1, 1, 15000, -15000, 20000, 5, 0.12f, 240, 248, 255},   // rebote celeste inferior
};

// --- Fiesta al ganar (game/party) ---
constexpr float PARTY_BEAT = 2.1f;          // tiempos por segundo (126 por minuto): bailan jugadores y grada
constexpr float PARTY_WIN_GAP = 1.15f;       // m entre los dos ganadores (binaka)
constexpr float PARTY_BACK = 1.5f;          // m: los que pierden, detrás
constexpr float PARTY_FOV = 40.0f;
constexpr float PARTY_CAM_NEAR = 2.4f, PARTY_CAM_FAR = 4.3f;  // m de la cámara a los ganadores: al empezar y al abrirse
constexpr float PARTY_OPEN_T = 2.6f;        // s que tarda en abrirse
constexpr float PARTY_PANEL_SHIFT = 2.45f, PARTY_PANEL_BACK = 1.9f;  // m: hacia dónde se va la cámara para dejar sitio al panel
constexpr float PARTY_PANEL_WAIT = 0.3f;    // s: el panel sale cuando la cámara ya se ha apartado
constexpr float PARTY_TIME = 13.0f;         // s de fiesta antes de los resultados (A los adelanta): la canción llega a lo bueno a los 8
constexpr float PARTY_MUSIC_VOL = 0.75f;    // la canción de la fiesta: más alta que en los menús
constexpr float PARTY_CLAP_EVERY = 4.0f;    // s entre aplausos
constexpr float PARTY_CONFETTI_T = 20.0f;   // s de confeti
constexpr int PARTY_CONFETTI = 70;
constexpr float PARTY_GATHER = 0.42f;       // la grada se arrima al sitio de la fiesta: distancias × esto
constexpr int CROWD_LOOKS = 24;             // espectadores distintos (se repiten; cada uno ocupa un hueco de la caché)

}  // namespace tuning
