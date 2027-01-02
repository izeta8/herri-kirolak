// Pala: el partido en el frontón (frontón provisional). Diseño de habilidad: docs/SPEC.md §6.
//  - Entrenamendua: un pelotari pelotea contra el frontis; cuenta los golpes buenos seguidos.
//  - Lehiaketa: banaka (1 contra 1) o binaka (2 contra 2), 1-4 humanos; los huecos libres los juega la CPU de nivel
//    Erraza/Normala/Zaila. Gana el equipo que llega antes a 10/15/22. Binaka los dos de un equipo pueden dar a la
//    pelota (le toca al equipo, no a uno); la CPU va a por ella solo si es la que está más cerca de donde se va a
//    golpear (teamHitter_) y si no, se queda en su sitio: delante o atrás, al revés que su compañero.
// Controles (los mismos para el mando y la CPU, en Ctl):
//  - stick del Nunchuk (obligatorio): moverse. Hay que colocarse para que la pelota pase a la distancia de la pala.
//  - Z del Nunchuk (binaka): "nirea!", pedir la pelota que le tocaba al compañero (claim).
//    Una guía en el suelo (humanos) marca dónde ponerse y, cerrándose, cuándo
//    golpear (updateGuide / drawGuides).
//  - flechas izquierda/derecha del Wii Remote: mueven la mira por el frontis y la pared izquierda (biparetas); se
//    queda donde se deja. Se ven las miras de todos, también la de la CPU.
//  - latigazo del Wii Remote: golpe en el pico. La fuerza = velocidad; el momento y el sitio = calidad (punto dulce).
//  - flechas abajo / arriba: dejada / largo; se queda puesto, y la misma flecha otra vez vuelve al normal.
//    El golpe tiene que venir del lado de la pelota (derecha o revés). Saque: A para botarla y latigazo tras el bote.
#include <stdio.h>
#include <string.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/telemetry.h"
#include "engine/tuning.h"
#include "engine/ui.h"
#include "game/online.h"
#include "game/palette.h"
#include "game/party.h"
#include "game/text.h"
#include "game/world.h"
#include "games/pala/ball.h"
#include "games/pala/court.h"
#include "games/pala/fronton.h"
#include "games/pala/pala_howto.h"
#include "games/pala/pelotari.h"
#include "scenes/dev.h"
#include "scenes/common.h"
#include "scenes/scenes.h"

using namespace tuning;

namespace {

enum State { ST_INTRO, ST_SERVE, ST_RALLY, ST_POINT, ST_FINISH, ST_RESULTS };
enum ShotType { SHOT_DROP = 0, SHOT_MID = 1, SHOT_LONG = 2 };

const int MAXP = 4;
const float HIST_DT = 0.01f;
const int HIST_N = 32;  // 0.32 s de pelota hacia atrás (golpes tardíos)
const int TRAIL_N = 8;  // estela de la pelota (frames)
const int SWOOSH_N = 9; // estela de la pala (frames)
const float XL = -COURT_W / 2, XR = COURT_W / 2;
const float HOWTO_W = 256;  // ancho de la tarjeta "Nola jo"

// Lo que "aprieta" cada jugador este frame: lo rellena el mando o la CPU
struct Ctl {
    float mx = 0, my = 0;  // stick
    float aimNudge = 0;    // mira: salto de un toque de flecha (u)
    float aimMove = 0;     // mira: velocidad con la flecha mantenida (u/s)
    int type = SHOT_MID;   // tipo de golpe
    bool aDown = false;    // A: sacar
    bool claim = false;    // Z: pedir la pelota (binaka)
    bool whipStart = false, whip = false;
    float strength = 0;
    float peakG = 0;  // pico del latigazo (g)
    float side = 0;  // lado del que viene el golpe (input::Whip::side); 0 = no se sabe
};

// Instante en que la pelota pasa más cerca del pelotari (pasado o futuro)
struct Contact {
    float tau = 0;  // s respecto a ahora (< 0 = ya ha pasado)
    float dist = 0;
    Vec3 at;
    int bnc = 0;
    float sinceB = 1;
};

struct HitInfo {
    float q = 1, tau = 0, dist = 0, strength = 0.5f, aim = 0;
    int type = SHOT_MID;
    bool volley = false, bp = false;
    Vec3 at;  // dónde se le da
    int zone = 0;   // zona del momento (0 morado … 3 rojo); baja si estaba mal puesto o dio por el otro lado
    float ballSide = 0;  // m de la pelota a su derecha (+) o izquierda (−) al darle
    float side = 0;  // de qué lado vino el gesto (Ctl::side)
    bool unsure = false;  // rojo porque no se sabe de qué lado vino el gesto (no por su culpa)
    int wrong = 0;  // el gesto vino del lado contrario: +1 había que darle desde la derecha, −1 desde la izquierda
};

struct FloatLabel {
    char text[32];
    Vec3 pos;
    float t, size;
    Color color;
};

struct Fx {
    Vec3 pos;
    float t = 99, size = 1;
    int kind = 0;  // 0 anillo en el frontis, 1 chispa del golpe
    Color color = 0xFFFFFFFF;
};

// Una ocasión de darle a la pelota. Se calcula una sola vez, cuando el rival golpea, y ya no se mueve
struct Chance {
    Vec3 ball, stand;  // por dónde pasa la pelota y dónde ponerse
    float at = 0;      // cuándo (en ballT_)
    int side = 1;      // +1 de derecha, −1 de revés
};

struct Player {
    int pad = 0;
    int col = 0;  // color (WII_P_COLORS): el del mando; online, el del hueco, igual en todas las pantallas
    bool bot = false;
    // Online: lo lleva otra consola (se dibuja con lo que llega por la red)
    bool remote = false;
    bool released = false;  // se está devolviendo a su consola: no hace nada mientras tanto
    bool robot = false;     // prueba (ONLINE_AUTO): una persona a la que mueve la CPU
    bool posed = false;
    online::Pose net;
    const HitAssist* assist = &ASSIST_CPU;  // cuánto se le perdona al golpear
    bool helped() const { return assist == &ASSIST_HUMAN; }
    const Profile* prof = nullptr;
    Pelotari pel;
    Ctl ctl;
    float aim = 0, aimTarget = 0;  // mira (u, ver tuning AIM_WALL_LEN)
    float aimGlow = 0;             // 1 mientras se mueve la mira (se ve el carril de la pared)
    float aimH = 2.7f, aimHGoal = 2.7f, aimHT = 0;  // altura de la mira: donde pegaría la pelota (updateAimHeight)
    bool showAim = false;          // se dibuja su mira (todos, CPU incluida; no en la demo del título)
    // Guía en el suelo: dónde ponerse y cuándo golpear (humanos; en la escena 18, la CPU que hace de jugador)
    bool guide = false;
    Chance ch[2];          // la primera ocasión y la siguiente (tras la pared de atrás, o bajando del mismo bote)
    int nCh = 0;
    int guideTry = 0;      // a cuál va: 0 o 1. La otra se ve a media opacidad
    bool firstGone = false;  // la primera ya ha pasado
    Vec3 ghostAt, flashAt;   // la otra ocasión; dónde sale el destello del golpe
    float ghostA = 0;
    bool guideOn = false, guideDone = false;  // se ve ahora / ya ha pasado su momento en este golpe
    int guideSide = 0;             // +1 de derecha (la pelota a su +X), −1 de revés, 0 sin decidir
    Vec3 guideAt;                  // dónde ponerse
    float guideT = 0;              // s hasta que la pelota pasa por ahí
    float guideOff = 9;            // s desde que se apagó la diana
    float guideA = 0;              // aparece / desaparece
    float guideFlash = 9;          // s desde el golpe (destello con el color de la zona)
    Color guideCol = UI_WHITE;
    bool guideHere = false;        // está en el sitio
    // golpe que llegó pronto: se resuelve cuando la pelota llega a su lado
    bool pending = false;
    float pendingT = 0;
    HitInfo pendingHit;
    // último golpe (HUD) y estadísticas del partido
    HitInfo last;
    int greats = 0, biparetas = 0;
    float vy = 0;            // saltando los escalones de la grada
    bool onStand = false;    // ya ha subido en este tanto (el público lo celebra una vez)
    float claimT = 0;    // s que sigue valiendo haberla pedido antes de que golpee el rival
    float wrongT = 0;    // s que queda del aviso "dale por el otro lado"
    // estela de la pala
    Vec3 swTip[SWOOSH_N], swMid[SWOOSH_N];
    int swN = 0;
    // CPU
    bool botPlanned = false, botStarted = false, simBack = false;
    bool botDone = false;  // ya ha intentado darle a esta pelota (si falla, no vuelve a probar hasta el siguiente golpe)
    Vec3 botContact, botStand;
    float botContactT = 0, botNoise = 0, botStrength = 0.7f, botWait = 0, botAim = 0;
    int botType = SHOT_MID;
};

// Las reglas: ¿con esto se acaba el tanto? Lo usan el partido y, online, quien mira al futuro (endsWithin)
enum Why : u8 { WHY_NONE, WHY_CHAPA, WHY_HIGH, WHY_OUT, WHY_FALTA, WHY_SHORT, WHY_LONG, WHY_PASA, WHY_TWO, WHY_N };
const char* const WHY_TEXT[WHY_N] = {"", txt::CHAPA, txt::TOO_HIGH, txt::OUT, txt::FALTA, txt::SHORT, txt::LONG, txt::PASA, txt::TWO_BOUNCES};
enum Who { WHO_HITTER, WHO_MUST, WHO_SERVER };  // quién lo pierde: el que golpeó, el que tenía que dar o el que saca
struct Verdict {
    Why why = WHY_NONE;
    Who who = WHO_HITTER;
};
Verdict judge(const BallEvent& e, bool drop, bool serving) {
    switch (e.type) {
        case BE_FRONTIS:
            if (!e.first) break;
            if (e.at.y < CHAPA_H) return {WHY_CHAPA, WHO_HITTER};
            if (e.at.y > TOP_LINE) return {WHY_HIGH, WHO_HITTER};
            if (e.at.x > XR) return {WHY_OUT, WHO_HITTER};
            break;
        case BE_FLOOR:
            if (drop) {
                if (e.bounces >= 2) return {WHY_FALTA, WHO_SERVER};
                break;
            }
            if (e.before) return {WHY_SHORT, WHO_HITTER};
            if (e.bounces == 1) {
                if (e.at.x > XR) return {WHY_OUT, WHO_HITTER};
                if (e.at.z > COURT_LEN) return {WHY_LONG, WHO_HITTER};
                if (serving && e.at.z < FALTA_Z) return {WHY_FALTA, WHO_HITTER};
                if (serving && e.at.z > PASA_Z) return {WHY_PASA, WHO_HITTER};
            } else if (e.bounces >= 2) {
                return {WHY_TWO, WHO_MUST};
            }
            break;
        case BE_BACK:
            // Pared del fondo sin botar antes: larga
            if (!e.before && e.bounces == 0 && !drop) return {WHY_LONG, WHO_HITTER};
            break;
        case BE_WALL:
            // En el canto de la grada sin haber botado dentro: fuera
            if (!e.before && e.bounces == 0 && !drop && e.at.x > XR) return {WHY_OUT, WHO_HITTER};
            break;
    }
    return {};
}

float flat(const Vec3& a, const Vec3& b) { return length(Vec3(a.x - b.x, 0, a.z - b.z)); }  // distancia sin contar la altura
// Altura de la pelota sobre el suelo que pisa quien le da de derecha (en la grada, el de su escalón)
float overFloor(const Vec3& b) { return b.y - court::floorY(b.x - SWEET_DIST, b.z); }

// Punto de la mira en la pared: u en [-1, 1] frontis, u < -1 pared izquierda
Vec3 aimPoint(float u, float y) {
    if (u >= -1.0f) return Vec3(lerpf(XL + 0.25f, XR - 0.35f, (u + 1) * 0.5f), y, 0.03f);
    return Vec3(XL + 0.03f, y, clampv(-1.0f - u, 0.0f, 1.0f) * AIM_WALL_LEN);
}
// Altura de la mira dibujada según el tipo de golpe (orientativa)
float aimHeight(int type) { return type == SHOT_DROP ? 1.5f : type == SHOT_LONG ? 4.4f : 2.7f; }
// Prueba (escena 24): la CPU imita a una persona. Cifras supuestas, no medidas: s de error en el momento (3 tiradas al
// azar), s que llega tarde de media, m de error al ponerse, fuerza y s que echa la pala atrás antes de dar
#ifndef SIM_LATE_S
#define SIM_LATE_S 0.04f
#endif
#ifdef SIM_GOOD  // un jugador bueno: casi siempre morado o verde (para ver cómo se acelera el peloteo)
const float SIM_TIMING = 0.03f, SIM_PLACE = 0.2f;
#else
const float SIM_TIMING = 0.09f, SIM_PLACE = 0.6f;
#endif
const float SIM_LATE = SIM_LATE_S, SIM_STRENGTH = 0.8f, SIM_BACK_T = 0.3f;  // (SIM_LATE_S >= 0,1: sin amago, para probar golpes tardíos)
#ifndef SIM_FAST_N
#define SIM_FAST_N 8
#endif
const int SIM_FAST = SIM_FAST_N;  // pasos por frame
#ifndef SIM_ASSIST
#define SIM_ASSIST 1  // 0 = como juega la CPU, sin ayudas
#endif
#ifndef SIM_SERVES
#define SIM_SERVES 0  // 1 = solo saca, sin devolver (para contar saques malos)
#endif
bool simHuman() { return dev::scene() == 24; }
#ifdef BOT_STATS
// Prueba (escena 11): BOT_STATS pasos por frame. El primero no falla y tira la mitad de las veces pegado a la pared; el otro cambia de
// nivel en cada tanto y se cuenta cuánto falla en cada uno
struct BotStats {
    int hits[2], out[2], balls[2], miss[2], reach[2];  // [1] = pegados a la pared izquierda. miss = llega y no le da; reach = no llega
};
BotStats s_bots[NUM_LEVELS];
bool s_nearHit = false, s_nearLand = false, s_swung = false;
#endif

// Zonas del momento, de dentro afuera (ZONE_T): morado excelente, verde, amarillo y rojo
const Color ZONE_COL[ZONES] = {rgba(0x9C, 0x3C, 0xF0), rgba(0x2C, 0xD0, 0x48), rgba(0xFF, 0xD0, 0x18), rgba(0xF0, 0x30, 0x30)};
float zoneQuality(float k) {
    float from = 0;
    for (int z = 0; z < ZONES; z++) {
        if (k <= ZONE_T[z]) return lerpf(ZONE_Q[z], ZONE_Q[z + 1], (k - from) / (ZONE_T[z] - from));
        from = ZONE_T[z];
    }
    return ZONE_Q[ZONES];
}

class PalaScene : public Scene {
public:
    explicit PalaScene(const MatchConfig& cfg) : cfg_(cfg) {
        fronton_.build();
        doubles_ = !cfg_.training && cfg_.doubles;
        n_ = cfg_.training ? 1 : doubles_ ? 4 : 2;
        target_ = palaPoints(cfg_.rounds);
        if (dev::scene() == 15 || dev::scene() == 19) target_ = 2;  // prueba: partido corto para ver el final
#ifdef BOT_STATS
        target_ = 30000;
#endif
        if (cfg_.demo) target_ = 1000;  // de fondo en el título: no acaba nunca
        level_ = BOT_LEVELS[clampv(cfg_.level, 0, NUM_LEVELS - 1)];
        // Huecos: banaka 0 contra 1; binaka 0-1 contra 2-3 (el primero de cada equipo, delante). Cada humano en el
        // que eligió en Posizioak; la CPU en los libres (teamSlots)
        int order[MAXP] = {0, 1, 2, 3};
        if (!cfg_.training) teamSlots(cfg_, order);
        for (int i = 0; i < n_; i++) {
            Player& p = pl_[i];
            int k = order[i];
            p.pad = p.col = k;
            p.bot = !isHuman(cfg_, k);
            p.prof = &save::data().profiles[cfg_.profile[k] % MAX_PROFILES];
            p.assist = p.bot ? &ASSIST_CPU : &ASSIST_HUMAN;
            if (simHuman()) p.assist = SIM_ASSIST ? &ASSIST_HUMAN : &ASSIST_CPU;
            p.showAim = !cfg_.demo;
            p.guide = !p.bot;
            // Cada uno empieza con la mira hacia el centro del frontis, un poco separadas para que no se tapen
            p.aim = p.aimTarget = doubles_ ? ((i % 2) ? -AIM_STEP : AIM_STEP) : 0.0f;
            if ((dev::scene() == 18 || simHuman()) && i == 0) p.guide = true, p.assist = &ASSIST_HUMAN;  // prueba: la CPU juega como el jugador 1 (se ve su guía)
            p.pel.setup(Appearance::from(*p.prof));
        }
        if (cfg_.online) netBegin();
        server_ = 0;
        resetPositions();
        // El tutorial sale solo la primera vez (luego, en la pausa: "Nola jokatu")
        showHowTo_ = cfg_.training && !pl_[0].bot && !cfg_.demo && !save::data().settings.seenHowTo[1];
#ifdef DEMO_SERVE
        showHowTo_ = false;
#endif
        if (showHowTo_) howTo_.start();
        if (cfg_.demo) state_ = ST_SERVE;
        camTarget_ = Vec3(0, 1, 16);
        camDist_ = 34;
        if (cfg_.toVictory) {
            teamScore_[0] = target_;
            teamScore_[1] = target_ - 3;
            startVictory();
        }
    }

    void update(float dt) override {
#ifdef BOT_STATS
        for (int k = 0; k < BOT_STATS; k++) tick(dt);
        return;
#endif
#ifdef ONLINE_SLEEP  // prueba: la segunda consola abre HOME 22 s a mitad de partido (la escena no recibe frames)
        napT_ += dt;
        if (net_ && info_.me == 2 && napT_ > 10 && napT_ < 32) return;
#endif
        for (int k = simHuman() ? SIM_FAST : 1; k > 0; k--) tick(dt);
    }
    void tick(float dt);
    // Al ganar suena una de las canciones, al azar (y sigue si se vuelve al menú)
    bool menuMusic() const override { return victory_.active(); }
    float musicVolume() const override { return victory_.active() ? PARTY_MUSIC_VOL : MENU_MUSIC_VOL; }
    void draw() override;
    const BotLevel& levelOf(int i) const {
#ifdef BOT_STATS
        if (i == 0) return BOT_LEVELS[NUM_LEVELS - 1];
#endif
        return level_;
    }

private:
    int padFor(const Player& p) const { return input::pad(p.pad).connected ? p.pad : 0; }
    // Equipos: banaka cada uno es un equipo; binaka los huecos 0-1 y 2-3. En el entrenamiento, uno solo
    int team(int i) const { return cfg_.training ? 0 : doubles_ ? i / 2 : i; }
    int teamSize() const { return doubles_ ? 2 : 1; }
    int member(int t, int k) const { return doubles_ ? t * 2 + k : t; }
    int otherTeam(int t) const { return cfg_.training ? t : 1 - t; }
    bool matchOver() const { return !cfg_.training && (teamScore_[0] >= target_ || teamScore_[1] >= target_); }
    int leader() const { return teamScore_[0] >= teamScore_[1] ? 0 : 1; }
    void teamName(int t, char* buf, int len) const;
    int pickHitter(int t) const;
    bool canClaim(int i) const;
    bool claimable(int i) const;  // lo mismo, también para el jugador de otra consola
    void claim(int i);
    Vec3 rolePos(int i) const;
    bool isFront(int i) const;
    bool needsNunchuk() const;
    int missing() const;  // Wii Remote de un humano que no está (1..4), 0 si están todos
    void resetPositions();
    void startDrop(int i, const Vec3* at = nullptr);
    void readHuman(int i, float dt);
    void updatePlayer(int i, float dt);
    void climb(Player& p, float dt);
    void updateBot(int i, float dt);
    void tryHit(int i);
    int plannedContact() const;
    int secondContact(const Player& p, int first) const;
    int sureContact(const Player& p, float speed) const;
    void planGuide(int i);
    void pickChance(Player& p);
    bool hitSpot(int i, Vec3& ball) const;
    float lateBy(const Player& p, const Vec3& ball, float left) const;
    void updateGuide(int i, float dt);
    void updateAimHeight(int i, float dt);
    float shotSpeed(int type, float strength, float q, bool quick, bool serve) const;
    // Saque: carrerilla, bote y golpe. Cuánto falta para el momento bueno (lo más alto del bote)
    bool servingNow(int i) const { return server_ == i && serveT_ >= 0 && (state_ == ST_SERVE || ball_.drop); }
    float serveLeft() const { return SERVE_RUN_T + SERVE_HIT_T - serveT_; }
    static float shotDepth(int type, float strength, bool serve);
    void doHit(int i, const HitInfo& h);
    online::Event makeShot(int i, const HitInfo& h, Vec3 P);
    void launch(const online::Event& e);
    void noteHit(int i, const HitInfo& h, int guideTry);
    bool shotValid(const Vec3& P, const Vec3& v, Vec3* land = nullptr) const;
    Vec3 inShot(const Vec3& P, float& u, float vh, float depth, bool serve, int* tries = nullptr) const;
    Vec3 solveShot(const Vec3& P, const Vec3& A, float vh, float depth, bool anySide = false) const;
    Vec3 safeShot(const Vec3& P, float& u, float vh, float depth) const;
    Vec3 wildShot(const Vec3& P, float u) const;
    void onBallEvent(const BallEvent& e);
    void endPoint(int loserTeam, const char* why, const Vec3& at);
    void finishPoint(int loserTeam, const char* why, const Vec3& at);
    void checkRecords();
    void simWatch();
    void addLabel(const char* t, const Vec3& pos, Color c, float size = 1);
    void addFx(int kind, const Vec3& pos, Color c, float size);
    void enterResults();
    void startVictory();
    void updateCamera(float dt);
    bool inView(const Vec3& eye, const Vec3& q, float margin = CAM_MARGIN) const;
    void drawEffects2D();
    void drawGuides();
    void drawLanding();
    // Radio en metros para que en pantalla no baje de tantos píxeles, esté donde esté la cámara
    float atLeastPx(const Vec3& at, float r, float px) const {
        return fmaxf(r, px * length(at - camEyeDraw_) * tanf(camFovDraw_ * PI / 360.0f) / 240.0f);
    }
    void drawHud();
    void drawResults();
    void drawPause();
    bool closest(int i, Contact& c, float early, float late) const;
    bool closest(int i, Contact& c) const {
        const HitAssist& as = *pl_[i].assist;
        return closest(i, c, as.early * as.soft, as.late * as.soft);
    }

    MatchConfig cfg_;
    BotLevel level_;
    Fronton fronton_;
    int n_ = 1, target_ = 15;
    bool doubles_ = false;
#ifdef DEMO_VIDEO
    bool demoStand_ = false;  // la que viene hay que ir a buscarla a la grada
#endif
    Player pl_[MAXP];
    int teamScore_[2] = {0, 0};
    int nextServer_[2] = {1, 0};  // binaka: quién del equipo saca la próxima vez que el equipo recupere el saque
    Ball ball_;
    float ballT_ = 0;   // reloj de la pelota: solo corre cuando ella se mueve (ni en pausa ni en el parón del golpe)
    float heat_ = 0;    // velocidad acumulada en el peloteo (0 … RALLY_MAX)
    BallPath path_;
    Vec3 hist_[HIST_N];
    bool histOk_[HIST_N];
    unsigned char histBnc_[HIST_N];
    float histSince_[HIST_N];
    int histHead_ = 0;
    float histAcc_ = 0, sinceBounce_ = 1;
    Vec3 trail_[TRAIL_N];
    int trailN_ = 0;
    State state_ = ST_INTRO;
    float stateT_ = 0, time_ = 0;
    bool rally_ = false;    // la jugada está viva (se aplican las reglas)
    bool serving_ = false;  // la pelota en vuelo es un saque (tiene que botar entre falta y pasa)
    // hitter_: el último que golpeó; mustTeam_: el equipo que tiene que dar; teamHitter_: quién de ese equipo va a por
    // ella (la CPU solo va si es ella); lastWinner_: equipo que ganó el último tanto
    bool served_ = false;  // ya ha sacado una persona en esta partida (las instrucciones, solo la primera vez)
    float serveT_ = -1;   // s desde que pulsó A para sacar (< 0, aún no)
    Vec3 serveAt_;        // dónde estará al darle
    int server_ = 0, hitter_ = 0, mustTeam_ = 0, teamHitter_ = 0, lastWinner_ = -1;
    int rallyHits_ = 0, streak_ = 0, best_ = 0, longestRally_ = 0;
    FloatLabel labels_[8];
    int numLabels_ = 0;
    Fx fx_[12];
    float shake_ = 0, hitstop_ = 0, waitNunchuk_ = 0;
    Vec3 camTarget_, camEyeDraw_, camTargetDraw_;
    float camFovDraw_ = CAM_FOV;
    float camDist_ = 12;
    mutable float camDistTry_ = 12, camFovTry_ = CAM_FOV;
    float camFov_ = CAM_FOV;
    struct { int balls = 0, hits = 0, great = 0, serves = 0, badServes = 0, guided = 0, lateHits = 0, redServes = 0, badRally = 0, badIn = 0; bool lastIn = false; float err = 0, offMax = 0, dropMin = 99, landMin = 99, landMax = 0;
             // Lo que se mueve la diana sin que nadie haya golpeado, y lo que tarda en llegar la pelota según el peloteo
             int jumps = 0, tryN = 0, plans = 0, plans2 = 0, stands = 0, standHits = 0, ghostF = 0, ghostSeen = 0; float gap = 0, heatMax = 0;
             int  markMoves = 0; float jumpMax = 0, markMax = 0; Vec3 at, mark; bool on = false, markOn = false;
             float fly[3] = {0, 0, 0}; int flyN[3] = {0, 0, 0}; } sim_;
    bool paused_ = false;
    ui::ListMenu pauseMenu_, resultsMenu_;
    ui::Confirm sure_;
    float resultsT_ = 0;
    Victory victory_;
    bool showHowTo_ = false;
    PalaHowTo howTo_;
    float shotU_ = 0;  // adónde salió el último golpe de makeShot (para la nota de telemetría)

    // --- Online (pala_net.inc): el turno es de una sola consola; las demás aplican sus jugadas
    void netBegin();
    void netReset();
    void netOwners();
    bool netTick(float& dt, u32 down);
    void netInbox();
    void netAdvance();
    void netRun(u32 limit);
    void netDoomed(const online::Event& e);
    void netResume();
    void netApply(const online::Event& e);
    void netQueue(const online::Event& e);
    void netPut(online::Event& e);
    void netServe(int i);
    void netDrop(int i);
    bool netHit(int i, const HitInfo& h);
    void netEnd(int loserTeam, Why why, const Vec3& at);
    void netPoint(int loserTeam, Why why, const Vec3& at, u32 tick);
    void askClaim(int i, bool early = false);
    void grantClaim(int i);
    void takeClaim(int i);
    void followNet(int i, float dt);
    void sendPoses(float dt);
    void drawNet();
    bool myTurn(int i) const { return !pl_[i].remote && !pl_[i].released && token_ == i; }
    void swing(int i, int side, float height, float contactIn, float strength, bool restart = false);
    Vec3 seenBall() const { return ball_.pos + ballOff_; }

    bool net_ = false;
    online::MatchInfo info_;
    u32 tick_ = 0, ballTick_ = 0, stateTick_ = 0, serveTick_ = 0, resetTick_ = 0;
    double lastNow_ = 0;
    u16 chain_ = 0;      // última jugada (mía o recibida)
    int token_ = 0;      // de quién es el turno
    u16 ballN_ = 0;      // jugada que lanzó la pelota que se ve
    u8 ballRev_ = 0;
    static constexpr int WAIT_N = 12;
    online::Event wait_[WAIT_N];  // jugadas con su instante aún por llegar
    int nWait_ = 0;
    bool dropSent_ = false;
    struct { bool on = false; int loser = 0; Why why = WHY_NONE; Vec3 at; u32 tick = 0; } limbo_;  // parece que ha acabado, pero no lo decido yo
    Vec3 ballOff_;       // lo que le falta al dibujo para llegar a la pelota de verdad (golpe que llegó tarde)
    Vec3 keepPos_[MAXP];
    bool syncing_ = true, fresh_ = true;  // rehaciendo el partido con las jugadas que manda el servidor
    u16 hitN_ = 0;       // el último golpe decidido aquí
    u8 hitRev_ = 0;
    int hitBy_ = 0, hitTry_ = 0, waitShown_ = 0;
    HitInfo hitInfo_;
    bool jumped_ = false;
    bool giving_[MAXP] = {false, false, false, false};
    float poseT_ = 0;
#ifdef ONLINE_AUTO
    int digestF_ = 0;
#endif
#ifdef ONLINE_SLEEP
    float napT_ = 0;
#endif
};

int PalaScene::missing() const {
#if defined(ALL_HUMAN) || defined(ONLINE_AUTO)
    return 0;  // prueba en Dolphin: jugadores humanos sin mando
#endif
    // Por mando (el jugador k juega con el mando k, esté en el hueco que esté)
    bool human[MAXP] = {false, false, false, false};
    for (int i = 0; i < n_; i++)
        if (!pl_[i].bot && !pl_[i].remote) human[pl_[i].pad % MAXP] = true;
    return missingRemote(human, MAXP);
}

void PalaScene::teamName(int t, char* buf, int len) const {
    if (teamSize() == 1) snprintf(buf, len, "%s", pl_[member(t, 0)].prof->name);
    else snprintf(buf, len, txt::PAIR, pl_[member(t, 0)].prof->name, pl_[member(t, 1)].prof->name);
}

// Binaka: ¿juega delante? Con un compañero humano, la CPU se pone al revés que él; dos CPU: el primero delante
bool PalaScene::isFront(int i) const {
    int t = team(i), k = i - member(t, 0), mate = member(t, 1 - k);
    if (!pl_[mate].bot && pl_[i].bot) return pl_[mate].pel.pos.z > DOUBLES_MID_Z;
    return k == 0;
}

// Binaka: donde espera la CPU que no va a por la pelota
Vec3 PalaScene::rolePos(int i) const { return isFront(i) ? Vec3(-1.2f, 0, DOUBLES_FRONT_Z) : Vec3(1.6f, 0, DOUBLES_BACK_Z); }

// Quién del equipo t va a por la pelota: el más cerca de donde se le va a dar (tras el bote, a media altura); los
// humanos tienen preferencia (DOUBLES_HUMAN_PREF), que para eso juegan
int PalaScene::pickHitter(int t) const {
    if (teamSize() == 1) return member(t, 0);
    Vec3 at = ball_.pos;
    bool found = false;
    for (int k = 0; k < path_.n && !found; k++) {
        if (!path_.ok[k] || path_.p[k].z > COURT_LEN - 0.3f || path_.p[k].z < 3.0f) continue;
        float y = overFloor(path_.p[k]);
        if ((ball_.drop || path_.bnc[k] >= 1) && y > 0.5f && y < 1.35f) {
            at = path_.p[k];
            found = true;
        }
    }
    if (!found && path_.landing >= 0) at = path_.p[path_.landing] + Vec3(0, 0, 1.5f);
    int best = member(t, 0);
    float bestD = 1e9f;
    for (int k = 0; k < 2; k++) {
        int m = member(t, k);
        float d = length(Vec3(at.x - pl_[m].pel.pos.x, 0, at.z - pl_[m].pel.pos.z)) - (pl_[m].bot ? 0 : DOUBLES_HUMAN_PREF);
        if (pl_[m].claimT > 0) d -= 100;  // la ha pedido
#ifdef DEMO_VIDEO
        if (t == 0) d -= demoStand_ ? (m == 0 ? 50 : 0) : rallyHits_ % 4 == 2 && m != 0 ? 50 : 0;
#endif
#ifdef DEMO_CLAIM
        if (m != 0) d -= 50;  // prueba: siempre le toca al compañero del mando 1
#endif
        if (d < bestD) {
            bestD = d;
            best = m;
        }
    }
    return best;
}

// Binaka: ¿puede pedir i la pelota que le toca a su compañero? No si el otro ya le está dando, si se va fuera o si no queda tiempo
bool PalaScene::canClaim(int i) const { return !(net_ && pl_[i].remote) && claimable(i); }
bool PalaScene::claimable(int i) const {
    if (!doubles_ || pl_[i].bot || state_ != ST_RALLY || !rally_ || !ball_.live || ball_.drop || mustTeam_ != team(i) || teamHitter_ == i) return false;
    const Player& mate = pl_[teamHitter_];
    if (mate.pending || mate.pel.beforeContact()) return false;
    if (path_.landing >= 0 && path_.land.x > XR) return false;
    for (int k = path_.n - 1; k >= 0 && (k + 1) * BallPath::DT >= CLAIM_MIN_T; k--)
        if (path_.ok[k]) return true;
    return false;
}

// "Nirea!": la pelota pasa a ser suya; la diana del compañero se apaga y sale la de quien la pide
void PalaScene::claim(int i) {
    if (!canClaim(i)) {
        if (doubles_ && rally_ && mustTeam_ != team(i)) {  // aún no ha golpeado el rival: se le guarda
            pl_[i].claimT = CLAIM_EARLY_T;
            if (net_) askClaim(i, true);
        }
        return;
    }
    if (net_) {
        if (pl_[teamHitter_].remote) askClaim(i);  // la tiene otra consola: que la suelte ella
        else grantClaim(i);
        return;
    }
    Player& p = pl_[i];
    Player& mate = pl_[teamHitter_];
    path_.predict(ball_, 4.5f, sinceBounce_);
    p.nCh = p.guideTry = 0;
    p.firstGone = p.guideDone = false;
    planGuide(i);
    if (p.nCh == 0 || p.ch[p.nCh - 1].at - ballT_ < CLAIM_MIN_T) {
        p.nCh = 0;
        return;
    }
    mate.nCh = mate.guideTry = 0;
    mate.firstGone = mate.guideDone = false;
    mate.botPlanned = mate.botStarted = mate.botDone = false;
    teamHitter_ = i;
    addLabel(txt::MINE, p.pel.pos + Vec3(0, 2.7f, 0), WII_P_COLORS[p.col]);
    audio::play(SFX_MOVE, 0.6f, 1.5f);
    telemetry::note("pala nirea");
}

bool PalaScene::needsNunchuk() const {
#if defined(ALL_HUMAN) || defined(ONLINE_AUTO)
    return false;
#endif
    for (int i = 0; i < n_; i++)
        if (!pl_[i].bot && !pl_[i].remote && !input::pad(padFor(pl_[i])).nunchuk) return true;
    return false;
}

void PalaScene::resetPositions() {
    for (int i = 0; i < n_; i++) {
        Player& p = pl_[i];
        bool srv = i == server_;
        p.pel.pos = srv ? Vec3(-0.6f, 0, SERVE_Z) : Vec3(2.4f, 0, RECEIVE_Z);
        if (doubles_ && !srv) {
            // Binaka: el compañero del que saca, detrás de él; los que restan, uno delante y otro atrás
            if (team(i) == team(server_)) p.pel.pos = Vec3(2.8f, 0, PASA_Z + 1.0f);
            else p.pel.pos = i == member(team(i), 0) ? Vec3(-3.0f, 0, RECEIVE_Z - 4.0f) : Vec3(2.2f, 0, RECEIVE_Z - 0.5f);
        }
        p.pel.vel = Vec3();
        p.pel.setMood(Pelotari::MOOD_NONE);
        p.pending = false;
        p.vy = 0;
        p.onStand = false;
        p.claimT = 0;
        p.nCh = 0;
        p.botPlanned = p.botStarted = p.botDone = false;
        p.botWait = frand(0.9f, 1.5f);
    }
    ball_.live = false;
    rally_ = false;
    serving_ = false;
    serveT_ = -1;
    rallyHits_ = 0;
    heat_ = 0;
    trailN_ = 0;
    hitter_ = teamHitter_ = server_;
    mustTeam_ = team(server_);
}

void PalaScene::addLabel(const char* t, const Vec3& pos, Color c, float size) {
    if (numLabels_ == 8) {
        memmove(labels_, labels_ + 1, sizeof(FloatLabel) * 7);
        numLabels_--;
    }
    FloatLabel& l = labels_[numLabels_++];
    strncpy(l.text, t, sizeof(l.text) - 1);
    l.text[sizeof(l.text) - 1] = 0;
    l.pos = pos;
    l.t = 0;
    l.size = size;
    l.color = c;
}

void PalaScene::addFx(int kind, const Vec3& pos, Color c, float size) {
    int k = 0;
    for (int i = 1; i < 12; i++)
        if (fx_[i].t > fx_[k].t) k = i;
    fx_[k] = Fx{pos, 0, size, kind, c};
}

// Saque: el pelotari suelta la pelota a su derecha; tiene que darle tras el primer bote
void PalaScene::startDrop(int i, const Vec3* at) {
    Player& p = pl_[i];
    p.pel.dropBall();
    ball_ = Ball();
    ball_.live = true;
    ball_.drop = true;
    ball_.pos = at ? *at : p.pel.dropPoint();
    ball_.vel = Vec3(0, DROP_VY, -SERVE_BALL_VZ);
    rally_ = true;
    serving_ = false;
    hitter_ = teamHitter_ = i;
    mustTeam_ = team(i);
    state_ = ST_RALLY;
    stateT_ = 0;
    sinceBounce_ = 1;
    for (int k = 0; k < n_; k++) pl_[k].botPlanned = pl_[k].botDone = pl_[k].guideDone = false;
}

bool PalaScene::closest(int i, Contact& c, float early, float late) const {
    const Vec3& me = pl_[i].pel.pos;
    const float feet = court::floorY(me.x, me.z);
    float best = 1e9f;
    bool found = false;
    auto consider = [&](const Vec3& b, float t, int bnc, float since) {
        if (b.y - feet < REACH_Y_MIN || b.y - feet > REACH_Y_MAX) return;
        float d = length(Vec3(b.x - me.x, 0, b.z - me.z));
        if (d < best) {
            best = d;
            c.tau = t;
            c.dist = d;
            c.at = b;
            c.bnc = bnc;
            c.sinceB = since;
            found = true;
        }
    };
    // Lo que ya ha pasado (golpe tarde)…
    for (int k = 1; k < HIST_N && k * HIST_DT <= late; k++) {
        int idx = (histHead_ - k + HIST_N) % HIST_N;
        if (histOk_[idx]) consider(hist_[idx], -k * HIST_DT, histBnc_[idx], histSince_[idx]);
    }
    // …lo de ahora y lo que viene (golpe pronto)
    if (ball_.hittable()) consider(ball_.pos, 0, ball_.bounces, sinceBounce_);
    for (int k = 0; k < path_.n && (k + 1) * BallPath::DT <= early; k++)
        if (path_.ok[k]) consider(path_.p[k], (k + 1) * BallPath::DT, path_.bnc[k], path_.sinceB[k]);
    return found;
}

// Latigazo: ¿le da? ¿con qué calidad? (punto dulce de tiempo, sitio y altura)
void PalaScene::tryHit(int i) {
    Player& p = pl_[i];
    const Ctl& c = p.ctl;
    int side = ball_.live && ball_.pos.x < p.pel.pos.x ? -1 : 1;
    float h = ball_.live ? ball_.pos.y : 1.0f;
    if (servingNow(i) && !ball_.drop) return;  // aún en la carrerilla
    const HitAssist& as = *p.assist;
    // Con un golpe ya en camino, otro mejor lo sustituye: así echar la mano atrás no gasta el golpe
    if (!rally_ || mustTeam_ != team(i) || (p.pending && !p.helped()) || (net_ && !myTurn(i) && !p.pending)) {
        swing(i, side, h, 0.05f, c.strength);  // golpe al aire
        return;
    }
    // Recién golpeada: el final del gesto puede dar otro pico, y no es un golpe nuevo
    if (p.helped() && hitter_ == i && ball_.needFrontis) return;
    Contact ct;
    bool found = closest(i, ct);
    // Saque: la pelota va con él, así que el momento es lo más alto del bote (el de la guía)
    if (ball_.drop && serveT_ >= 0) {
        ct.tau = serveLeft();
        if (ct.tau > as.early) found = false;
    }
    bool volley = found && !ball_.drop && ct.bnc == 0;
    bool bp = found && !ball_.drop && ct.bnc == 1 && ct.sinceB < BOTE_PRONTO_T;
    float win = lerpf(as.soft, as.strong, c.strength) * (volley || bp ? as.volley : 1.0f);
    // Las personas, solo desde dentro de la diana (cualquier color vale; fuera, imposible). Con un golpe ya en camino no se
    // vuelve a mirar: la diana se apaga al darle
    const float off = length(Vec3(p.guideAt.x - p.pel.pos.x, 0, p.guideAt.z - p.pel.pos.z));
    const bool outside = p.guide && !ball_.drop && !p.pending && (p.guideOff > 0.1f || off > GUIDE_R);
    float hitWin = (ct.tau > 0 ? as.early : as.late) * win, sweetT = as.sweetT * win;
    if (!found || outside || fabsf(ct.tau) > hitWin || ct.dist > as.reach) {
        if (p.pending) return;
        swing(i, side, h, 0.05f, c.strength);
        audio::play(SFX_WHOOSH, 0.5f, frand(1.0f, 1.2f));
        if (ball_.live && length(ball_.pos - p.pel.pos) < 4.0f) {
            // Qué ha fallado: el sitio, o el momento (la pelota aún viene o ya ha pasado)
            const bool coming = ball_.drop || ball_.needFrontis || ball_.vel.z * (p.pel.pos.z - ball_.pos.z) > 0;
            const char* why = !p.helped() ? txt::MISS : found && fabsf(ct.tau) <= hitWin ? txt::TOO_FAR : coming ? txt::TOO_EARLY : txt::TOO_LATE;
            addLabel(why, p.pel.pos + Vec3(0, 2.7f, 0), rgba(0xD0, 0xD0, 0xD0));
        }
        return;
    }
    float at = fabsf(ct.tau);
    float qt = as.zones ? zoneQuality(at / hitWin) : at <= sweetT ? 1.0f : clampv(1.0f - (at - sweetT) / (hitWin - sweetT), 0.0f, 1.0f);
    float dd = fabsf(ct.dist - SWEET_DIST), tol = as.distTol * win;
    float qd = dd <= tol ? 1.0f : lerpf(1.0f, SWEET_DIST_MIN_Q, clampv((dd - tol) / SWEET_DIST_FALL, 0.0f, 1.0f));
    float y = ct.at.y - court::floorY(p.pel.pos.x, p.pel.pos.z);
    float qh = (y >= SWEET_Y_LO || bp) && y <= SWEET_Y_HI ? 1.0f
             : y < SWEET_Y_LO ? lerpf(0.45f, 1.0f, clampv((y - REACH_Y_MIN) / (SWEET_Y_LO - REACH_Y_MIN), 0.0f, 1.0f))
                              : lerpf(1.0f, 0.5f, clampv((y - SWEET_Y_HI) / (REACH_Y_MAX - SWEET_Y_HI), 0.0f, 1.0f));
    if (simHuman() && !ball_.drop && !p.pending) sim_.offMax = fmaxf(sim_.offMax, off);
    HitInfo hit;
    hit.q = qt * qd * qh;
    hit.tau = ct.tau;
    while (hit.zone < ZONES - 1 && at / hitWin > ZONE_T[hit.zone]) hit.zone++;
    if (qd * qh < BAD_PLACE_Q) hit.zone = clampv(hit.zone + 1, 0, ZONES - 1);
    hit.dist = ct.dist;
    hit.strength = c.strength;
    hit.side = c.side;
    hit.aim = p.aim;
    hit.type = c.type;
    hit.volley = volley;
    hit.bp = bp;
    hit.at = ct.at;
    // El gesto tiene que venir del lado de la pelota, como de verdad (derecha o revés)
    const float dx = ct.at.x - p.pel.pos.x;
    hit.ballSide = dx;
    if (WHIP_SIDE_COUNTS && !p.bot && !ball_.drop && fabsf(dx) > SIDE_NEUTRAL && c.side * dx < fabsf(dx)) {
        if (c.side * dx <= -fabsf(dx) && c.peakG >= WHIP_SIDE_CLEAR_G) {
            // Claramente por el otro lado: como de verdad, no le da a la pelota. La flecha roja enseña el lado bueno
            if (p.pending) return;
            p.last.wrong = dx > 0 ? 1 : -1;
            p.wrongT = 1.0f;
            swing(i, dx > 0 ? -1 : 1, h, 0.05f, c.strength);
            audio::play(SFX_WHOOSH, 0.5f, frand(1.0f, 1.2f));
            telemetry::note(dx > 0 ? "pala lado malo: era de derecha" : "pala lado malo: era de reves");
            return;
        }
        // Dudoso o muy flojo: le da, pero en rojo
        hit.q *= WRONG_SIDE_Q;
        hit.unsure = hit.zone < ZONES - 1;
        hit.zone = ZONES - 1;
    }
    if (p.pending && hit.q < p.pendingHit.q) return;
    side = ct.at.x < p.pel.pos.x ? -1 : 1;
    swing(i, side, ct.at.y, fmaxf(ct.tau, 0.02f), c.strength, p.helped() && ct.tau > 0.06f);
    p.guideDone = true;
    if (ct.tau > 0.02f) {
        p.pending = true;
        p.pendingT = ct.tau;
        p.pendingHit = hit;
        if (net_ && !netHit(i, hit)) p.pending = false;
    } else if (net_) {
        netHit(i, hit);
    } else {
        doHit(i, hit);
    }
}

// Dónde se le da a la pelota "normalmente": tras el bote, a media altura (lo mismo que elige la CPU sin riesgo). Índice
// de path_ o −1
int PalaScene::plannedContact() const {
    if (ball_.drop) {  // saque: en lo más alto del bote
        int top = -1;
        for (int k = 0; k < path_.n; k++)
            if (path_.ok[k] && path_.bnc[k] == 1 && (top < 0 || path_.p[k].y > path_.p[top].y)) top = k;
        return top;
    }
    for (int k = 0; k < path_.n; k++) {
        if (!path_.ok[k] || path_.bnc[k] < 1 || path_.p[k].z > COURT_LEN - 0.3f || path_.p[k].x > XR + HIT_OUT_X) continue;
        float y = overFloor(path_.p[k]);
        if (y > 0.5f && y < 1.35f && (ball_.drop || path_.p[k].z > 3.0f)) return k;
    }
    for (int k = 0; k < path_.n; k++)
        if (path_.ok[k] && path_.bnc[k] >= 1 && overFloor(path_.p[k]) > 0.4f && overFloor(path_.p[k]) < 1.9f) return k;
    // Bota muy bajo (una dejada buena): lo más alto que llegue
    int top = -1;
    for (int k = 0; k < path_.n; k++)
        if (path_.ok[k] && path_.bnc[k] >= 1 && path_.p[k].y > (top < 0 ? REACH_Y_MIN : path_.p[top].y)) top = k;
    return top;
}

// La segunda ocasión legal: la pelota ya ha botado una vez y vuelve a pasar a buena altura (tras la pared de atrás, o bajando
// del mismo bote), con tiempo para rehacerse después de la primera. De cada paso, el punto más cómodo; de todos, el primero
// al que llega el jugador o, si no llega a ninguno, el que menos se le escapa. −1 si no hay
int PalaScene::secondContact(const Player& p, int first) const {
    int best = -1, cur = -1;
    float bestLate = 1e9f;
    for (int k = first + (int)((p.assist->late + GUIDE_AGAIN_T) / BallPath::DT); k <= path_.n; k++) {
        bool good = false;
        if (k < path_.n) {
            const Vec3& b = path_.p[k];
            good = path_.ok[k] && path_.bnc[k] == 1 && overFloor(b) > SWEET_Y_LO && overFloor(b) < 1.35f && b.x <= XR + HIT_OUT_X && b.z >= 3.0f && b.z <= COURT_LEN + 3.0f;
        }
        if (good) {
            if (cur < 0 || fabsf(overFloor(path_.p[k]) - GUIDE_NEXT_Y) < fabsf(overFloor(path_.p[cur]) - GUIDE_NEXT_Y)) cur = k;
        } else if (cur >= 0) {
            const float late = lateBy(p, path_.p[cur], (cur + 1) * BallPath::DT);
            if (late <= 0) return cur;
            if (late < bestLate) bestLate = late, best = cur;
            cur = -1;
        }
    }
    return best;
}

// La CPU lista: el primer punto cómodo tras el bote al que llega (también tras la pared de atrás o en la grada); si no
// llega a ninguno, de volea; y si tampoco, el que menos se le escapa. −1 si no hay
int PalaScene::sureContact(const Player& p, float speed) const {
    int best = -1;
    float bestLate = 1e9f;
    for (int volley = 0; volley < 2; volley++)
        for (int k = 0; k < path_.n; k++) {
            const Vec3& b = path_.p[k];
            const float y = overFloor(b);
            if (!path_.ok[k] || (path_.bnc[k] == 0) != (volley == 1) || y < SWEET_Y_LO || y > SWEET_Y_HI || b.x > XR + HIT_OUT_X || b.z < 1.0f || b.z > COURT_LEN + 3.0f) continue;
            const float late = fmaxf(0.0f, flat(b, p.pel.pos) - SWEET_DIST) / (PLAYER_SPEED * speed) + BOT_SURE_MARGIN - (k + 1) * BallPath::DT;
            if (late <= 0) return k;
            if (late < bestLate) bestLate = late, best = k;
        }
    return best;
}

// Cuántos segundos tarde llegaría corriendo a la diana de esa pelota, que pasa dentro de `left` s (≤ 0: llega)
float PalaScene::lateBy(const Player& p, const Vec3& ball, float left) const {
    const float d = length(Vec3(ball.x - p.pel.pos.x, 0, ball.z - p.pel.pos.z));
    return fmaxf(0.0f, d - SWEET_DIST - GUIDE_R * 0.7f) / PLAYER_SPEED + 0.15f - left;
}

// Las dos ocasiones del que tiene que darle, al golpear el rival. El sitio y el lado (el que le pilla más cerca; pegado a la
// pared, de revés) se deciden aquí y ya no cambian: la diana no se mueve
void PalaScene::planGuide(int i) {
    Player& p = pl_[i];
    if (!p.guide) return;
    // Si va a botar fuera, el tanto acaba en el bote: no hay ocasión, y una diana ahí engañaría (la marca de bote ya lo dice)
    const Vec3& l = path_.land;
    if (path_.landing >= 0 && (l.x > XR || l.z > COURT_LEN || (serving_ && (l.z < FALTA_Z || l.z > PASA_Z)))) return;
    const int first = plannedContact();
    const int k[2] = {first, first >= 0 ? secondContact(p, first) : -1};
    for (int c = 0; c < 2 && k[c] >= 0; c++) {
        Chance& o = p.ch[p.nCh++];
        o.ball = path_.p[k[c]];
        o.at = ballT_ + (k[c] + 1) * BallPath::DT;
        const Vec3 g(o.ball.x, 0, o.ball.z), right = g - Vec3(SWEET_DIST, 0, 0), left = g + Vec3(SWEET_DIST, 0, 0);
        const bool stand = o.ball.x > court::X0 - SWEET_DIST;  // en la grada, siempre de derecha: un escalón más abajo que la pelota
        o.side = right.x < XL + 0.45f || (!stand && flat(left, p.pel.pos) < flat(right, p.pel.pos)) ? -1 : 1;
        o.stand = o.side > 0 ? right : left;
        o.stand.y = court::floorY(o.stand.x, o.stand.z);
    }
}

// Dónde le va a dar ese jugador a la pelota
bool PalaScene::hitSpot(int i, Vec3& ball) const {
    const Player& p = pl_[i];
    if (p.nCh > 0 && !ball_.drop) {
        ball = p.ch[p.guideTry].ball;
        return true;
    }
    const int k = plannedContact();
    if (k >= 0) ball = path_.p[k];
    return k >= 0;
}

// A cuál de las dos ocasiones va: a la que está pisando; si no pisa ninguna, a la primera mientras llegue. Las dianas no se
// mueven: solo se cambian la opacidad
void PalaScene::pickChance(Player& p) {
    if (p.nCh < 2) return;
    auto in = [&](int c) { return flat(p.ch[c].stand, p.pel.pos) <= GUIDE_R; };
    int want = p.guideTry;
    if (p.firstGone) want = 1;
    else if (in(0)) want = 0;
    else if (in(1)) want = 1;
    else {
        const float l0 = lateBy(p, p.ch[0].ball, p.ch[0].at - ballT_), l1 = lateBy(p, p.ch[1].ball, p.ch[1].at - ballT_);
        if (l0 <= 0) want = 0;
        else if (l0 > 0.1f && l1 < l0 - 0.4f) want = 1;
    }
    if (want == p.guideTry) return;
    p.guideTry = want;
    const float a = p.guideA;
    p.guideA = p.ghostA;
    p.ghostA = a;
}

// Guía del suelo: dónde ponerse y cuánto falta para golpear. Solo al que le toca; se va en cuanto golpea o pasa el momento
void PalaScene::updateGuide(int i, float dt) {
    Player& p = pl_[i];
    p.guideFlash += dt;
    const HitAssist& as = *p.assist;
    bool on = false;
    if (servingNow(i)) {
        // Saque: se sabe desde la carrerilla dónde y cuándo será el golpe
        on = p.guide && !p.guideDone && !p.pending;
        p.guideAt = serveAt_;
        p.guideT = serveLeft();
        p.guideSide = 1;
        p.guideHere = true;
        if (on && p.guideT - GUIDE_LEAD < -as.late) {
            p.guideDone = true;
            on = false;
        }
    } else if (p.nCh > 0 && rally_ && ball_.live && state_ == ST_RALLY && !p.guideDone && !p.pending) {
        const Vec3& me = p.pel.pos;
        on = true;
        if (p.ch[0].at - ballT_ - GUIDE_LEAD < -as.late) p.firstGone = true;
        pickChance(p);
        const Chance& c = p.ch[p.guideTry];
        p.guideAt = c.stand;
        p.guideT = c.at - ballT_;
        p.guideSide = c.side;
        const float off = flat(c.stand, me);
        p.guideHere = off <= SWEET_DIST_TOL;
        // Cerca del sitio, el momento es cuando la pelota pasa junto al jugador (lo mismo que mira tryHit); pero ese paso, no
        // otro: la pelota puede pasar dos veces por el mismo sitio, a la ida y tras la pared de atrás
        Contact ct;
        if (off < GUIDE_NEAR && closest(i, ct, fminf(GUIDE_CLOSE_T, p.guideT + GUIDE_PASS_T), as.late) && fabsf(ct.tau - p.guideT) <= GUIDE_PASS_T) {
            p.guideT = ct.tau;
            if (fabsf(ct.at.x - me.x) > SIDE_NEUTRAL) p.guideSide = ct.at.x > me.x ? 1 : -1;
        }
        // Después del momento bueno la diana sigue: aún se le puede dar tarde
        if (p.guideT - GUIDE_LEAD < -as.late) {
            if (p.guideTry == 0) p.firstGone = true;
            if (p.guideTry == 1 || p.nCh < 2) {
                p.guideDone = true;
                on = false;
            } else {
                pickChance(p);
            }
        }
    }
    if (p.nCh == 2) p.ghostAt = p.ch[1 - p.guideTry].stand;
    const bool ghost = on && !servingNow(i) && p.nCh == 2 && !(p.guideTry == 1 && p.firstGone);
    p.ghostA = approach(p.ghostA, ghost ? GUIDE_GHOST_A : 0.0f, ghost ? 6.0f : 12.0f, dt);
    if (!rally_ && !servingNow(i)) p.guideSide = 0;
    if (!on && p.guideA < 0.01f) p.guideSide = 0;
    p.guideOn = on;
    p.guideA = approach(p.guideA, on ? 1.0f : 0.0f, on ? 6.0f : 12.0f, dt);
    p.guideOff = on ? 0 : p.guideOff + dt;
}

// Velocidad para que la pelota vaya de P hacia la mira A (en el frontis o en la pared) con velocidad horizontal vh y
// bote, de vuelta, lo más cerca posible de `depth`: prueba alturas en la pared simulando la pelota de verdad
// ¿El golpe da en el frontis por encima de la chapa y no se va largo? El lado no se mira: si la mira lleva la pelota fuera
// por la derecha, se va fuera
bool PalaScene::shotValid(const Vec3& P, const Vec3& v, Vec3* land) const {
    Ball b;
    b.live = b.needFrontis = true;
    b.pos = P;
    b.vel = v;
    BallEvent ev[6];
    for (int s = 0; s < 200; s++) {
        const int k = b.step(0.02f, ev, 6);
        for (int e = 0; e < k; e++) {
            const BallEvent& E = ev[e];
            if (E.type == BE_FRONTIS && E.first && (E.at.y < CHAPA_H + 0.08f || E.at.y > TOP_LINE - 0.2f)) return false;
            if (E.type == BE_BACK) return false;  // al fondo por el aire es falta, aunque luego caiga dentro
            if (E.type == BE_FLOOR && land) *land = E.at;
            if (E.type == BE_FLOOR) return !E.before && E.at.z < COURT_LEN - 0.2f;
        }
    }
    return false;
}

// anySide: la dirección es la que es, aunque salga fuera por la derecha (personas)
Vec3 PalaScene::solveShot(const Vec3& P, const Vec3& A, float vh, float depth, bool anySide) const {
    Vec3 d(A.x - P.x, 0, A.z - P.z);
    float D = fmaxf(length(d), 0.5f);
    d = d * (1.0f / D);
    float t1 = D / vh;
    Vec3 best(d.x * vh, 5, d.z * vh);
    float bestErr = 1e9f;
    BallEvent ev[6];
    for (float ty = CHAPA_H + 0.15f; ty <= 8.0f; ty += 0.25f) {
        float vy = (ty - P.y) / t1 + 0.5f * BALL_G * t1;
        Ball b;
        b.live = true;
        b.needFrontis = true;
        b.pos = P;
        b.vel = Vec3(d.x * vh, vy, d.z * vh);
        bool valid = true, done = false;
        float land = 99;
        for (int s = 0; s < 175 && !done; s++) {
            int k = b.step(0.02f, ev, 6);
            for (int e = 0; e < k && !done; e++) {
                const BallEvent& E = ev[e];
                if (E.type == BE_FRONTIS && E.first)
                    valid &= E.at.y > CHAPA_H + 0.08f && E.at.y < TOP_LINE - 0.3f && (anySide || E.at.x < XR - 0.1f);
                if (E.type == BE_BACK) {  // al fondo por el aire: falta, aunque luego caiga dentro
                    valid = false;
                    land = E.at.z;
                    done = true;
                } else if (E.type == BE_FLOOR) {
                    if (E.before) valid = false;
                    else if (!anySide && E.at.x > XR) valid = false;
                    land = E.at.z;
                    done = true;
                }
            }
        }
        float err = fabsf(land - depth) + (valid ? 0 : 100);
        if (err < bestErr) {
            bestErr = err;
            best = Vec3(d.x * vh, vy, d.z * vh);
        }
    }
    return best;
}

// Un golpe hacia la mira que nunca da en la chapa ni se va largo. Si desde ahí, con esa fuerza, no hay tiro así, se afloja lo
// justo; si tampoco (a la pared izquierda desde muy delante no llegaría al frontis), la mira se acerca al centro.
Vec3 PalaScene::safeShot(const Vec3& P, float& u, float vh, float depth) const {
    static const float TRY[][2] = {  // cuánto se acerca la mira al centro (0-1) y × la velocidad
        {0, 1}, {0, 0.88f}, {0, 0.76f}, {0, 0.64f}, {0.35f, 1}, {0.35f, 0.76f}, {0.35f, 0.55f}, {0.7f, 1}, {0.7f, 0.76f},
        {0.7f, 0.55f}, {1, 1}, {1, 0.76f}, {1, 0.55f}, {1, 1.4f}, {1, 1.9f}, {1, 2.6f}};
    Vec3 v;
    float uu = u;
    for (const float* t : TRY) {
        uu = t[0] > 0 ? lerpf(fmaxf(u, -1.0f), 0.0f, t[0]) : u;
        v = solveShot(P, aimPoint(uu, 0), vh * t[1], depth, true);
        if (shotValid(P, v)) break;
    }
    u = uu;
    return v;
}

// En qué x botaría un golpe a la mira u si bota a z = depth: de lado, la pelota va en línea recta y cada pared le cambia la
// inclinación, así que no hace falta simularla
static float landX(const Vec3& P, float u, float depth) {
    const Vec3 A = aimPoint(u, 0);
    float x, slope;  // al llegar al frontis; m de lado por m de fondo
    if (u >= -1.0f) {
        x = A.x;
        slope = (A.x - P.x) / fmaxf(P.z - A.z, 0.3f);
    } else {
        slope = (P.x - A.x) / fmaxf(P.z - A.z, 0.3f) * WALL_E;
        x = A.x + slope * A.z;
    }
    x += slope * FRONTIS_F / FRONTIS_E * depth;
    return x < XL ? XL + (XL - x) * WALL_E : x;  // vuelve de la pared izquierda
}

// Un golpe en morado: siempre bota dentro. Si la mira lo sacaría por la derecha, va a la mira más cercana con la que entra
// (de pared a pared si apuntaba a la pared: la bipareta sigue siendo bipareta), con la misma fuerza
Vec3 PalaScene::inShot(const Vec3& P, float& u, float vh, float depth, bool serve, int* tries) const {
    const float u0 = u;
    auto shoot = [&](float& w, float k) { return serve ? solveShot(P, aimPoint(w, 0), vh, depth, true) : safeShot(P, w, vh * k, depth); };
    auto good = [&](const Vec3& v, Vec3& l) { return shotValid(P, v, &l) && l.x <= XR - 0.1f && (!serve || (l.z > FALTA_Z + 0.2f && l.z < PASA_Z - 0.2f)); };
    Vec3 land(0, 0, depth), v = shoot(u, 1);
    if (good(v, land)) return v;
    for (int t = 0; t < 6; t++) {
        if (tries) (*tries)++;
        const float edge = XR - 0.3f - 0.3f * t;
        const bool wall = u0 < -1.0f;
        float w = 0, best = 9;
        for (float q = AIM_MIN; q <= AIM_MAX; q += 0.05f) {
            const float d = fabsf(q - u0) + ((q < -1.0f) != wall ? 4.0f : 0.0f);
            if (d < best && landX(P, q, land.z) <= edge) best = d, w = q;
        }
        if (best > 8) break;  // con ninguna mira entra a esa profundidad
        u = w;
        v = shoot(u, t < 4 ? 1.0f : 0.7f);
        if (good(v, land)) return v;
    }
    // Sitios raros (pegado al frontis y por fuera de la raya): el primero que entre, lo más fuerte posible, aunque bote más cerca
    // (recto al frontis vuelve por donde ha ido, bote donde bote)
    const float straight = clampv((P.x - aimPoint(-1, 0).x) / (aimPoint(1, 0).x - aimPoint(-1, 0).x) * 2 - 1, -1.0f, 1.0f);
    const float K[] = {1.0f, 0.8f, 0.6f, 0.45f, 0.3f, 1.5f, 2.2f}, W[] = {straight, 0.0f, 0.9f, -0.5f, 0.5f, -0.9f, -1.3f};
    for (float z : {depth, 9.0f, 6.0f, 3.5f}) {
        if (z > depth || (serve && z != depth)) continue;
        for (float k : K)
            for (float w : W) {
                if (landX(P, w, z) > XR - 0.2f) continue;  // de lado no entra: ni probarlo
                if (tries) (*tries)++;
                const Vec3 q = solveShot(P, aimPoint(w, 0), vh * k, z, true);
                if (good(q, land)) {
                    u = w;
                    return q;
                }
            }
    }
    return v;
}

// El golpe largo que se pasa: hacia la mira, a toda velocidad y botando más allá de la raya del fondo
Vec3 PalaScene::wildShot(const Vec3& P, float u) const {
    // Desde el fondo hace falta más velocidad para pasarse: la justa
    Vec3 v;
    for (float f = 1.0f; f < 2.3f; f += 0.3f) {
        v = solveShot(P, aimPoint(u, 0), shotSpeed(SHOT_LONG, 1.0f, 1.0f, false, false) * f, COURT_LEN + RISK_LONG, true);
        if (!shotValid(P, v)) break;
    }
    return v;
}

float PalaScene::shotDepth(int type, float strength, bool serve) {
    return serve ? SERVE_DEPTH[type] + (strength - 0.5f) * 1.5f : lerpf(SHOT_DEPTH[type][0], SHOT_DEPTH[type][1], strength);
}

float PalaScene::shotSpeed(int type, float strength, float q, bool quick, bool serve) const {
    if (serve) return lerpf(SERVE_SPEED[type][0], SERVE_SPEED[type][1], strength);
    const float rally = 1.0f + heat_ * clampv(strength / RALLY_FULL_S, 0.0f, 1.0f);  // un golpe flojo mata la pelota
    return lerpf(SHOT_SPEED[type][0], SHOT_SPEED[type][1], strength) * rally * (quick ? SPEED_VOLLEY : 1.0f) *
           lerpf(SHOT_MIN_SPEED_Q, 1.0f, q);
}

// La mira de una persona se dibuja a la altura a la que pegaría la pelota con un golpe normal desde donde le va a dar.
// Simular el tiro cuesta: solo cada AIM_H_EVERY s, y lo demás se suaviza
void PalaScene::updateAimHeight(int i, float dt) {
    Player& p = pl_[i];
    const int type = p.ctl.type;
    if (p.bot) {
        p.aimH = aimHeight(type);
        return;
    }
    if (p.remote) {
        p.aimH = approach(p.aimH, p.net.aimH, AIM_RATE, dt);
        return;
    }
    p.aimHT -= dt;
    const bool serve = (state_ == ST_SERVE && server_ == i) || ball_.drop;
    Vec3 P;
    const bool known = p.guideOn && hitSpot(i, P);
    if (p.aimHT <= 0 && (known || (state_ == ST_SERVE && server_ == i))) {
        p.aimHT = AIM_H_EVERY;
        if (state_ == ST_SERVE) P = Vec3(P.x, 1.3f, SERVE_Z - SERVE_RUN_D);
        const Vec3 A = aimPoint(p.aimTarget, 0);
        const float vh = shotSpeed(type, AIM_H_STRENGTH, 1.0f, false, serve);
        const Vec3 v = solveShot(P, A, vh, shotDepth(type, AIM_H_STRENGTH, serve), true);
        const float t = length(Vec3(A.x - P.x, 0, A.z - P.z)) / vh;
        p.aimHGoal = clampv(P.y + v.y * t - 0.5f * BALL_G * t * t, CHAPA_H + 0.2f, TOP_LINE);
    }
    p.aimH = approach(p.aimH, p.aimHGoal, AIM_RATE, dt);
}

// Lanza la pelota: hacia la mira, con la velocidad de la fuerza, a la profundidad del tipo de golpe; la calidad mete
// error (de dirección, de altura) y quita velocidad
online::Event PalaScene::makeShot(int i, const HitInfo& h, Vec3 P) {
    Player& p = pl_[i];
    bool serve = ball_.drop;
    float err = 1.0f - h.q;
    // El peloteo coge velocidad con los golpes buenos (más si van fuertes) y la pierde con los rojos. El tipo de golpe no cuenta
    {
        const int z = p.helped() ? h.zone : h.q >= Q_GREAT ? 0 : h.q >= Q_GOOD ? 1 : 2;
        if (z == ZONES - 1) heat_ *= RALLY_RED_KEEP;
        heat_ = fminf(RALLY_MAX, heat_ + RALLY_GAIN[z] * lerpf(RALLY_GAIN_SOFT, RALLY_GAIN_STRONG, h.strength) * (p.helped() ? 1.0f : RALLY_CPU[clampv(cfg_.level, 0, NUM_LEVELS - 1)]));
    }
    float vh = shotSpeed(h.type, h.strength, h.q, h.volley || h.bp, serve);
    float depth = shotDepth(h.type, h.strength, serve);
    // Pronto = hacia el ancho; tarde = hacia la pared (además del error al azar)
    float timingSign = h.tau > 0 ? 1.0f : -1.0f;
    float u = h.aim + frand(-1, 1) * p.assist->aimErr * err + timingSign * p.assist->aimTiming * err;
    if (serve) u = clampv(u, -1.0f, 1.0f);  // el saque, sin biparetas
    u = clampv(u, -2.0f, p.helped() ? AIM_MAX : 1.15f);
    if (simHuman()) {
        sim_.hits++;
        sim_.serves += serve;
        sim_.standHits += p.pel.pos.x > court::X0;
        sim_.guided += p.guideOff < 0.35f && length(Vec3(p.guideAt.x - p.pel.pos.x, 0, p.guideAt.z - p.pel.pos.z)) < GUIDE_R;
        sim_.lateHits += h.tau <= 0.02f;
        sim_.err += fabsf(u - h.aim);
        sim_.great += p.helped() ? h.zone == 0 : h.q >= Q_GREAT;
    }
    const bool badServe = serve && p.helped() && h.zone == ZONES - 1;  // en rojo: no llega
    if (badServe) depth = SERVE_BAD_DEPTH, vh = SERVE_BAD_SPEED;
    // En juego, el golpe de una persona no da en la chapa ni se va largo, tenga el color que tenga… menos el largo dado fuerte y
    // a destiempo (rojo), que es arriesgado. De lado va siempre adonde dice la mira, aunque sea fuera
    const bool safe = p.helped() && !serve;
    const bool wild = safe && h.type == SHOT_LONG && h.zone == ZONES - 1 && !h.unsure && h.strength >= RISK_STRENGTH && frand() < RISK_OUT;
    const bool in = p.helped() && h.zone == 0;  // morado: siempre dentro
    const bool sure = !p.helped() && frand() < levelOf(i).sure;  // la CPU, según su nivel
    Vec3 v = sure ? Vec3() : in ? inShot(P, u, vh, depth, serve) : wild ? wildShot(P, u) : safe ? safeShot(P, u, vh, depth) : solveShot(P, aimPoint(u, 0), vh, depth, p.helped());
#ifdef DEMO_VIDEO
    // Vídeo: cuando el rival puede, le manda una que hay que ir a buscar a la grada
    demoStand_ = false;
    for (int k = 0; !serve && team(i) == 1 && P.x > 0 && k < 250 && !demoStand_; k++) {
        const Vec3 A = aimPoint(frand(-2.0f, -1.0f), 0);
        const float dist = fmaxf(flat(A, P), 0.5f), sp = frand(18.0f, 38.0f);
        const Vec3 dv((A.x - P.x) / dist * sp, frand(1.0f, 9.0f), (A.z - P.z) / dist * sp);
        Vec3 land;
        if (!shotValid(P, dv, &land) || land.x > XR - 0.1f || land.x < 1.0f) continue;
        Ball b;
        b.live = b.needFrontis = true;
        b.pos = P;
        b.vel = dv;
        BallPath path;
        path.predict(b, 4.0f);
        for (int q = 0; q < path.n && path.bnc[q] <= 1 && !demoStand_; q++)
            demoStand_ = path.bnc[q] == 1 && path.p[q].x > court::X0 + 0.9f && path.p[q].x < XR + HIT_OUT_X && path.p[q].z < COURT_LEN && fabsf(overFloor(path.p[q]) - GUIDE_NEXT_Y) < 0.2f &&
                         flat(path.p[q], pl_[0].pel.pos) < PLAYER_SPEED * (q * BallPath::DT - 0.25f);
        if (demoStand_) v = dv;
    }
#endif
#ifdef DEMO_STAND
    // Prueba: que la siguiente haya que ir a buscarla a la grada (botando antes dentro). Le da desde la derecha, que es de donde llega
    if (!serve) p.pel.pos = Vec3(4.0f, 0, frand(11.0f, 20.0f)), P = ball_.pos = p.pel.pos + Vec3(0.8f, 1.0f, 0);
    for (int k = 0; !serve && k < 1500; k++) {
        float du = frand(-2.0f, -1.0f);
        const Vec3 dv = safeShot(P, du, frand(16.0f, 40.0f), frand(5.0f, 26.0f));
        Ball b;
        b.live = b.needFrontis = true;
        b.pos = P;
        b.vel = dv;
        BallPath path;
        path.predict(b, 3.5f);
        bool ok = false;
        for (int q = 0; q < path.n && path.bnc[q] <= 1; q++)
            ok |= path.bnc[q] == 1 && path.p[q].x > court::X0 + 0.9f && path.p[q].x < XR + HIT_OUT_X && fabsf(overFloor(path.p[q]) - GUIDE_NEXT_Y) < 0.15f && flat(path.p[q], p.pel.pos) < PLAYER_SPEED * (q * BallPath::DT - 0.3f);
        if (!ok || path.land.x > XR) continue;
        v = dv;
        break;
    }
#endif
    if (sure) v = inShot(P, u, vh, depth, serve);
    const Vec3 clean = v;
    v.y += frand(-1, 1) * p.assist->heightErr * err * err * (badServe ? 0.0f : serve ? SERVE_HEIGHT_ERR : 1.0f);
    if (simHuman()) sim_.redServes += badServe, sim_.lastIn = in;
    if (wild || in || sure) v = clean;
    else if (safe && !shotValid(P, v)) v = clean;
    online::Event e;
    e.kind = online::EV_BALL;
    e.player = e.next = (u8)i;
    const bool great = p.helped() ? h.zone == 0 : h.q >= Q_GREAT;
    e.flags = (serve ? online::F_SERVE : 0) | (great ? online::F_GREAT : 0) | (u < -1.05f && !serve ? online::F_BIPARETA : 0);
    e.pos[0] = P.x, e.pos[1] = P.y, e.pos[2] = P.z;
    e.vel[0] = v.x, e.vel[1] = v.y, e.vel[2] = v.z;
    e.heat = heat_;
    e.strength = h.strength;
    e.q = h.q;
    e.zone = (u8)h.zone;
    e.type = (u8)h.type;
    shotU_ = u;
    return e;
}

// Golpe sin conexión: aquí y ahora
void PalaScene::doHit(int i, const HitInfo& h) {
    const int guideTry = pl_[i].guideTry;  // (launch lo reinicia)
    const online::Event e = makeShot(i, h, ball_.pos);
    launch(e);
    noteHit(i, h, guideTry);
}

// Para calibrar con golpes reales: momento (+ pronto, − tarde), sitio, fuerza, calidad, mira y adónde ha ido
void PalaScene::noteHit(int i, const HitInfo& h, int guideTry) {
    pl_[i].last = h;
    if (pl_[i].bot) return;
    const float u = shotU_;
    char note[176];
    snprintf(note, sizeof(note), "pala tau=%+.3f diana=%d z=%.1f dist=%.2f f=%.2f q=%.2f lado=%+.1f bola=%+.2f zona=%d mira=%+.2f va=%+.2f vel=%.2f", h.tau, guideTry, h.at.z, h.dist, h.strength, h.q, h.side, h.ballSide, h.zone, h.aim, u, 1 + heat_);
    telemetry::note(note);
}

// La pelota sale: nada de esto tiene azar que se note, así que con la misma jugada todas las pantallas hacen lo mismo
void PalaScene::launch(const online::Event& e) {
    const int i = e.player;
    Player& p = pl_[i];
    const bool serve = e.flags & online::F_SERVE, great = e.flags & online::F_GREAT;
    const Vec3 P(e.pos[0], e.pos[1], e.pos[2]);
    heat_ = e.heat;
    ball_.pos = P;
    ball_.vel = Vec3(e.vel[0], e.vel[1], e.vel[2]);
    ball_.needFrontis = true;
    ball_.bounces = 0;
    ball_.drop = false;
    serveT_ = -1;
    ball_.rolling = false;
    for (bool& ok : histOk_) ok = false;  // lo de antes ya no cuenta: el mismo gesto no puede darle dos veces
    serving_ = serve;
    hitter_ = i;
    mustTeam_ = otherTeam(team(i));
    rallyHits_++;
    trailN_ = 0;
    for (int k = 0; k < n_; k++) pl_[k].botPlanned = pl_[k].botDone = pl_[k].guideDone = false;
    for (int k = 0; k < n_; k++) {
        Player& q = pl_[k];
        q.nCh = q.guideTry = 0;
        q.firstGone = false;
        if (q.guide && k != i) q.guideA = q.ghostA = 0;
    }
    // La trayectoria nueva ya (los demás se mueven en este mismo frame) y quién va a por ella
    path_.predict(ball_, 4.5f, sinceBounce_);  // (larga: aquí se deciden las dos dianas)
    teamHitter_ = net_ ? e.next : pickHitter(mustTeam_);
#ifdef BOT_STATS
    s_nearHit = P.x < XL + 1.2f;
    s_nearLand = path_.landing >= 0 && path_.land.x < XL + 1.2f;
    s_swung = false;
    if (i == 0) s_bots[cfg_.level].balls[s_nearLand]++;
    else if (!serve) s_bots[cfg_.level].hits[s_nearHit]++;
#endif
    p.flashAt = p.guideAt;
    if (teamHitter_ == i) p.guideA = p.ghostA = 0;  // entrenamiento: la siguiente también es suya y sale en otro sitio
    if (pl_[teamHitter_].claimT > 0) addLabel(txt::MINE, pl_[teamHitter_].pel.pos + Vec3(0, 2.7f, 0), WII_P_COLORS[pl_[teamHitter_].col]);
    if (net_ && pl_[teamHitter_].remote)  // la había pedido alguien de aquí, pero quien golpeó aún no lo sabía
        for (int k = 0; k < teamSize(); k++) {
            const int m = member(mustTeam_, k);
            if (!pl_[m].remote && pl_[m].claimT > 0) askClaim(m);
        }
    for (int k = 0; k < n_; k++) pl_[k].claimT = 0;
    planGuide(teamHitter_);
    if (simHuman() && pl_[teamHitter_].nCh > 0) {
        const Player& q = pl_[teamHitter_];
        sim_.plans++;
        sim_.stands += q.ch[0].stand.y > 0 || (q.nCh == 2 && q.ch[1].stand.y > 0);
        if (q.nCh == 2) sim_.plans2++, sim_.gap += q.ch[1].at - q.ch[0].at;
        sim_.heatMax = fmaxf(sim_.heatMax, heat_);
    }
    if (simHuman()) {
        sim_.markOn = sim_.on = false;
        const int k = path_.landing, b = heat_ < 0.2f ? 0 : heat_ < 0.5f ? 1 : 2;
        if (k >= 0 && e.type != SHOT_DROP && !serve) sim_.fly[b] += (k + 1) * BallPath::DT, sim_.flyN[b]++;
    }
    if (!cfg_.training)
        for (int k = 0; k < teamSize(); k++) pl_[member(mustTeam_, k)].pel.splitStep();

    // Valoración y efectos
    if (great) p.greats++;
    if (e.flags & online::F_BIPARETA) p.biparetas++;
    // Un solo texto, y solo si ha sido excelente: lo demás lo dice el color (chispa y anillo) y, si dio por el otro lado,
    // la flecha en rojo (drawEffects2D)
    if (p.helped()) {
        if (great) addLabel(txt::GREAT, p.pel.pos + Vec3(0, 2.7f, 0), ZONE_COL[0], 1.1f);  // por encima de su flecha
        p.guideFlash = 0;
        p.guideCol = ZONE_COL[e.zone];
    }
    addFx(1, P, p.helped() ? ZONE_COL[e.zone] : UI_WHITE, 0.6f + 0.8f * e.strength * e.q);
    float pan = clampv(P.x / 6.0f, -1.0f, 1.0f);
    audio::play(SFX_PALA, 0.5f + 0.5f * e.strength, frand(0.95f, 1.05f) + 0.12f * e.strength + (e.q < Q_GOOD ? -0.15f : 0), pan);
    if (!p.bot && !p.remote) input::rumble(padFor(p), 0.03f + 0.09f * e.strength * (0.5f + 0.5f * e.q));
    if (great && rallyHits_ >= 5) fronton_.clap(0.9f);  // el público aprecia el buen peloteo
    if (great && e.strength > 0.55f) {
        if (!net_) hitstop_ = 0.035f + 0.04f * e.strength;  // (online el reloj es de todos: no se para)
        shake_ = fmaxf(shake_, 0.03f * e.strength);
    }
}

// Escena 24: ¿se mueve la diana o la marca de bote con la pelota ya en el aire? (no debería nunca)
void PalaScene::simWatch() {
    const Player& p = pl_[0];
    const bool on = p.guideOn && !ball_.drop && rally_;
    if (on && sim_.on && p.guideTry == sim_.tryN) {  // (pasar de una diana a la otra no es moverse)
        const float d = length(p.guideAt - sim_.at);
        if (d > 0.1f) sim_.jumps++;
        sim_.jumpMax = fmaxf(sim_.jumpMax, d);
    }
    sim_.on = on;
    sim_.at = p.guideAt;
    sim_.tryN = p.guideTry;
    const bool mark = rally_ && ball_.live && !ball_.drop && path_.landing >= 0;
    if (mark && sim_.markOn) {
        const float d = length(path_.land - sim_.mark);
        if (d > 0.1f) sim_.markMoves++;
        if (d < 2) sim_.markMax = fmaxf(sim_.markMax, d);
    }
    sim_.markOn = mark;
    if (mark) sim_.mark = path_.land;
}

void PalaScene::checkRecords() {
    PalaRecords& r = save::data().pala;
    const Player* human = nullptr;
    for (int i = 0; i < n_ && !human; i++)
        if (!pl_[i].bot && !pl_[i].remote) human = &pl_[i];
    if (!human) return;
    bool better = false;
    if (cfg_.training && streak_ > r.bestStreak) {
        r.bestStreak = (u16)streak_;
        memcpy(r.streakName, human->prof->name, NAME_LEN + 1);
        better = true;
    }
    if (!cfg_.training && rallyHits_ > r.bestRally) {
        r.bestRally = (u16)rallyHits_;
        memcpy(r.rallyName, human->prof->name, NAME_LEN + 1);
        better = true;
    }
    if (better && (cfg_.training ? streak_ : rallyHits_) >= 3) {
        save::write();
    }
}

void PalaScene::endPoint(int loserTeam, const char* why, const Vec3& at) {
    if (simHuman() && (serving_ || ball_.drop)) sim_.badServes += why != txt::TWO_BOUNCES;
    if (simHuman() && !serving_ && !ball_.drop) sim_.badRally += why != txt::TWO_BOUNCES, sim_.badIn += why != txt::TWO_BOUNCES && sim_.lastIn;
    if (!rally_) return;
#ifdef BOT_STATS
    {
        BotStats& s = s_bots[cfg_.level];
        if (why == txt::TWO_BOUNCES && mustTeam_ == 1) (s_swung ? s.miss : s.reach)[s_nearLand]++;
        else if (hitter_ == 1 && !serving_ && !ball_.drop && why != txt::TWO_BOUNCES) s.out[s_nearHit]++;
        cfg_.level = (cfg_.level + 1) % NUM_LEVELS;
        level_ = BOT_LEVELS[cfg_.level];
    }
#endif
    char end[96];
    snprintf(end, sizeof(end), "tanto: %s x=%.1f z=%.1f pierde=%d golpeo=%d", why, at.x, at.z, loserTeam, hitter_);
    telemetry::note(end);
    finishPoint(loserTeam, why, at);
}

// Lo que pasa al acabar el tanto: marcador, quién saca, caras y público
void PalaScene::finishPoint(int loserTeam, const char* why, const Vec3& at) {
    rally_ = false;
    addLabel(why, at + Vec3(0, 0.6f, 0), UI_GOLD, 1.2f);
    audio::play(SFX_BAD, 0.5f);
    state_ = ST_POINT;
    stateT_ = 0;
    longestRally_ = rallyHits_ > longestRally_ ? rallyHits_ : longestRally_;
    checkRecords();
    if (cfg_.training) {
        streak_ = 0;
        pl_[0].pel.setMood(Pelotari::MOOD_SAD);
        return;
    }
    int winner = otherTeam(loserTeam);
    teamScore_[winner]++;
    lastWinner_ = winner;
    // Saca el equipo que gana el tanto; binaka, al recuperar el saque saca el otro del equipo que la última vez
    if (team(server_) != winner) {
        server_ = member(winner, doubles_ ? nextServer_[winner] : 0);
        nextServer_[winner] ^= 1;
    }
    for (int i = 0; i < n_; i++) pl_[i].pel.setMood(team(i) == winner ? Pelotari::MOOD_HAPPY : Pelotari::MOOD_SAD);
    audio::play(SFX_CLAP, 0.5f);
    if (rallyHits_ >= 6) {
        fronton_.cheer(2.0f);
        audio::play(SFX_CHEER, 0.45f);
    } else {
        fronton_.clap(1.6f);
    }
}

void PalaScene::onBallEvent(const BallEvent& e) {
    switch (e.type) {
        case BE_FRONTIS:
            audio::play(SFX_FRONTIS, 0.7f, frand(0.95f, 1.05f), clampv(e.at.x / 6.0f, -1.0f, 1.0f));
            sinceBounce_ = 0;
            if (rally_ && e.first) addFx(0, e.at, e.at.y < CHAPA_H ? UI_RED : UI_WHITE, 1.0f);
            break;
        case BE_FLOOR:
            audio::play(SFX_BOTE, 0.35f, frand(0.95f, 1.1f), clampv(e.at.x / 6.0f, -1.0f, 1.0f));
            sinceBounce_ = 0;
            if (!rally_) break;
            if (ball_.drop && e.bounces == 1) sim_.dropMin = fminf(sim_.dropMin, e.at.z);
            if (!ball_.drop && !e.before && e.bounces == 1 && serving_ && e.at.z >= FALTA_Z)
                sim_.landMin = fminf(sim_.landMin, e.at.z), sim_.landMax = fmaxf(sim_.landMax, e.at.z);
            break;
        case BE_BACK:
            break;
        case BE_WALL:
            audio::play(SFX_FRONTIS, 0.45f, frand(1.05f, 1.15f), clampv(e.at.x / 6.0f, -1.0f, 1.0f));
            break;
    }
    if (!rally_) return;
    const Verdict v = judge(e, ball_.drop, serving_);
    if (v.why == WHY_NONE) {
        if (cfg_.training && e.type == BE_FRONTIS && e.first) {
            streak_++;
            best_ = streak_ > best_ ? streak_ : best_;
        }
        return;
    }
    if (v.why == WHY_CHAPA) audio::play(SFX_BAD, 0.6f, 1.3f);
    const int loser = v.who == WHO_HITTER ? team(hitter_) : v.who == WHO_SERVER ? team(server_) : mustTeam_;
    if (net_) netEnd(loser, v.why, e.at);
    else endPoint(loser, WHY_TEXT[v.why], e.at);
}

void PalaScene::readHuman(int i, float dt) {
    Player& p = pl_[i];
    const input::Pad& in = input::pad(padFor(p));
    Ctl& c = p.ctl;
    c.mx = in.stickX;
    c.my = in.stickY;
    c.aimNudge = c.aimMove = 0;  // (el Ctl del humano no se reinicia entero cada frame)
    // Mira: cada toque de flecha izquierda/derecha, una posición. Mantenerla no hace nada: se elige a toques rápidos
    u32 down = in.down;
#ifdef DEMO_DPAD
    // Prueba sin teclas (Dolphin sin el foco): el mando 1 da siete toques a la izquierda y siete a la derecha
    if (p.pad == 0) {
        static int prev = -1;
        const int k = (int)(time_ / 0.3f) % 14;
        if (k != prev) down |= k < 7 ? WPAD_BUTTON_LEFT : WPAD_BUTTON_RIGHT;
        prev = k;
    }
#endif
    c.aimNudge = (((down & WPAD_BUTTON_RIGHT) != 0) - ((down & WPAD_BUTTON_LEFT) != 0)) * AIM_STEP;
    // Tipo de golpe: abajo = dejada, arriba = largo; la misma flecha otra vez, normal. Se queda puesto hasta cambiarlo
    const int pick = (down & WPAD_BUTTON_DOWN) ? SHOT_DROP : (down & WPAD_BUTTON_UP) ? SHOT_LONG : -1;
    if (pick >= 0) {
        c.type = c.type == pick ? SHOT_MID : pick;
        audio::play(SFX_MOVE, 0.4f, c.type == SHOT_DROP ? 0.85f : c.type == SHOT_LONG ? 1.3f : 1.05f);
    }
#ifdef ALL_HUMAN
    if (state_ == ST_SERVE && stateT_ < 0.5f) c.type = p.pad % 3;  // cada uno con un golpe distinto elegido: cada indicador tiene que enseñar el suyo
#endif
    c.aDown = (in.down & WPAD_BUTTON_A) != 0;
    c.claim = (in.down & WPAD_NUNCHUK_BUTTON_Z) != 0;
    c.whipStart = in.whipStart;
    c.whip = in.whip.happened;
    c.strength = in.whip.strength;
    c.peakG = in.whip.peakG > 0 ? in.whip.peakG : WHIP_FULL_G;  // (los golpes de prueba con botones no traen pico)
    c.side = in.whip.side;
#ifdef DEMO_VIDEO
    // Vídeo de demostración (escena 20): el mando 1 juega solo, bien: se coloca en su diana, varía la mira y el golpe, y pide con Z las del
    // compañero. Los demás son CPU
    if (p.pad == 0) {
        static bool done = false, hit = false;
        static int k = 0;
        static float wait = 0, aim = 0;
        c.whip = c.whipStart = c.aDown = false;
        wait = canClaim(i) ? wait + 1.0f / 60 : 0;
        if (wait > 0.4f) c.claim = true, wait = 0;
        if (state_ == ST_SERVE && serveT_ < 0 && stateT_ > 1.0f) hit = false, c.aDown = server_ == i, c.type = SHOT_MID;
        Vec3 to(1.0f, 0, pl_[1].pel.pos.z > DOUBLES_MID_Z ? DOUBLES_FRONT_Z + 1.0f : DOUBLES_BACK_Z - 2.0f);  // si no le toca
        if (servingNow(i)) {
            if (!hit && serveLeft() < 0.03f) hit = c.whip = true, c.strength = 1.0f, c.side = 1;
        } else if (state_ == ST_RALLY && p.guideOn && !ball_.drop) {
            const bool second = demoStand_ && p.nCh == 2;
            to = second ? p.ch[1].stand : p.guideAt;
            if (fabsf(aim - p.aimTarget) > AIM_STEP * 0.5f) {
                static int n = 0;
                if (++n % 8 == 0) c.aimNudge = aim > p.aimTarget ? AIM_STEP : -AIM_STEP;
            }
            c.type = k % 3 == 1 ? SHOT_DROP : k % 3 == 2 ? SHOT_LONG : SHOT_MID;
            if (!done && p.guideT < 0.05f && !(second && p.guideTry == 0)) {
                done = c.whip = true;
                c.strength = c.type == SHOT_DROP ? 0.05f : 1.0f;  // la dejada, suave
                c.side = p.guideSide;
                static const float AIMS[] = {0.4f, -1.5f, 0, -0.5f, -1.25f};
                aim = AIMS[++k % 5];
            }
        } else done = false;
        const Vec3 d = to - p.pel.pos;
        if (state_ == ST_RALLY && flat(to, p.pel.pos) > 0.05f) c.mx = clampv(d.x * 2, -1.0f, 1.0f), c.my = clampv(-d.z * 2, -1.0f, 1.0f);
    }
#endif
#ifdef DEMO_CLAIM
    // Prueba sin teclas: cada persona pide todas las pelotas que le tocan a su compañero, un momento después de que salgan
    {
        static float wait[MAXP] = {};
        float& w = wait[i];
        w = canClaim(i) ? w + 1.0f / 60 : 0;
        if (w > 0.5f) c.claim = true, w = 0;
    }
#endif
#ifdef DEMO_SERVE
    // Prueba sin teclas: el mando 1 saca una y otra vez: normal, dejada, largo, golpe pronto y por el lado malo
    if (p.pad == 0) {
        static int n = DEMO_SERVE - 1;  // (4 = empezar por el lado malo)
        static bool hit = false;
        c.whip = c.whipStart = c.aDown = false;
        if (state_ == ST_SERVE && serveT_ < 0 && stateT_ > 1.0f) {
            n++;
            hit = false;
            c.aDown = true;
            c.type = n % 5 == 1 ? SHOT_DROP : n % 5 == 2 ? SHOT_LONG : SHOT_MID;
        }
        if (servingNow(i) && !hit && serveLeft() < (n % 5 == 3 ? 0.22f : 0.03f)) {
            hit = c.whip = true;
            c.strength = 1.0f;
            c.side = n % 5 == 4 ? -1.0f : 1.0f;
        }
#ifdef DEMO_RALLY
        // …y luego se coloca en la diana y golpea: por el lado bueno, dudoso, bueno y por el malo
        static int k = 0;
        static bool done = false;
        if (state_ == ST_RALLY && p.guideOn && !ball_.drop) {
#ifdef DEMO_STAND
            const Vec3 d = (p.nCh == 2 ? p.ch[1].stand : p.guideAt) - p.pel.pos;
#else
            const Vec3 d = p.guideAt - p.pel.pos;
#endif
            c.mx = clampv(d.x * 2, -1.0f, 1.0f);
            c.my = clampv(-d.z * 2, -1.0f, 1.0f);
#ifdef DEMO_AIM
            // …con la mira puesta ahí (0.6 = hacia el lado abierto: segundas dianas junto a la grada)
            if (p.aimTarget < DEMO_AIM - AIM_STEP * 0.5f) c.aimNudge = AIM_STEP;
#endif
#ifdef DEMO_SECOND
            // …dejando pasar siempre la primera diana, con golpes largos: hay que poder darle en la segunda (pared de atrás)
            c.type = SHOT_LONG;
            if (p.guideTry == 0) c.whip = false, c.my = clampv(p.pel.pos.z - 27.5f, -1.0f, 1.0f);  // se echa atrás a esperarla
            else
#endif
#ifdef DEMO_STAND
            if (p.nCh == 2 && p.guideTry == 0) c.whip = false;  // a por la de la grada
            else
#endif
            if (!done && p.guideT < 0.05f) {
                done = c.whip = true;
                c.strength = 0.8f;
#ifdef DEMO_SECOND
                c.side = p.guideSide;
#elif defined(DEMO_STAND)
                c.side = p.guideSide;
#else
                c.side = k % 4 == 1 ? 0.0f : k % 4 == 3 ? -p.guideSide : p.guideSide;
#endif
                k++;
                (void)k;
            }
        } else done = false;
#endif
    }
#endif
}

// La CPU: se coloca a la distancia de la pala, se planta, apunta, elige el tipo de golpe y golpea con su error de nivel
void PalaScene::updateBot(int i, float dt) {
    Player& p = pl_[i];
    Pelotari& pel = p.pel;
    Ctl& c = p.ctl;
    c = Ctl();
    const BotLevel& lv = levelOf(i);
    Vec3 goal(!cfg_.training ? 1.2f : 0.5f, 0, RECEIVE_Z - 1.0f);  // esperar en el centro, atrás
    if (state_ == ST_SERVE) goal = pel.pos;
    if (doubles_) goal = state_ == ST_SERVE ? pel.pos : rolePos(i);  // binaka: en su sitio (al sacar, donde está)

    if (state_ == ST_SERVE && server_ == i) {
        goal = pel.pos;
        p.botWait -= dt;
        if (p.botWait <= 0) c.aDown = true;
    } else if (rally_ && mustTeam_ == team(i) && teamHitter_ == i) {
        if (!p.botPlanned && !p.botDone && !(SIM_SERVES && simHuman() && !ball_.drop)) {
            // Dónde darle: normalmente tras el bote a media altura; a veces bote pronto o volea (según el riesgo)
            int pick = ball_.drop ? plannedContact() : -1;
            bool tryBp = !ball_.drop && frand() < lv.risk * 0.25f;
            bool tryVolley = !ball_.drop && !tryBp && frand() < lv.risk * 0.2f;
            if (!ball_.drop && frand() < lv.smart) pick = sureContact(p, lv.speed), tryBp = tryVolley = false;
            for (int k = 0; k < path_.n && pick < 0; k++) {
                if (!path_.ok[k] || path_.p[k].z > COURT_LEN - 0.3f || path_.p[k].z < 3.0f) continue;
                float y = overFloor(path_.p[k]);
                if (tryVolley && path_.bnc[k] == 0 && y > 0.6f && y < 1.6f && path_.p[k].z > 8) pick = k;
                else if (tryBp && path_.bnc[k] == 1 && path_.sinceB[k] < 0.06f && y > 0.15f) pick = k;
            }
            for (int k = 0; k < path_.n && pick < 0; k++) {
                if (!path_.ok[k] || path_.p[k].z > COURT_LEN - 0.3f) continue;
                bool after = ball_.drop || path_.bnc[k] >= 1;
                float y = overFloor(path_.p[k]);
                if (after && y > 0.5f && y < 1.35f && (ball_.drop || path_.p[k].z > 3.0f)) pick = k;
            }
            for (int k = 0; k < path_.n && pick < 0; k++)
                if (path_.ok[k] && overFloor(path_.p[k]) > 0.4f && overFloor(path_.p[k]) < 1.9f) pick = k;
            // Bota muy bajo: a por lo más alto que llegue tras el bote (mejor intentarlo que dejarla)
            if (pick < 0) {
                float best = REACH_Y_MIN;
                for (int k = 0; k < path_.n; k++)
                    if (path_.ok[k] && path_.p[k].y > best && path_.p[k].z < COURT_LEN + 2) {
                        best = path_.p[k].y;
                        pick = k;
                    }
            }
            if (pick >= 0) {
                p.botPlanned = true;
                p.botStarted = false;
                p.botContact = path_.p[pick];
                p.botContactT = (pick + 1) * BallPath::DT;
                p.botNoise = frand(-1, 1) * (frand() < lv.mistake ? BOT_MISTAKE_NOISE : lv.timingNoise);
                // De derecha (la pelota a su derecha, +X) salvo pegado a la pared
                float off = SWEET_DIST + frand(-1, 1) * lv.distNoise;
                bool reves = p.botContact.x - off < XL + 0.45f;
                if (simHuman()) {
                    p.botNoise = (frand(-1, 1) + frand(-1, 1) + frand(-1, 1)) * SIM_TIMING - SIM_LATE;
                    off = SWEET_DIST + frand(-1, 1) * SIM_PLACE;
                    p.simBack = false;
                    sim_.balls++;
                }
                if (p.guide && p.nCh > 0 && !ball_.drop) {  // hace de persona: va a su diana
                    p.botContact = p.ch[0].ball;
                    p.botContactT = p.ch[0].at - ballT_;
                    reves = p.ch[0].side < 0;
                }
                p.botStand = p.botContact + Vec3(reves ? off : -off, 0, 0);
                p.botStand.y = 0;
                // Tipo de golpe y mira según dónde están los rivales: dejada si están todos atrás, largo si están
                // todos delante, y hacia el lado contrario al que están
                bool vs = !cfg_.training;
                int rt = otherTeam(team(i));
                float minZ = 1e9f, maxZ = -1e9f, avgX = 0;
                for (int k = 0; k < teamSize(); k++) {
                    const Vec3& q = pl_[member(rt, k)].pel.pos;
                    minZ = fminf(minZ, q.z);
                    maxZ = fmaxf(maxZ, q.z);
                    avgX += q.x / teamSize();
                }
                float r = lv.risk;
                p.botType = SHOT_MID;
                if (vs && minZ > 21 && frand() < 0.5f * r) p.botType = SHOT_DROP;
                else if (vs && maxZ < 16 && frand() < 0.7f) p.botType = SHOT_LONG;
                else if (frand() < 0.3f) p.botType = frand() < 0.5f ? SHOT_LONG : SHOT_DROP;
                if (ball_.drop) p.botType = simHuman() ? rand() % 3 : frand() < 0.5f ? SHOT_MID : SHOT_LONG;
                float away = vs ? (avgX > 0.5f ? -1.0f : 1.0f) : (frand() < 0.5f ? -1.0f : 1.0f);
                p.botAim = away < 0 ? -0.4f - 1.3f * r * frand() : 0.25f + 0.6f * r * frand();
                if (ball_.drop) p.botAim = simHuman() ? frand(-1.0f, 1.0f) : frand(-0.5f, 0.5f);
#ifdef BOT_STATS
                if (i == 0 && !ball_.drop && frand() < 0.5f) p.botAim = frand(-1.0f, -0.7f), p.botType = frand() < 0.5f ? SHOT_MID : SHOT_LONG;
#endif
                p.botStrength = p.botType == SHOT_DROP ? frand(0.02f, 0.12f) : frand(0.45f, 0.75f + 0.25f * r);
            }
        }
        if (p.botPlanned) {
            p.botContactT -= dt;
            goal = ball_.drop ? pel.pos : p.botStand;
            // Lleva la mira con las "flechas" (a la velocidad de un jugador) adonde quiere; los botones del tipo de golpe
            float d = p.botAim - p.aimTarget;
            if (fabsf(d) > 0.01f) c.aimMove = clampv(d * 8.0f, -1.0f, 1.0f) * AIM_BOT_SPEED;
            c.type = p.botType;
            c.strength = p.botStrength;
            if (simHuman()) {
                c.strength = SIM_STRENGTH;
                if (SIM_LATE < 0.1f && SIM_PLACE > 0.3f && !p.simBack && p.botContactT <= p.botNoise + SIM_BACK_T) {
                    p.simBack = c.whip = true;  // la pala atrás: un pico flojo antes del golpe
                    c.strength = 0.1f;
                }
            }
            if (!p.botStarted && p.botContactT <= p.botNoise + 0.08f) {
                c.whipStart = true;
                p.botStarted = true;
            }
            if (p.botContactT <= p.botNoise && (!p.pending || p.helped())) {
#ifdef BOT_STATS
                if (i == 1 && flat(ball_.pos, pel.pos) < 2.0f) s_swung = true;
#endif
                c.whip = true;
                p.botPlanned = false;
                p.botDone = true;
                p.botContactT = 99;
            }
        }
    } else if (rally_ && !cfg_.training && !doubles_) {
        // Dejar sitio al otro: un poco apartado de por donde va la pelota
        goal = Vec3(ball_.pos.x > 0 ? -2.0f : 2.5f, 0, RECEIVE_Z);
    } else if (rally_ && doubles_ && mustTeam_ == team(i)) {
        // Binaka, le toca al compañero: a su sitio, pero sin meterse donde va a golpear él
        const Vec3& mate = pl_[teamHitter_].pel.pos;
        Vec3 d = goal - mate;
        d.y = 0;
        if (length(d) < 3.0f) goal = mate + Vec3(mate.x > 0 ? -3.0f : 3.0f, 0, 0);
        goal.x = clampv(goal.x, XL + 0.6f, XR - 0.3f);
    }
    // El stick que llevaría al objetivo
    Vec3 d = goal - pel.pos;
    d.y = 0;
    float len = length(d);
    float k = len > 0.05f ? fminf(len * 1.5f, 1.0f) * lv.speed / len : 0;
    c.mx = d.x * k;
    c.my = -d.z * k;
}

// Altura de los pies. La grada se sube corriendo, como si fuera llano: salta un poco antes de cada escalón para caer encima
void PalaScene::climb(Player& p, float dt) {
    Pelotari& pel = p.pel;
    const float here = court::floorY(pel.pos.x, pel.pos.z);
    const float ahead = court::floorY(fminf(pel.pos.x + pel.vel.x * CLIMB_LOOK_T, court::X1 - 0.4f), pel.pos.z + pel.vel.z * CLIMB_LOOK_T);
    const float up = fmaxf(here, ahead) - pel.pos.y;
    if (up > 0.15f) p.vy = fmaxf(p.vy, up / CLIMB_RISE_T + 0.5f * CLIMB_G * CLIMB_RISE_T);
    p.vy -= CLIMB_G * dt;
    pel.pos.y += p.vy * dt;
    if (pel.pos.y <= here && p.vy <= 0) {
        pel.pos.y = here;
        p.vy = 0;
    }
    pel.setAir(smooth01((pel.pos.y - here) / 0.3f));
    if (here > 0) {
        fronton_.dodge(pel.pos);
        if (!p.onStand && rally_) {
            p.onStand = true;
            fronton_.cheer(1.5f);
            audio::play(SFX_CLAP, 0.4f);
        }
    }
}

void PalaScene::updatePlayer(int i, float dt) {
    Player& p = pl_[i];
    Pelotari& pel = p.pel;
    bool canPlay = state_ == ST_SERVE || state_ == ST_RALLY || state_ == ST_POINT;
    if (p.remote) {
        followNet(i, dt);
    } else if (canPlay && !p.released && !(net_ && paused_ && !p.bot)) {
        if (p.bot || p.robot) updateBot(i, dt);
        else readHuman(i, dt);
        if (p.robot) p.ctl.side = ball_.pos.x < pel.pos.x ? -1 : 1, p.ctl.peakG = WHIP_FULL_G, p.ctl.claim = doubles_ && frand() < 0.02f;
    } else {
        p.ctl = Ctl();
    }
    const Ctl& c = p.ctl;

    // Moverse (solo el Nunchuk) y apuntar (flechas: la mira se queda donde se deja)
    Vec3 want(c.mx * PLAYER_SPEED, 0, -c.my * PLAYER_SPEED);
    bool aiming = canPlay && !p.remote && (c.aimNudge != 0 || c.aimMove != 0);
    if (aiming) {
        float before = p.aimTarget;
        p.aimTarget = clampv(p.aimTarget + c.aimNudge + c.aimMove * dt, AIM_MIN, AIM_MAX);
        if (c.aimNudge != 0 && p.aimTarget != before) audio::play(SFX_MOVE, p.bot ? 0.08f : 0.25f, 1.3f);
    }
    p.aim = approach(p.aim, p.aimTarget, AIM_RATE, dt);
    p.aimGlow = approach(p.aimGlow, aiming ? 1.0f : 0.0f, aiming ? 14.0f : 2.5f, dt);
    if (state_ == ST_SERVE && server_ == i) want = Vec3(want.x, 0, 0);  // al sacar, solo de lado
    if (!p.remote) pel.vel = approachv(pel.vel, want, PLAYER_ACCEL, dt);
    if (canPlay && !p.remote) {
        // (la A con la que se salta la intro no saca: hace falta otra pulsación)
        if (state_ == ST_SERVE && server_ == i && c.aDown && (!net_ || (myTurn(i) && !nWait_)) && stateT_ > 0.3f && serveT_ < 0) {
            serveT_ = 0;
            served_ = served_ || !p.bot;
            serveAt_ = Vec3(pel.pos.x, 0, pel.pos.z - SERVE_RUN_D);
            p.guideDone = false;
            audio::play(SFX_MOVE, 0.4f, 1.2f);
            if (net_) netServe(i);
        }
        if (servingNow(i)) {
            // Carrerilla desde la raya 7: arranca, bota la pelota sin pararse y llega frenando al sitio del golpe
            if (!net_) serveT_ += dt;  // (online sale del reloj común)
            const float run = serveT_ < SERVE_RUN_T ? fminf(serveT_ / 0.25f, 1.0f) : clampv(1.0f - (serveT_ - SERVE_RUN_T) / SERVE_HIT_T, 0.0f, 1.0f);
            pel.vel = Vec3(0, 0, -SERVE_RUN_V * run);
            if (net_) netDrop(i);
            else if (state_ == ST_SERVE && serveT_ >= SERVE_RUN_T) startDrop(i);
        }
        if (c.whipStart && !p.pending && !(p.helped() && ball_.needFrontis) && rally_ && mustTeam_ == team(i) && ball_.live) {
            int side = ball_.pos.x < pel.pos.x ? -1 : 1;
            swing(i, side, ball_.pos.y, p.bot ? 0.09f : WHIP_TO_HIT, fmaxf(c.strength, 0.5f));  // la pala ya va hacia la pelota
            audio::play(SFX_WHOOSH, 0.3f, frand(1.15f, 1.3f), clampv(pel.pos.x / 6.0f, -1.0f, 1.0f));
        }
        if (c.claim) claim(i);
        if (c.whip) tryHit(i);
    }

    // Golpe que llegó pronto: la pelota llega ahora a su lado
    if (p.pending) {
        p.pendingT -= dt;
        // El paso que le falta para llegar bien (solo a las personas: la CPU ya se coloca)
        if (p.helped() && p.pendingT > 0) {
            Vec3 to = p.pendingHit.at + Vec3(p.pendingHit.at.x < pel.pos.x ? SWEET_DIST : -SWEET_DIST, 0, 0) - pel.pos;
            to.y = 0;
            const float len = length(to);
            if (len > 0.05f) pel.pos += to * (fminf(len, STEP_IN_SPEED * dt) / len);
        }
        if (p.pendingT <= 0) {
            p.pending = false;
            if (!net_ && rally_ && mustTeam_ == team(i) && ball_.hittable()) doHit(i, p.pendingHit);  // (online ya está apuntado: netHit)
        }
    }

    pel.pos += pel.vel * dt;
    pel.pos.x = clampv(pel.pos.x, XL + 0.35f, court::X1 - 0.4f);
    pel.pos.z = clampv(pel.pos.z, 1.5f, COURT_LEN + 3.0f);
    if (pel.pos.z < court::Z0 + 0.3f) {  // el bloque de junto al frontis tiene barandilla: por ahí no se sube
        if (pel.pos.y > 0.1f) pel.pos.z = court::Z0 + 0.3f;
        else pel.pos.x = fminf(pel.pos.x, court::X0 - 0.4f);
    }
    climb(p, dt);

    // La pelota en la mano hasta que la bota
    pel.carryBall(state_ == ST_SERVE && server_ == i ? clampv((serveT_ - SERVE_RUN_T + 0.3f) / 0.3f, 0.0f, 1.0f) : -1.0f);

    // Preparar la pala cuando le toca y la pelota viene
    if (rally_ && mustTeam_ == team(i) && (!p.bot || teamHitter_ == i) && !ball_.needFrontis) {
        int side = ball_.pos.x < pel.pos.x ? -1 : 1;
        float near = 1.0f - smooth01((length(ball_.pos - pel.pos) - 2.5f) / 9.0f);
        pel.prepare(side, ball_.pos.y, ball_.vel.z > 0 || ball_.drop ? near : 0);
    } else {
        pel.prepare(1, 1.2f, servingNow(i) ? smooth01(serveT_ / SERVE_RUN_T) : 0);
    }
    pel.update(dt);
    p.wrongT = fmaxf(0.0f, p.wrongT - dt);
    p.claimT = fmaxf(0.0f, p.claimT - dt);

    // Estela de la pala mientras golpea (posiciones del frame anterior, en el mundo)
    if (pel.swinging()) {
        memmove(p.swTip + 1, p.swTip, sizeof(Vec3) * (SWOOSH_N - 1));
        memmove(p.swMid + 1, p.swMid, sizeof(Vec3) * (SWOOSH_N - 1));
        p.swTip[0] = pel.palaTip();
        p.swMid[0] = pel.palaCenter();
        p.swN = p.swN < SWOOSH_N ? p.swN + 1 : SWOOSH_N;
    } else if (p.swN > 0) {
        p.swN--;
    }
}

// La fiesta (game/party): delante de la grada, que se ve llena detrás. Se entra con la pantalla en negro
void PalaScene::startVictory() {
    state_ = ST_FINISH;
    stateT_ = 0;
    ball_.live = false;
    numLabels_ = 0;
    const float z = COURT_LEN * 0.36f;
    victory_.begin(Vec3(XR + SIDE_W - 2.9f, 0, z), -PI / 2);
    for (int i = 0; i < n_; i++) victory_.add(Appearance::from(*pl_[i].prof), team(i) == leader());
    victory_.start();
    fronton_.party(z);
}

void PalaScene::enterResults() {
    state_ = ST_RESULTS;
    stateT_ = 0;
    resultsT_ = 0;
    resultsMenu_ = ui::ListMenu();
    resultsMenu_.count = 2;
    resultsMenu_.horizontal = true;
    victory_.showResults();
    audio::play(SFX_CHEER, 0.4f);
}

void PalaScene::tick(float dt) {
    time_ += dt;
    u32 downAll = input::allDown();
    if (net_ && !netTick(dt, downAll)) return;

    if (!net_ && paused_ && sure_.open) {
        int r = sure_.update(dt, downAll);
        if (r == 1) (sure_.action == 2 ? scenes::goMatch(makePalaScene, cfg_) : scenes::go(makeMainMenu()));
        return;
    }
    if (!net_ && paused_) {
        int r = pauseMenu_.update(dt, downAll);
        // En la lehiaketa, volver a empezar o salir pide confirmación (se pierde la partida)
        if ((r == 2 || r == 3) && !cfg_.training) {
            sure_.ask(r);
            return;
        }
        if (r == 0 || r == -2 || (downAll & WPAD_BUTTON_PLUS)) paused_ = false;
        else if (r == 1) {
            paused_ = false;  // repasar los controles a mitad de partido
            showHowTo_ = true;
            howTo_.start();
        }
        else if (r == 2) scenes::goMatch(makePalaScene, cfg_);
        else if (r == 3) scenes::go(makeMainMenu());
        return;
    }
    if (showHowTo_) {
        if (howTo_.update(dt, downAll)) {
            showHowTo_ = false;
            if (!save::data().settings.seenHowTo[1]) {
                save::data().settings.seenHowTo[1] = 1;
                save::write();
            }
        }
        fronton_.update(dt);
        return;
    }
    if (!net_ && state_ != ST_RESULTS && !cfg_.demo && (downAll & WPAD_BUTTON_PLUS)) {
        paused_ = true;
        pauseMenu_ = ui::ListMenu();
        pauseMenu_.count = 4;
        input::stopRumble();
        audio::play(SFX_OK, 0.6f);
        return;
    }
    // Sin Nunchuk no se juega: todo quieto hasta que se conecte
    // Sin el Wii Remote de un humano, o sin Nunchuk, no se juega: todo quieto hasta que se conecte
    if (state_ != ST_RESULTS && (missing() || needsNunchuk()) && !(net_ && state_ == ST_FINISH)) {
        input::stopRumble();
        // (online no se llega aquí con dt: el reloj común ya está parado para todos)
        // Mientras falte el Nunchuk, cada 3 s se reinicia ese mando sin IR por si lo acaban de enchufar
        waitNunchuk_ += dt;
        if (needsNunchuk() && waitNunchuk_ > 3.0f) {
            waitNunchuk_ = 0;
            for (int i = 0; i < n_; i++)
                if (!pl_[i].bot && !pl_[i].remote && !input::pad(padFor(pl_[i])).nunchuk) input::refreshExpansion(padFor(pl_[i]));
        }
        return;
    }
    waitNunchuk_ = 0;

    if (hitstop_ > 0) {
        hitstop_ -= dt;
        return;
    }

    if (net_ && dt <= 0) return;  // reloj parado: falta alguien
    stateT_ += dt;
    if (net_ && !matchOver()) stateT_ = (s32)(tick_ - stateTick_) / (float)online::TICKS;
    victory_.update(dt);
    switch (state_) {
        case ST_INTRO:
            if (stateT_ > PALA_INTRO_T || (!net_ && stateT_ > 0.6f && (downAll & WPAD_BUTTON_A))) {
                state_ = ST_SERVE;
                stateT_ = 0;
                stateTick_ += (u32)(PALA_INTRO_T * online::TICKS);
                audio::play(SFX_BELL, 0.5f);
            }
            break;
        case ST_SERVE:
        case ST_RALLY:
            break;
        case ST_POINT:
            if (stateT_ > POINT_T) {
                if (matchOver()) {
                    startVictory();
                } else {
                    resetPositions();
                    state_ = ST_SERVE;
                    stateT_ = 0;
                    stateTick_ += (u32)(POINT_T * online::TICKS);
                    resetTick_ = stateTick_;
                }
            }
            break;
        case ST_FINISH:
            if (stateT_ > PARTY_TIME || (stateT_ > 1.2f && (downAll & WPAD_BUTTON_A))) enterResults();
            break;
        case ST_RESULTS:
            resultsT_ += dt;
            if (resultsT_ > 0.8f) {
                int r = resultsMenu_.update(dt, downAll);
#ifdef ONLINE_AUTO
                if (net_ && resultsT_ > 2.0f && !scenes::transitioning()) r = 0;
#endif
                if (r == 0 && net_) scenes::go(makeOnlineScene());  // a la sala, con los mismos
                else if (r == 0) scenes::goMatch(makePalaScene, cfg_);
                else if (r == 1 || r == -2) scenes::go(makeMainMenu());
            }
            break;
    }

    // Pelota: física, reglas, historial (para los golpes tardíos) y estela
    if (net_) netAdvance();
    if (ball_.live) {
        if (!net_) {
            BallEvent ev[8];
            int k = ball_.step(dt, ev, 8);
            ballT_ += dt;
            sinceBounce_ += dt;
            for (int e = 0; e < k; e++) onBallEvent(ev[e]);
        }
        histAcc_ += dt;
        while (histAcc_ >= HIST_DT) {
            histAcc_ -= HIST_DT;
            histHead_ = (histHead_ + 1) % HIST_N;
            hist_[histHead_] = ball_.pos;
            histOk_[histHead_] = rally_ && ball_.hittable();
            histBnc_[histHead_] = (unsigned char)clampv(ball_.bounces, 0, 9);
            histSince_[histHead_] = sinceBounce_;
        }
        path_.predict(ball_, 3.0f, sinceBounce_);
        memmove(trail_ + 1, trail_, sizeof(Vec3) * (TRAIL_N - 1));
        ballOff_ = ballOff_ * expf(-ONLINE_SMOOTH * dt);
        trail_[0] = seenBall();
        trailN_ = trailN_ < TRAIL_N ? trailN_ + 1 : TRAIL_N;
        if (!rally_ && state_ == ST_POINT && stateT_ > 1.6f) ball_.live = false;
    } else {
        path_.n = 0;
        path_.landing = -1;
        for (bool& ok : histOk_) ok = false;
    }

    for (int i = 0; i < n_; i++) updatePlayer(i, dt);
    if (net_) sendPoses(dt);
    // No se atraviesan: cada uno se aparta la mitad
    for (int a = 0; a < n_; a++)
        for (int b = a + 1; b < n_; b++) {
            Vec3 d = pl_[b].pel.pos - pl_[a].pel.pos;
            d.y = 0;
            float len = length(d);
            if (len < PLAYER_GAP) {
                Vec3 dir = len > 0.01f ? d * (1.0f / len) : Vec3(1, 0, 0);
                Vec3 push = dir * ((PLAYER_GAP - len) * 0.5f);
                if (!pl_[a].remote) pl_[a].pel.pos -= push;
                if (!pl_[b].remote) pl_[b].pel.pos += push;
            }
        }
    for (int i = 0; i < n_; i++) {
        updateGuide(i, dt);
        updateAimHeight(i, dt);
    }
    if (simHuman()) simWatch();
    fronton_.update(dt);
    for (int i = 0; i < numLabels_; i++) labels_[i].t += dt;
    while (numLabels_ > 0 && labels_[0].t > 1.3f) {
        memmove(labels_, labels_ + 1, sizeof(FloatLabel) * (numLabels_ - 1));
        numLabels_--;
    }
    for (Fx& f : fx_) f.t += dt;
    shake_ = approach(shake_, 0, 10, dt);
    updateCamera(dt);
}

// ¿Cabe el punto q en la pantalla con la cámara en `eye` mirando a lo largo de -dir?
bool PalaScene::inView(const Vec3& eye, const Vec3& q, float margin) const {
    // La cámara mira a target + CAM_LOOK_UP: su dirección real depende de la distancia (aproximada con la del objetivo)
    Vec3 dir = normalize(Vec3(CAM_DIR_X, CAM_DIR_Y, CAM_DIR_Z));
    Vec3 f = normalize(-dir * camDistTry_ + Vec3(0, CAM_LOOK_UP, 0));
    Vec3 v = q - eye;
    float z = dot(v, f);
    if (z < 1.0f) return false;
    Vec3 right = normalize(cross(f, Vec3(0, 1, 0)));
    Vec3 up = cross(right, f);
    float t = tanf(camFovTry_ * 0.5f * DEG) * margin;
    float aspect = gfx::widescreen() ? 16.0f / 9.0f : 4.0f / 3.0f;
    return fabsf(dot(v, up) / z) < t && fabsf(dot(v, right) / z) < t * aspect;
}

void PalaScene::updateCamera(float dt) {
    // Isométrica fija desde atrás a la derecha. Mira a la pelota y al pelotari que tiene que golpear; se acerca cuando
    // la pelota está junto al frontis y se aleja con ella, pero sin dejar nunca fuera a ese pelotari
    const Vec3 dir = normalize(Vec3(CAM_DIR_X, CAM_DIR_Y, CAM_DIR_Z));
    // (tras un tanto, server_ ya es del equipo que lo ha ganado)
    int focus = rally_ ? teamHitter_ : server_;
    const Vec3 me = pl_[focus].pel.pos + Vec3(0, 0.9f, 0);
    Vec3 ball = ball_.live ? seenBall() : me + Vec3(0.4f, 0.2f, -1.5f);
    ball.y = clampv(ball.y, 0.0f, 4.0f);
    Vec3 spot;
    const float outX = rally_ && ball_.bounces < 2 && hitSpot(focus, spot) ? fmaxf(CAM_OUT_X, spot.x - XR) : CAM_OUT_X;  // salvo si se le puede dar allí
    ball.x = fminf(ball.x, XR + outX);  // la que se va por la derecha no se persigue: acabaría entre los árboles
    // Tras el tanto la pelota está muerta: la cámara se queda con el pelotari
    bool deadBall = state_ == ST_POINT || !ball_.live;
    Vec3 target = lerpv(me, ball, deadBall ? 0.15f : CAM_BALL_WEIGHT);
    // Dónde se le va a dar a la pelota (el sitio de la guía del suelo, a los dos lados, y la pelota a esa altura):
    // siempre a la vista, con margen de sobra (CAM_HIT_MARGIN). Si no cabe alejándose (una pelota larga queda casi
    // debajo de la cámara), el objetivo se va acercando a ese sitio y, al final, deja de exigir que se vea la pelota
    // Y la segunda diana de una persona, si cabe: para eso se enseña, para poder elegirla
    bool hitKnown = false, needGhost = false;
    Vec3 hitBall, hitStand, ghostBall;
#ifndef CAM_OLD
    if (rally_ && !deadBall) {
#else
    if (false) {  // prueba: la cámara de antes
#endif
        if (hitSpot(focus, hitBall)) {
            hitKnown = true;
            hitBall.x = fminf(hitBall.x, XR + HIT_OUT_X);
            hitStand = Vec3(hitBall.x, court::floorY(hitBall.x - SWEET_DIST, hitBall.z), hitBall.z);
            const Player& f = pl_[focus];
            needGhost = f.nCh == 2 && !ball_.drop && !f.guideDone && !f.pending && !(f.guideTry == 1 && f.firstGone);
            if (needGhost) ghostBall = f.ch[1 - f.guideTry].stand;
        }
    }
    float zk = clampv(ball.z / COURT_LEN, 0.0f, 1.0f);
    float dist0 = lerpf(CAM_DIST_NEAR, CAM_DIST_FAR, smooth01(zk));
    if (state_ == ST_SERVE || (state_ == ST_RALLY && ball_.drop)) dist0 = CAM_DIST_NEAR + 1.0f;
    // Que quepan el que golpea (pies y cabeza), la pelota y los humanos: primero se abre el ángulo, luego se aleja
    auto fits = [&](const Vec3& tg, float& dist, float& fov, bool needBall) {
        dist = dist0;
        fov = CAM_FOV;
        for (int k = 0; k < 60; k++) {
            Vec3 eye = tg + dir * dist;
            camDistTry_ = dist;
            camFovTry_ = fov;
            bool ok = inView(eye, pl_[focus].pel.pos) && inView(eye, pl_[focus].pel.pos + Vec3(0, 1.7f, 0)) &&
                      (!needBall || deadBall || inView(eye, ball));
            if (hitKnown)
                for (int s = -1; s <= 1; s += 2)  // a los dos lados (derecha y revés) y la pelota encima
                    ok = ok && inView(eye, hitStand + Vec3(s * SWEET_DIST, 0, 0), CAM_HIT_MARGIN) &&
                         inView(eye, hitBall + Vec3(s * SWEET_DIST, 0.3f, 0), CAM_HIT_MARGIN);
            if (needGhost) ok = ok && inView(eye, ghostBall + Vec3(-GUIDE_R * 0.6f, 0, 0)) && inView(eye, ghostBall + Vec3(GUIDE_R * 0.6f, 0, 0));
            // Los humanos siempre; al sacar, los dos (que se vea al que resta)
            for (int i = 0; i < n_; i++)
                if (!pl_[i].bot || pl_[i].guide || state_ == ST_SERVE)
                    ok = ok && inView(eye, pl_[i].pel.pos) && inView(eye, pl_[i].pel.pos + Vec3(0, 1.7f, 0));
            if (ok) return true;
            if (dist >= CAM_DIST_MAX) return false;
            if (fov < CAM_FOV_MAX) fov += 2.0f;
            else dist += 0.5f;
        }
        return false;
    };
    float dist = dist0, fov = CAM_FOV;
    if (!hitKnown) fits(target, dist, fov, true);
    else {
        // (peso hacia el sitio del golpe, ¿hace falta ver la pelota?)
        const float W[] = {CAM_HIT_WEIGHT, 0.5f, 0.5f, 0.7f, 0.9f};
        const bool B[] = {true, true, false, false, false};
        Vec3 base = target;
        bool done = false;
        if (needGhost) {
            // Con las dos dianas dentro; si hace falta, sin la pelota (su camino y su marca de bote siguen a la vista)
            const Vec3 mid = lerpv(hitBall, ghostBall, 0.5f);
            const float G[] = {0.3f, 0.6f, 0.6f, 0.85f, 1.0f};
            const bool GB[] = {true, true, false, false, false};
            for (int pass = 0; pass < 5 && !done; pass++) {
                target = lerpv(base, mid, G[pass]);
                done = fits(target, dist, fov, GB[pass]);
            }
            if (!done) needGhost = false;
        }
        for (int pass = 0; pass < 5 && !done; pass++) {
            target = lerpv(base, hitBall, W[pass]);
            if (fits(target, dist, fov, B[pass])) break;
        }
    }
    if (state_ == ST_INTRO) {
        // la presentación la hace draw(); aquí la cámara ya espera en su sitio de juego
        camTarget_ = target;
        camDist_ = dist;
        camFov_ = fov;
        return;
    }
    camTarget_ = approachv(camTarget_, target, CAM_RATE, dt);
    camDist_ = approach(camDist_, dist, CAM_RATE * 0.8f, dt);
    camFov_ = approach(camFov_, state_ == ST_INTRO ? CAM_FOV : fov, CAM_RATE, dt);
}

void PalaScene::draw() {
    World& world = sharedWorld();
    gfx::begin2D();
    world.drawSky();
    Camera cam;
    Vec3 jitter(frand(-1, 1) * shake_, frand(-1, 1) * shake_, frand(-1, 1) * shake_);
    Vec3 dir = normalize(Vec3(CAM_DIR_X, CAM_DIR_Y, CAM_DIR_Z));
    cam.eye = camTarget_ + dir * camDist_ + jitter;
    cam.target = camTarget_ + Vec3(0, CAM_LOOK_UP, 0) + jitter * 0.5f;
    cam.fov = camFov_;
    if (victory_.active()) victory_.camera(cam);
    if (state_ == ST_INTRO && !cfg_.demo) {
        // Presentación (estilo Resort): el frontón de Urteta desde lo alto de las gradas, junto a las columnas, mirando
        // al frontis con el tejado de madera encima; de ahí baja a la cancha
        float a = smooth01(stateT_ / PALA_INTRO_T), k = smooth01((stateT_ - 1.3f) / (PALA_INTRO_T - 1.4f));
        Vec3 e0 = lerpv(Vec3(XR + SIDE_W + 1.0f, 3.7f, 27.0f), Vec3(XR + SIDE_W + 0.6f, 4.1f, 21.0f), a), t0(-2.0f, 6.2f, 1.0f);
        cam.eye = lerpv(e0, cam.eye, k);
        cam.target = lerpv(t0, cam.target, k);
        cam.fov = lerpf(52.0f, camFov_, k);
    }
    cam.zfar = 400;
    gfx::begin3D(cam);
    camEyeDraw_ = cam.eye;
    camTargetDraw_ = cam.target;
    camFovDraw_ = cam.fov;
    gfx::setFog(true, 70.0f, 260.0f, World::HORIZON);
    fronton_.draw();
    fronton_.drawColumns(cam.eye);
    gfx::setFog(false);
    world.drawClouds();  // sin niebla: están más lejos de donde se cierra

    if (victory_.active()) {
        victory_.draw(world);
        gfx::begin2D();
        victory_.drawConfetti();
        if (state_ == ST_RESULTS) {
            drawResults();
        } else {
            char name[48], buf[64];
            teamName(leader(), name, sizeof(name));
            snprintf(buf, sizeof(buf), "%s: %s!", doubles_ ? txt::WINNERS : txt::WINNER, name);
            victory_.drawTitle(buf);
            if (paused_) drawPause();
            if (paused_) sure_.draw(sure_.action == 2 ? txt::SURE_RESTART : txt::SURE_QUIT);
            if (int m = missing()) {
                snprintf(buf, sizeof(buf), txt::CONNECT_REMOTE, m);
                drawConnectOverlay(buf, txt::REMOTE_LOST);
            } else if (needsNunchuk()) {
                drawConnectOverlay(txt::CONNECT_NUNCHUK, txt::NUNCHUK_NEEDED);
            }
        }
        ui::fade(victory_.cut());
        return;
    }

    for (int i = 0; i < n_; i++) world.drawShadow(Vec3(pl_[i].pel.pos.x, court::floorY(pl_[i].pel.pos.x, pl_[i].pel.pos.z), pl_[i].pel.pos.z), 0.36f, 0.36f);
    if (ball_.live) {
        const Vec3 b = seenBall();
        world.drawShadow(Vec3(b.x, court::floorY(b.x, b.z), b.z), 0.1f, 0.1f);
    }
    drawGuides();
    drawLanding();
    for (int i = 0; i < n_; i++) pl_[i].pel.draw();
    static Mesh ballMesh, ghostMesh;
    if (!ballMesh.valid()) {
        MeshBuilder b;
        b.sphere(Vec3(), Vec3(1, 1, 1), rgba(0xF6, 0xF4, 0xEC), 14, 10);
        b.build(ballMesh);
        b.clear();
        b.sphere(Vec3(), Vec3(1, 1, 1), rgba(0xFF, 0xFF, 0xFF, 70), 10, 6);
        b.build(ghostMesh);
    }
    if (ball_.live) {
        // Estela: bolas cada vez más pequeñas y transparentes
        gfx::setBlend(true);
        gfx::setDepth(true, false);
        gfx::setLighting(false);
        const float ballR = atLeastPx(seenBall(), BALL_DRAW_R, BALL_MIN_PX);
        for (int k = 2; k < trailN_; k += 1)
            gfx::drawMesh(ghostMesh, Xf().translate(trail_[k]).scale(ballR * (1.0f - k / (float)TRAIL_N * 0.7f)));
        gfx::setLighting(true);
        gfx::setDepth(true, true);
        gfx::setBlend(false);
        gfx::drawMesh(ballMesh, Xf().translate(seenBall()).scale(ballR));
    } else if (state_ == ST_SERVE) {
        const Vec3 at = pl_[server_].pel.ballHand();
        gfx::drawMesh(ballMesh, Xf().translate(at).scale(atLeastPx(at, BALL_DRAW_R, BALL_MIN_PX)));
    }

    gfx::begin2D();
    if (showHowTo_) {
        howTo_.draw();
        return;
    }
    fronton_.drawLabels();
    drawEffects2D();
    if (cfg_.demo) return;
    drawHud();
    if (state_ == ST_POINT && matchOver()) ui::fade(smooth01((stateT_ - (POINT_T - 0.25f)) / 0.2f));  // corte a la fiesta
    if (paused_) drawPause();
    if (paused_) sure_.draw(sure_.action == 2 ? txt::SURE_RESTART : txt::SURE_QUIT);
}

// Guía en el suelo (3D, debajo de los pelotaris): el anillo del sitio con el color del jugador (relleno cuando está
// en su sitio), el anillo blanco que se va cerrando sobre él hasta el momento de golpear, y un destello al cerrarse
// Dónde va a caer la pelota: una marca con una sombra que crece y la llena justo al botar y, si viene para una persona,
// el camino a puntos desde el frontis (los puntos están quietos y la pelota se los va comiendo)
void PalaScene::drawLanding() {
    if (!SHOW_LANDING || save::data().settings.hideLanding || !rally_ || !ball_.live || path_.landing < 0) return;
    static Mesh ring, disc, dot;
    if (!ring.valid()) {
        MeshBuilder b;
        const int N = 32;
        for (int pass = 0; pass < 2; pass++) {
            const float in = pass ? 0.0f : 0.8f;
            for (int i = 0; i < N; i++) {
                float a0 = i * 2 * PI / N, a1 = (i + 1) * 2 * PI / N;
                Vec3 i0(cosf(a0) * in, 0, sinf(a0) * in), o0(cosf(a0), 0, sinf(a0));
                Vec3 i1(cosf(a1) * in, 0, sinf(a1) * in), o1(cosf(a1), 0, sinf(a1));
                b.tri(i0, o0, o1, UI_WHITE, Vec3(0, 1, 0));
                if (!pass) b.tri(i0, o1, i1, UI_WHITE, Vec3(0, 1, 0));
            }
            b.build(pass ? disc : ring);
            b.clear();
        }
        b.sphere(Vec3(), Vec3(1, 1, 1), UI_WHITE, 8, 5);
        b.build(dot);
    }
    const Color dark = rgba(0x10, 0x24, 0x48);
    const Vec3& l = path_.land;
    const float r = atLeastPx(l, LAND_R, LAND_MIN_PX);
    const float left = path_.landing * BallPath::DT, fill = 1.0f - clampv(left / LAND_FILL_T, 0.0f, 1.0f);
    gfx::setLighting(false);
    gfx::setBlend(true);
    gfx::setDepth(true, false);
    auto flat = [&](const Mesh& m, float y, float radius, Color c) {
        gfx::setTint(c);
        gfx::drawMesh(m, Xf().translate(Vec3(l.x, l.y - BALL_R + y, l.z)).scale(radius));
    };
    flat(disc, 0.040f, r * 1.14f, withAlpha(dark, 0.45f));
    flat(ring, 0.043f, r, UI_WHITE);
    flat(disc, 0.046f, r * 0.8f * lerpf(0.25f, 1.0f, fill), withAlpha(dark, 0.9f));

    bool mine = false;
    for (int i = 0; i < n_; i++) mine = mine || (pl_[i].guide && mustTeam_ == team(i));
    if (mine) {
        int wall = 0;  // el instante en que toca el frontis: el camino empieza ahí
        for (int k = 1; k < path_.landing; k++)
            if (path_.p[k].z < path_.p[wall].z) wall = k;
        for (int j = 1; j <= ARC_DOTS; j++) {
            const int k = path_.landing - j * ARC_STEP;
            if (k <= wall + 2) break;
            const Vec3& p = path_.p[k];
            const float a = lerpf(1.0f, 0.5f, j / (float)ARC_DOTS), d = atLeastPx(p, ARC_R, ARC_MIN_PX);
            gfx::setTint(withAlpha(dark, 0.55f * a));
            gfx::drawMesh(dot, Xf().translate(p).scale(d * 1.5f));
            gfx::setTint(withAlpha(UI_WHITE, a));
            gfx::drawMesh(dot, Xf().translate(p).scale(d));
        }
    }
    gfx::setTint(0xFFFFFFFF);
    gfx::setDepth(true, true);
    gfx::setBlend(false);
    gfx::setLighting(true);
}

void PalaScene::drawGuides() {
    static Mesh zone[ZONES], edge, thin;
    if (!thin.valid()) {
        auto annulus = [](Mesh& m, float inner) {
            MeshBuilder b;
            const int N = 40;
            for (int k = 0; k < N; k++) {
                float a0 = k * 2 * PI / N, a1 = (k + 1) * 2 * PI / N;
                Vec3 i0(cosf(a0) * inner, 0, sinf(a0) * inner), o0(cosf(a0), 0, sinf(a0));
                Vec3 i1(cosf(a1) * inner, 0, sinf(a1) * inner), o1(cosf(a1), 0, sinf(a1));
                b.tri(i0, o0, o1, UI_WHITE, Vec3(0, 1, 0));
                b.tri(i0, o1, i1, UI_WHITE, Vec3(0, 1, 0));
            }
            b.build(m);
        };
        for (int z = 0; z < ZONES; z++) annulus(zone[z], z ? ZONE_T[z - 1] / ZONE_T[z] : 0.0f);
        annulus(edge, 0.955f);
        annulus(thin, 0.86f);
    }
    bool any = false;
    for (int i = 0; i < n_; i++) any = any || pl_[i].guideA > 0.01f || pl_[i].ghostA > 0.01f || pl_[i].guideFlash < 0.4f;
    if (!any) return;
    gfx::setLighting(false);
    gfx::setBlend(true);
    gfx::setDepth(false, false);  // la diana se ve siempre: ni la escalinata del fondo ni la grada la tapan (los pelotaris van encima)
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        const Vec3 at(p.guideAt.x, p.guideAt.y + 0.025f, p.guideAt.z);
        const float a = p.guideA;
        if (p.ghostA > 0.01f) {
            // La otra ocasión, a media opacidad y sin anillo del momento: para saber ya dónde será y elegir
            const Vec3 g(p.ghostAt.x, p.ghostAt.y + 0.015f, p.ghostAt.z);
            for (int z = 0; z < ZONES; z++) {
                gfx::setTint(withAlpha(ZONE_COL[z], p.ghostA));
                gfx::drawMesh(zone[z], Xf().translate(g).scale(GUIDE_R * ZONE_T[z]));
            }
            gfx::setTint(withAlpha(WII_P_COLORS[p.col], fminf(1.0f, p.ghostA * 1.6f)));
            gfx::drawMesh(edge, Xf().translate(g).scale(GUIDE_R * 1.05f));
        }
        if (a > 0.01f) {
            // El momento: el radio del anillo dice cuánto falta, y la zona por la que pasa, cómo saldría el golpe ahora
            const float t = p.guideT - GUIDE_LEAD, win = t > 0 ? p.assist->early : p.assist->late;
            const float k = fabsf(t) / win;
            const float r = k <= 1 ? k : lerpf(1.0f, GUIDE_CLOSE_R, clampv((t - win) / (GUIDE_CLOSE_T - win), 0.0f, 1.0f));
            int now = ZONES;
            for (int z = ZONES - 1; z >= 0; z--)
                if (k <= ZONE_T[z]) now = z;
            for (int z = 0; z < ZONES; z++) {
                gfx::setTint(withAlpha(z == now ? mixColor(ZONE_COL[z], UI_WHITE, 0.25f) : ZONE_COL[z], (z == now ? 1.0f : 0.8f) * a));
                gfx::drawMesh(zone[z], Xf().translate(at).scale(GUIDE_R * ZONE_T[z]));
            }
            // Borde del color del jugador (binaka: de quién es la diana)
            gfx::setTint(withAlpha(p.guideHere ? UI_WHITE : WII_P_COLORS[p.col], a));
            gfx::drawMesh(edge, Xf().translate(at + Vec3(0, 0.003f, 0)).scale(GUIDE_R * 1.05f));
            if (t < GUIDE_CLOSE_T) {
                const float R = GUIDE_R * fmaxf(r, 0.06f);
                gfx::setTint(withAlpha(rgba(0x18, 0x24, 0x38), 0.6f * a));
                gfx::drawMesh(thin, Xf().translate(at + Vec3(0, 0.006f, 0)).scale(R * 1.06f));
                gfx::setTint(withAlpha(UI_WHITE, a));
                gfx::drawMesh(thin, Xf().translate(at + Vec3(0, 0.009f, 0)).scale(R));
            }
        }
        if (p.guideFlash < 0.4f) {
            // Al golpear: un anillo del color de la zona conseguida
            const float k = p.guideFlash / 0.4f;
            gfx::setTint(withAlpha(p.guideCol, 0.95f * (1 - k)));
            gfx::drawMesh(thin, Xf().translate(Vec3(p.flashAt.x, p.flashAt.y + 0.037f, p.flashAt.z)).scale(GUIDE_R * (0.4f + 1.1f * easeOutCubic(k))));
        }
    }
    gfx::setTint(0xFFFFFFFF);
    gfx::setDepth(true, true);
    gfx::setBlend(false);
    gfx::setLighting(true);
}

// Efectos en 2D sobre la escena: estela de la pala, anillos en el frontis, chispas del golpe y la mira
void PalaScene::drawEffects2D() {
#ifdef SIM_SHOTS
    // Prueba (escena 24): SIM_SHOTS golpes al azar por toda la cancha, juzgados con las reglas; ninguno puede ser malo
    static int nShots = 0, nBad = 0, nMoved = 0, nBack = 0, nSide = 0, nWild = 0;
    static float maxZ = 0, maxStand = 0, inMove = 0;
    static int inBad = 0, inTries = 0, inTriesMax = 0, inN = 0;
    static char inLast[80] = "";
    static int nUp = 0, nRun = 0, nOn = 0;
    static int nStand = 0, nLegal = 0;  // golpes buenos y cuántas de sus dianas no caben antes de la grada
    for (int m = 0; m < 6 && nShots < SIM_SHOTS; m++, nShots++) {
        const int type = rand() % 3;
        const float st = frand(0.0f, 1.0f);
        const Vec3 P(frand(-4.6f, 4.9f), frand(0.25f, 2.2f), frand(1.5f, 33.0f));
        const float u0 = -2.0f + 0.5f * (rand() % 7);
        float u = u0;
        Ball b;
        b.live = b.needFrontis = true;
        b.pos = P;
        b.vel = safeShot(P, u, lerpf(SHOT_SPEED[type][0], SHOT_SPEED[type][1], st) * frand(1.0f, 1.0f + RALLY_MAX), shotDepth(type, st, false));
        nMoved += u != u0;
        bool good = true, done = false;
        for (int k = 0; k < 400 && !done; k++) {
            BallEvent ev[8];
            const int ne = b.step(1.0f / 60, ev, 8);
            for (int e = 0; e < ne && !done; e++) {
                if (ev[e].type == BE_FRONTIS && ev[e].first) good &= ev[e].at.y >= CHAPA_H && ev[e].at.y <= TOP_LINE;
                if (ev[e].type == BE_BACK && ev[e].before == false) good = false, done = true;
                if (ev[e].type == BE_FLOOR) {
                    done = true;
                    good &= !ev[e].before && ev[e].at.z <= COURT_LEN;
                    nSide += ev[e].at.x > XR;
                    maxZ = fmaxf(maxZ, ev[e].at.z);
                    nBack += ev[e].at.z > 27;
                    if (ev[e].at.x <= XR && good) {
                        // Dónde se pondría el que resta: el sitio normal y lo más a la derecha que se le puede dar
                        BallPath path;
                        path.predict(b, 3.0f);
                        float far = -99;
                        bool first = false;
                        for (int q = 0; q < path.n && path.bnc[q] <= 1; q++) {
                            const Vec3& w = path.p[q];
                            if (w.y < 0.5f || w.y > 1.35f || w.z < 3.0f) continue;
                            if (!first || w.x <= XR + HIT_OUT_X) far = fmaxf(far, w.x - XR);
                            first = true;
                        }
                        // La grada: si se le puede dar subido en ella (nUp) y se llega corriendo desde el centro (nRun), si el segundo bote cae allí (nOn) o da en el canto (nEdge)
                        bool up = false, on = false, run = false;
                        for (int q = 0; q < path.n && path.bnc[q] <= 2 && !on; q++) {
                            const Vec3& w = path.p[q];
                            const float oy = overFloor(w);
                            up |= path.bnc[q] == 1 && w.x - SWEET_DIST > court::X0 && w.x < XR + HIT_OUT_X && w.z < COURT_LEN + 3.0f && oy > REACH_Y_MIN && oy < REACH_Y_MAX;
                            run |= path.bnc[q] == 1 && w.x - SWEET_DIST > court::X0 && w.x < XR + HIT_OUT_X && w.z < COURT_LEN + 3.0f && oy > SWEET_Y_LO && oy < SWEET_Y_HI &&
                                   flat(w, Vec3(1.2f, 0, RECEIVE_Z - 1.0f)) < PLAYER_SPEED * ((k + 1) / 60.0f + q * BallPath::DT - 0.3f) + GUIDE_R;  // (k: lo que tardó en botar)
                            on |= path.bnc[q] == 2 && w.x > court::X0;
                        }
                        nUp += up;
                        nRun += run;
                        nOn += on;
                        nLegal++;
                        nStand += far + SWEET_DIST + GUIDE_R > SIDE_W;
                        maxStand = fmaxf(maxStand, far);
                    }
                }
            }
        }
        nBad += !good || !done;
        nWild += !shotValid(P, wildShot(P, u0));
        // El mismo golpe, en morado: tiene que botar dentro (y uno de cada cuatro, como saque)
        const bool sv = nShots % 4 == 0;
        Vec3 Q = sv ? Vec3(frand(-4.6f, 4.6f), frand(1.0f, 1.6f), SERVE_Z - SERVE_RUN_D) : Vec3(frand(-4.6f, XR + HIT_OUT_X), P.y, P.z);
        if (!sv) Q.y += court::floorY(Q.x - SWEET_DIST, Q.z);
        float ui = sv ? clampv(u0, -1.0f, 1.0f) : u0;
        const float uw = ui;
        int tr = 0;
        Vec3 l(99, 0, 0);
        const Vec3 vi = inShot(Q, ui, sv ? shotSpeed(type, st, 1, false, true) : lerpf(SHOT_SPEED[type][0], SHOT_SPEED[type][1], st) * frand(1.0f, 1.0f + RALLY_MAX) * SPEED_VOLLEY, shotDepth(type, st, sv), sv, &tr);
        const bool okIn = shotValid(Q, vi, &l) && l.x <= XR && (!sv || (l.z >= FALTA_Z && l.z <= PASA_Z));
        inN++;
        if (!okIn) {
            inBad++;
            snprintf(inLast, sizeof(inLast), "%d %d P %.1f %.1f %.1f u %.1f st %.2f -> %.1f %.1f", sv, type, Q.x, Q.y, Q.z, uw, st, l.x, l.z);
        }
        inMove += fabsf(ui - uw);
        inTries += tr;
        if (tr > inTriesMax) inTriesMax = tr;
    }
    // Desde delante (z 4-10), dado perfecto: velocidad con la que sale de verdad y dónde bota, flojo / fuerte, al frontis y a la pared
    static float front[3][2][2][2];  // tipo, fuerza, pared → velocidad, bote
    static bool frontDone = false;
    for (int q = 0; !frontDone && q < 3 * 2 * 2 * 60; q++) {
        const int ty = q % 3, hard = q / 3 % 2, wall = q / 6 % 2;
        const float st = hard ? 1.0f : 0.1f;
        const Vec3 P(frand(-3.5f, 4.0f), frand(0.5f, 1.35f), frand(4.0f, 10.0f));
        float u = wall ? frand(-2.0f, -1.2f) : frand(-0.8f, 0.8f);
        Ball b;
        b.live = true;
        b.pos = P;
        b.needFrontis = true;
        b.vel = safeShot(P, u, shotSpeed(ty, st, 1, false, false), shotDepth(ty, st, false));
        BallPath path;
        const float v = length(Vec3(b.vel.x, 0, b.vel.z));
        path.predict(b, 4.0f);
        front[ty][hard][wall][0] += v / 60;
        front[ty][hard][wall][1] += path.land.z / 60;
    }
    frontDone = true;
    {
        char ib[200];
        snprintf(ib, sizeof(ib), "moreak %d kanpora %d  mira +-%.2f  saio %.2f max %d  %s", inN, inBad, inMove / fmaxf(1, inN), inTries / fmaxf(1, inN), inTriesMax, inLast);
        font::draw(ib, 20, 320, 16, UI_WHITE, rgba(0x10, 0x30, 0x48));
    }
    for (int w = 0; w < 2; w++) {
        char fb[160];
        auto& F = front;
        snprintf(fb, sizeof(fb), "%s (m/s>z) uzte %.1f>%.1f / %.1f>%.1f  erdi %.1f>%.1f / %.1f>%.1f  luze %.1f>%.1f / %.1f>%.1f", w ? "horma" : "frontis",
                 F[0][0][w][0], F[0][0][w][1], F[0][1][w][0], F[0][1][w][1], F[1][0][w][0], F[1][0][w][1], F[1][1][w][0], F[1][1][w][1],
                 F[2][0][w][0], F[2][0][w][1], F[2][1][w][0], F[2][1][w][1]);
        font::draw(fb, 20, 340 + 18 * w, 14, UI_WHITE, rgba(0x10, 0x30, 0x48));
    }
    {
        char ub[80];
        snprintf(ub, sizeof(ub), "harmailan jo %d (iritsi %d)  bigarren botea %d / %d", nUp, nRun, nOn, nLegal);
        font::draw(ub, 20, 300, 16, UI_WHITE, rgba(0x10, 0x30, 0x48));
    }
    char sb[160];
    snprintf(sb, sizeof(sb), "kolpeak %d txarto %d mira %d luzeena %.1f 27tik %d eskuinetik %d arrisku %d harmaila %d/%d %.1f", nShots, nBad, nMoved, maxZ, nBack, nSide, nWild,
             nStand, nLegal, maxStand);
    font::draw(sb, 20, 410, 14, UI_WHITE, rgba(0x10, 0x30, 0x48));
#endif
    if (simHuman() && sim_.balls > 0) {
        char buf[200];
        snprintf(buf, sizeof(buf), "jota %d/%d bikain %d desb %.2f diana %d berandu %d sakeak %d txarto %d gorri %d botea>%.1f %.1f-%.1f kanpo %d (more %d) urrun %.2f", sim_.hits, sim_.balls,
                 sim_.great, sim_.hits ? sim_.err / sim_.hits : 0.0f, sim_.guided, sim_.lateHits, sim_.serves, sim_.badServes, sim_.redServes,
                 sim_.dropMin, sim_.landMin, sim_.landMax, sim_.badRally, sim_.badIn, sim_.offMax);
        font::draw(buf, 20, 440, 14, UI_WHITE, rgba(0x10, 0x30, 0x48));
        auto fly = [&](int b) { return sim_.flyN[b] ? sim_.fly[b] / sim_.flyN[b] : 0.0f; };
        snprintf(buf, sizeof(buf), "diana jauzi %d max %.2f  marka %d max %.2f  hegaldia <20%%: %.2f (%d) <50%%: %.2f (%d) >50%%: %.2f (%d)", sim_.jumps, sim_.jumpMax, sim_.markMoves, sim_.markMax,
                 fly(0), sim_.flyN[0], fly(1), sim_.flyN[1], fly(2), sim_.flyN[2]);
        font::draw(buf, 20, 380, 14, UI_WHITE, rgba(0x10, 0x30, 0x48));
        // La segunda diana: en cuántas pelotas sale, cuánto después de la primera y si cabe en la pantalla
        float gx, gy;
        if (pl_[0].ghostA > 0.2f) {
            sim_.ghostF++;
            sim_.ghostSeen += gfx::project(pl_[0].ghostAt, gx, gy) && gx > 0 && gx < gfx::screenW() && gy > 0 && gy < 480;
        }
        snprintf(buf, sizeof(buf), "bigarren diana %d/%d +%.2f s  ikusten %d/%d  bizkorrena +%.0f%%  harmailan diana %d kolpe %d", sim_.plans2, sim_.plans, sim_.plans2 ? sim_.gap / sim_.plans2 : 0.0f, sim_.ghostSeen, sim_.ghostF, sim_.heatMax * 100, sim_.stands, sim_.standHits);
        font::draw(buf, 20, 400, 14, UI_WHITE, rgba(0x10, 0x30, 0x48));
    }
#ifdef BOT_STATS
    for (int l = 0; l < NUM_LEVELS; l++) {
        const BotStats& s = s_bots[l];
        char bb[160];
        snprintf(bb, sizeof(bb), "%d: PARETA jo %d kanpo %d (bola %d huts %d ez iritsi %d)  BESTE jo %d kanpo %d (bola %d huts %d ez iritsi %d)", l, s.hits[1], s.out[1], s.balls[1], s.miss[1],
                 s.reach[1], s.hits[0], s.out[0], s.balls[0], s.miss[0], s.reach[0]);
        font::draw(bb, 20, 300 + l * 26, 15, UI_WHITE, rgba(0x10, 0x30, 0x48));
    }
#endif
    // Contorno de la pelota para que se lea siempre sobre el suelo claro y el frontis
    if (ball_.live) {
        Vec3 f = normalize(camTargetDraw_ - camEyeDraw_);
        Vec3 up = normalize(cross(normalize(cross(f, Vec3(0, 1, 0))), f));
        float sx, sy, ux, uy;
        if (gfx::project(seenBall(), sx, sy) && gfx::project(seenBall() + up * BALL_DRAW_R, ux, uy)) {
            float r = fmaxf(2.5f, sqrtf((ux - sx) * (ux - sx) + (uy - sy) * (uy - sy)));
            gfx::ring(sx, sy, r, r + 1.6f, rgba(0x20, 0x30, 0x40, 150), 16);
        }
    }
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        for (int k = 0; k + 1 < p.swN; k++) {
            float ax, ay, bx, by, cx, cy, dx, dy;
            if (!gfx::project(p.swTip[k], ax, ay) || !gfx::project(p.swMid[k], bx, by) ||
                !gfx::project(p.swTip[k + 1], cx, cy) || !gfx::project(p.swMid[k + 1], dx, dy))
                continue;
            float a = (1.0f - (float)k / SWOOSH_N) * 0.55f;
            Color c = withAlpha(UI_WHITE, a);
            gfx::triangle(ax, ay, bx, by, cx, cy, c);
            gfx::triangle(bx, by, dx, dy, cx, cy, c);
        }
    }
    for (const Fx& f : fx_) {
        if (f.t > 0.5f) continue;
        float sx, sy;
        if (!gfx::project(f.pos, sx, sy)) continue;
        float k = f.t / 0.5f;
        if (f.kind == 0) {
            float r = (14 + 46 * easeOutCubic(k)) * f.size;
            gfx::ring(sx, sy, r, r + 5, withAlpha(f.color, 1 - k), 28);
        } else {
            float r = (10 + 40 * easeOutCubic(k)) * f.size;
            for (int s = 0; s < 8; s++) {
                float an = s * PI / 4 + 0.3f;
                float x0 = sx + cosf(an) * r * 0.45f, y0 = sy + sinf(an) * r * 0.45f;
                float x1 = sx + cosf(an) * r, y1 = sy + sinf(an) * r;
                float px = -sinf(an) * 3, py = cosf(an) * 3;
                gfx::triangle(x0 + px, y0 + py, x0 - px, y0 - py, x1, y1, withAlpha(f.color, 1 - k));
            }
            gfx::circle(sx, sy, 10 * f.size * (1 - k), withAlpha(UI_WHITE, 1 - k), 16);
        }
    }
    // De qué lado hay que darle: una flecha junto al jugador, en el sentido del golpe
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        float sx, sy;
        if ((p.wrongT <= 0 && (p.guideA < 0.05f || p.guideSide == 0)) || !gfx::project(p.pel.pos + Vec3((p.wrongT > 0 ? p.last.wrong : p.guideSide) * 1.0f, 0.95f, 0), sx, sy)) continue;
        const bool wrong = p.wrongT > 0;  // acaba de darle por el otro lado: la buena, en rojo
        const float d = wrong ? -p.last.wrong : -p.guideSide, a = wrong ? fminf(1.0f, p.wrongT * 4) : p.guideA;
        const float x = sx - d * 6 + d * 7 * sinf(time_ * 9.0f);
        for (int k = 0; k < 2; k++) {
            const float g = k ? 0.0f : 3.5f;  // primero el borde oscuro
            const Color col = withAlpha(k ? (wrong ? UI_RED : UI_WHITE) : wrong ? UI_WHITE : rgba(0x18, 0x30, 0x50), a);
            const float x0 = x - d * (24 + g), x1 = x + d * 2;
            gfx::rect(fminf(x0, x1), sy - 6 - g, fabsf(x1 - x0), 12 + 2 * g, col);
            gfx::triangle(x + d * (24 + g * 1.6f), sy, x - d * g, sy - 17 - g * 1.5f, x - d * g, sy + 17 + g * 1.5f, col);
        }
    }
    // La mira de quien tiene que dar (binaka, las dos del equipo), con el color de cada jugador y sin textos. Mientras se
    // mueve, más viva y con el carril de la pared (adónde puede ir)
    // Con la cámara lejos, lo alto del frontis queda debajo del marcador: la mira no sube de AIM_TOP_Y (la altura
    // dibujada es solo orientativa)
    const float AIM_TOP_Y = cfg_.training ? 40.0f : 136.0f;
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        if (!p.showAim || team(i) != mustTeam_ || !(state_ == ST_RALLY || state_ == ST_SERVE)) continue;
        float h = p.aimH;
        Color col = WII_P_COLORS[p.col];
        float g = p.aimGlow;
        if (g > 0.02f) {
            for (float u = AIM_MIN; u <= AIM_MAX + 0.01f; u += AIM_STEP) {  // las posiciones que hay
                float qx, qy;
                if (!gfx::project(aimPoint(u, h), qx, qy)) continue;
                qy = fmaxf(qy, AIM_TOP_Y);
                gfx::circle(qx, qy, 4.5f, withAlpha(rgba(0x10, 0x28, 0x38), 0.5f * g), 12);
                gfx::circle(qx, qy, 3.2f, withAlpha(UI_WHITE, g), 12);
            }
        }
        float sx, sy;
        if (!gfx::project(aimPoint(p.aim, h), sx, sy)) continue;
        sy = fmaxf(sy, AIM_TOP_Y);
        // Borde blanco y color entero: tiene que leerse sobre el verde desde el sofá
        const float r = 15 + 3 * g;
        const Color dark = rgba(0x10, 0x28, 0x38, 170);
        gfx::ring(sx, sy, r - 5, r + 6, dark, 28);
        gfx::ring(sx, sy, r - 3.5f, r + 4.5f, UI_WHITE, 28);
        gfx::ring(sx, sy, r - 2, r + 3, col, 28);
        gfx::circle(sx, sy, 5, UI_WHITE, 14);
        gfx::circle(sx, sy, 3.5f, col, 14);
    }
}

void PalaScene::drawHud() {
    const float W = gfx::screenW();
#ifdef CAM_DEBUG
    // prueba: el punto de golpe en magenta; cuadrado rojo arriba a la izquierda si queda fuera (o cerca del borde)
    if (rally_ && ball_.live && state_ == ST_RALLY) {
        int k = plannedContact();
        if (k >= 0) {
            float sx, sy;
            bool ok = gfx::project(Vec3(path_.p[k].x, 0, path_.p[k].z), sx, sy);
            if (ok) gfx::rect(sx - 4, sy - 4, 8, 8, rgba(255, 0, 255));
            if (!ok || sx < 20 || sx > W - 20 || sy < 20 || sy > gfx::SCREEN_H - 20) gfx::rect(0, 0, 30, 30, rgba(255, 0, 0));
        }
    }
#endif
    char buf[64];
    // Etiquetas flotantes
    for (int i = 0; i < numLabels_; i++) {
        const FloatLabel& l = labels_[i];
        float sx, sy;
        if (!gfx::project(l.pos, sx, sy)) continue;
        float pop = easeOutBack(clampv(l.t / 0.2f, 0.0f, 1.0f));
        float a = 1.0f - smooth01((l.t - 0.9f) / 0.4f);
        font::draw(l.text, sx, sy - 30 - l.t * 26, 38 * l.size * pop + 2, l.color, rgba(0x30, 0x30, 0x38), ALIGN_CENTER, a);
    }

    // Marcador (estilo Wii Sports Resort: cápsula perla abombada con los dos nombres y los tantos grandes)
    if (cfg_.training) {
        ui::glassPill(26, 18, 256, 80, 22, 0);
        font::plain(txt::STREAK, 50, 26, 20, UI_TEAL);
        snprintf(buf, sizeof(buf), "%d", streak_);
        font::draw(buf, 50, 46, 44, UI_BLUE_DARK, UI_WHITE);
        font::plain(txt::BEST, 258, 26, 20, UI_TEAL, ALIGN_RIGHT);
        snprintf(buf, sizeof(buf), "%d", best_);
        font::draw(buf, 258, 46, 44, UI_BLUE_DARK, UI_WHITE, ALIGN_RIGHT);
    } else {
        float pw = doubles_ ? 584 : 478, px = W / 2 - pw / 2, py = 14;
        ui::glassPill(px, py, pw, 78, 26, 0);
        for (int i = 0; i < 2; i++) {
            const Player& p = pl_[member(i, 0)];
            bool left = i == 0;
            Align al = left ? ALIGN_LEFT : ALIGN_RIGHT;
            Color col = WII_P_COLORS[p.col];
            float nx = left ? px + 46 : px + pw - 46;
            if (!doubles_) {
                gfx::roundRect(left ? px + 16 : px + pw - 32, py + 16, 16, 46, 8, col);
                font::plain(p.prof->name, nx, py + 12, 26, UI_TEXT, al);
                if (p.bot) {
                    font::plain(txt::CPU, nx, py + 44, 16, UI_TEXT_LIGHT, al);
                }
            } else {
                for (int k = 0; k < 2; k++) {
                    const Player& q = pl_[member(i, k)];
                    float ly = py + 9 + k * 30;
                    gfx::roundRect(left ? px + 16 : px + pw - 32, ly + 4, 16, 24, 8, WII_P_COLORS[q.col]);
                    font::plain(q.prof->name, nx, ly, 22, UI_TEXT, al);
                    if (q.bot) {
                        float w = font::width(q.prof->name, 22);
                        font::plain(txt::CPU, left ? nx + w + 8 : nx - w - 8, ly + 6, 14, UI_TEXT_LIGHT, al);
                    }
                }
            }
            if (team(server_) == i) {
                gfx::circle(left ? px + 24 : px + pw - 24, py + 68, 7, UI_BLUE_DARK, 12);
                gfx::circle(left ? px + 24 : px + pw - 24, py + 68, 5, UI_WHITE, 12);
            }
            snprintf(buf, sizeof(buf), "%d", teamScore_[i]);
            float pop = lastWinner_ == i && state_ == ST_POINT ? 1.0f + 0.25f * (1 - smooth01(stateT_ / 0.5f)) : 1.0f;
            font::draw(buf, W / 2 + (left ? -42 : 42), py + 12 - 6 * (pop - 1), 50 * pop, UI_BLUE_DARK, UI_WHITE,
                       ALIGN_CENTER);
        }
        font::plain("-", W / 2, py + 16, 40, UI_TEAL, ALIGN_CENTER);
    }

    // Cada uno, siempre con su flecha y su color sobre la cabeza; la de quien tiene que dar, más grande y botando
    for (int i = 0; i < n_ && (state_ == ST_SERVE || state_ == ST_RALLY || state_ == ST_POINT); i++) {
        const Player& p = pl_[i];
        float sx, sy;
        if (!gfx::project(p.pel.pos + Vec3(0, 1.95f, 0), sx, sy)) continue;
        const bool turn = state_ != ST_POINT && team(i) == mustTeam_;
        const float z = turn ? 1.25f : 0.9f, b = turn ? 4 * sinf(time_ * 8) : 0;
        gfx::triangle(sx - 15 * z, sy - 22 * z + b, sx + 15 * z, sy - 22 * z + b, sx, sy + 2 * z + b, UI_WHITE);
        gfx::triangle(sx - 10 * z, sy - 19 * z + b, sx + 10 * z, sy - 19 * z + b, sx, sy - 3.5f * z + b, WII_P_COLORS[p.col]);
    }

    // Abajo, un hueco por humano: con 1-2, a izquierda y derecha como siempre; con 3-4, en fila y en pequeño
    int nh = 0, hk[MAXP] = {0, 0, 0, 0};
    for (int i = 0; i < n_; i++)
        if (!pl_[i].bot && !pl_[i].remote) hk[i] = nh++;
    bool compact = nh >= 3;
    float slotW = compact ? W / nh : W;
    auto slotX = [&](int i) {
        if (n_ == 1) return W * 0.84f;  // a un lado: en el centro está el jugador
        if (compact) return slotW * (hk[i] + 0.5f);
        return nh == 2 && hk[i] == 1 ? W * 0.73f : W * 0.27f;
    };

    // Tipo de golpe elegido, dibujado: la pared a la izquierda y adónde irá la pelota (cerca, a media cancha o al fondo),
    // con la flecha de la cruceta que lo cambia a cada lado
    if (state_ == ST_RALLY || state_ == ST_SERVE) {
        for (int i = 0; i < n_; i++) {
            const Player& p = pl_[i];
            if (p.bot || p.remote) continue;
            const int type = p.ctl.type;
            const float cx = slotX(i), cy = 432, w = compact ? 74 : 104, x0 = cx - w / 2, floor = cy + 9;
            if (n_ > 1) gfx::roundRect(x0 - 43, cy - 22, w + 86, 44, 22, WII_P_COLORS[p.col]);  // con más gente, el borde de su color
            gfx::roundRect(x0 - 40, cy - 19, w + 80, 38, 19, n_ > 1 ? rgba(0x18, 0x3A, 0x52) : rgba(0x10, 0x30, 0x48, 165));
            ui::dpadIcon(x0 - 21, cy, false, 12, type == SHOT_DROP ? WII_P_COLORS[p.col] : rgba(0x80, 0x88, 0x94));
            ui::dpadIcon(x0 + w + 21, cy, true, 12, type == SHOT_LONG ? WII_P_COLORS[p.col] : rgba(0x80, 0x88, 0x94));
            gfx::rect(x0, cy - 13, 5, 22, rgba(0x48, 0xC8, 0x70));
            gfx::rect(x0, floor, w, 2, rgba(0xD0, 0xE0, 0xE8));
            const float land[3] = {0.24f, 0.58f, 0.94f};
            const float lx = x0 + 5 + (w - 5) * land[type], len = lx - x0 - 5;
            for (int k = 1; k < 7; k++) {
                const float u = k / 7.0f;
                gfx::circle(x0 + 5 + len * u, floor - 3 - 15 * (1 - u * u), 1.6f, UI_WHITE, 8);
            }
            for (int t = 0; t < 3; t++)
                if (t != type) gfx::circle(x0 + 5 + (w - 5) * land[t], floor - 2, 2.5f, rgba(0x90, 0xA0, 0xB0), 10);
            gfx::circle(lx, floor - 4, 6.5f, UI_WHITE, 16);
            gfx::circle(lx, floor - 4, 4.8f, WII_P_COLORS[p.col], 16);
        }
    }

    // Saque: el botón, al lado de quien saca; la frase, solo la primera vez (los controles, en la pausa: "Nola jokatu")
    if (state_ == ST_SERVE && serveT_ < 0 && !pl_[server_].bot && !pl_[server_].remote) {
        float sx, sy;
        if (gfx::project(pl_[server_].pel.pos + Vec3(-0.9f, 1.0f, 0), sx, sy)) ui::buttonIcon(sx, sy + 3 * sinf(time_ * 6), "A", 20);
        if (!served_) font::draw(txt::SERVE_HOW, W * 0.74f, nh > 1 || n_ == 1 ? 372 : 418, 28, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_CENTER);
    }
    // Binaka: la pelota es del compañero, pero se puede pedir con Z
    for (int i = 0; i < n_; i++) {
        float sx, sy;
        if (canClaim(i) && gfx::project(pl_[i].pel.pos + Vec3(-0.9f, 1.0f, 0), sx, sy)) ui::buttonIcon(sx, sy, "Z", 16, WII_P_COLORS[pl_[i].col]);
    }
    if (state_ == ST_POINT && !cfg_.training && lastWinner_ >= 0 && stateT_ > 1.1f) {
        float a = smooth01((stateT_ - 1.1f) / 0.2f);
        char name[48];
        teamName(lastWinner_, name, sizeof(name));
        snprintf(buf, sizeof(buf), txt::POINT_FOR, name);
        font::draw(buf, W / 2, 140, doubles_ ? 38 : 44, UI_WHITE, UI_TEAL, ALIGN_CENTER, a);
    }
    if (state_ == ST_INTRO) {
        float a = smooth01(stateT_ / 0.4f) * (1 - smooth01((stateT_ - 2.0f) / 0.4f));
        if (cfg_.training) snprintf(buf, sizeof(buf), "%s", txt::PALA_TRAINING_SUB);
        else snprintf(buf, sizeof(buf), txt::POINTS_N, target_);
        ui::banner(cfg_.training ? txt::TRAINING : net_ ? txt::ONLINE : txt::COMPETITION, buf, 174, a, 1.0f, UI_BLUE);
        float pw = font::width(txt::PALA_PLACE, 23) + 42;
        gfx::roundRect(W / 2 - pw / 2, 396, pw, 36, 18, withAlpha(UI_WHITE, 0.85f * a));
        font::plain(txt::PALA_PLACE, W / 2, 401, 23, withAlpha(UI_BLUE_DARK, a), ALIGN_CENTER);
    }

    if (int m = missing()) {
        snprintf(buf, sizeof(buf), txt::CONNECT_REMOTE, m);
        drawConnectOverlay(buf, txt::REMOTE_LOST);
    } else if (needsNunchuk()) {
        drawConnectOverlay(txt::CONNECT_NUNCHUK, txt::NUNCHUK_NEEDED);
    } else if (net_) {
        drawNet();
    }
}

// Tarjeta "Nola jo" del entrenamiento: los controles de la pala

void PalaScene::drawResults() {
    // Panel a la derecha: a la izquierda sigue la fiesta (Victory::showResults)
    const float W = gfx::screenW();
    char buf[64];
    const float pw = fminf(440.0f, W * 0.6f), ph = 82 + 2 * 68 + 36;
    float px = W - pw - 22 + (1 - easeOutCubic(clampv((resultsT_ - PARTY_PANEL_WAIT) / 0.5f, 0.0f, 1.0f))) * 480, py = 72;
    ui::panel(px, py, pw, ph);
    gfx::roundRectGradH(px + 14, py + 12, pw - 28, 44, 14, UI_SKY_L, UI_SKY_R);
    font::draw(txt::RESULTS, px + pw / 2, py + 17, 29, UI_WHITE, UI_BLUE_DARK, ALIGN_CENTER);
    int first = leader();
    char name[48];
    for (int r = 0; r < 2; r++) {
        int t = r == 0 ? first : 1 - first;
        float y = py + 68 + r * 68;
        if (r == 0) {
            gfx::roundRect(px + 14, y - 3, pw - 28, 62, 16, rgba(0xFF, 0xE6, 0x80, 210));
            gfx::roundRectGrad(px + 16, y - 1, pw - 32, 58, 14, rgba(0xFF, 0xF8, 0xCC, 235),
                               rgba(0xFF, 0xE8, 0x98, 220));
        } else {
            gfx::roundRect(px + 14, y - 2, pw - 28, 60, 14, rgba(255, 255, 255, 165));
        }
        ui::medal(px + 40, y + 28, 17, r + 1);
        int greats = 0, biparetas = 0;
        for (int k = 0; k < teamSize(); k++) {
            const Player& p = pl_[member(t, k)];
            ui::colorDot(px + 78 + (teamSize() == 2 ? (k ? 7 : -7) : 0),
                         y + 22 + (teamSize() == 2 ? (k ? 8 : -8) : 0), teamSize() == 2 ? 8 : 10,
                         WII_P_COLORS[p.col]);
            greats += p.greats;
            biparetas += p.biparetas;
        }
        teamName(t, name, sizeof(name));
        font::plain(name, px + 98, y + 4 + (doubles_ ? 3 : 0), font::fit(name, doubles_ ? 23 : 27, pw - 98 - 76), UI_TEXT);
        snprintf(buf, sizeof(buf), "%d", teamScore_[t]);
        font::draw(buf, px + pw - 28, y + 4, 30, UI_BLUE_DARK, UI_WHITE, ALIGN_RIGHT);
        snprintf(buf, sizeof(buf), txt::STATS_LINE, greats, biparetas);
        font::plain(buf, px + 98, y + 36, 16, UI_TEXT_LIGHT);
    }
    snprintf(buf, sizeof(buf), txt::LONGEST_RALLY, longestRally_);
    font::plain(buf, px + pw / 2, py + ph - 34, 18, UI_TEXT_LIGHT, ALIGN_CENTER);
    float bw = (pw - 16) / 2, by = py + ph + 42;
    ui::menuButton(resultsMenu_, 0, px + bw / 2, by, bw, 56, txt::PLAY_AGAIN);
    ui::menuButton(resultsMenu_, 1, px + pw - bw / 2, by, bw, 56, txt::TO_MENU);
}

void PalaScene::drawPause() {
    const float W = gfx::screenW();
    ui::fade(0.45f);
    float pw = 436, ph = 376, px = W / 2 - pw / 2, py = 240 - ph / 2;
    ui::panel(px, py, pw, ph);
    gfx::roundRectGradH(px + 14, py + 12, pw - 28, 46, 14, UI_SKY_L, UI_SKY_R);
    font::draw(txt::PAUSE, W / 2, py + 17, 30, UI_WHITE, UI_BLUE_DARK, ALIGN_CENTER);
    if (net_) {
        const char* items[2] = {txt::CONTINUE, txt::TO_MENU};
        for (int i = 0; i < 2; i++) ui::menuButton(pauseMenu_, i, W / 2, py + 130 + i * 84, 336, 60, items[i]);
        font::plain(txt::ONLINE_PAUSE, W / 2, py + 284, 20, UI_TEXT_LIGHT, ALIGN_CENTER);
        return;
    }
    const char* items[4] = {txt::CONTINUE, txt::HOWTO, txt::RESTART, txt::TO_MENU};
    for (int i = 0; i < 4; i++) ui::menuButton(pauseMenu_, i, W / 2, py + 100 + i * 68, 336, 54, items[i]);
}

#include "games/pala/pala_net.inc"

}  // namespace

Scene* makePalaScene(const MatchConfig& cfg) { return new PalaScene(cfg); }
