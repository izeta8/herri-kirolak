// Pala: el partido en el frontón (frontón provisional). Diseño de habilidad: docs/SPEC.md §6.
//  - Entrenamendua: un pelotari pelotea contra el frontis; cuenta los golpes buenos seguidos.
//  - Lehiaketa: banaka (1 contra 1) o binaka (2 contra 2), 1-4 humanos; los huecos libres los juega la CPU de nivel
//    Erraza/Normala/Zaila. Gana el equipo que llega antes a 10/15/22. Binaka los dos de un equipo pueden dar a la
//    pelota (le toca al equipo, no a uno); la CPU va a por ella solo si es la que está más cerca de donde se va a
//    golpear (teamHitter_) y si no, se queda en su sitio: delante o atrás, al revés que su compañero.
// Controles (los mismos para el mando y la CPU, en Ctl):
//  - stick del Nunchuk (obligatorio): moverse. Hay que colocarse para que la pelota pase a la distancia de la pala.
//    El Nunchuk solo sirve para moverse.
//  - puntero del Wii Remote: la mira va adonde se apunta en el frontis o la pared izquierda (biparetas). Z la fija
//    (deja de seguir al puntero) y otra Z la suelta. Al empezar el latigazo la mira se queda donde estaba un poco
//    antes (AIM_SWING_LOOKBACK), porque el puntero sale disparado con el golpe.
//  - latigazo del Wii Remote: golpe en el pico. La fuerza = velocidad; el momento y el sitio = calidad (punto dulce).
//  - botón al golpear: B = dejada, nada = a media cancha, A = largo. Saque: A para botarla y latigazo tras el bote.
#include <stdio.h>
#include <string.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/tuning.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/text.h"
#include "game/world.h"
#include "games/pala/ball.h"
#include "games/pala/fronton.h"
#include "games/pala/pala_howto.h"
#include "games/pala/pelotari.h"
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
    bool pointer = false;  // el puntero apunta a la pared: la mira lo sigue (si no está fijada)
    float pu = 0;          // adónde apunta (u, ver aimPoint)
    bool zDown = false;    // Z: fijar / soltar la mira
    bool a = false, b = false, aDown = false;
    bool whipStart = false, whip = false;
    float strength = 0;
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

struct Player {
    int pad = 0;
    bool bot = false;
    const Profile* prof = nullptr;
    Pelotari pel;
    Ctl ctl;
    float aim = 0, aimTarget = 0;  // mira (u, ver tuning AIM_WALL_LEN)
    float aimGlow = 0;
    bool aimLocked = false;        // fijada con Z
    bool showAim = false;          // se dibuja su mira (humanos; en la escena 18, la CPU que hace de jugador)
    float swingHold = 0;           // s que la mira no sigue al puntero (latigazo)
    float aimHist[AIM_HIST_N] = {}, aimHistDt[AIM_HIST_N] = {};  // mira de los últimos frames (para el latigazo)
    int aimHistHead = 0;
    bool ptrOk = false;            // dónde está el puntero (para dibujar un punto cuando la mira está fijada)
    float ptrX = 0, ptrY = 0;
    // golpe que llegó pronto: se resuelve cuando la pelota llega a su lado
    bool pending = false;
    float pendingT = 0;
    HitInfo pendingHit;
    // último golpe (HUD) y estadísticas del partido
    HitInfo last;
    int greats = 0, biparetas = 0;
    float lastShow = 0;
    // estela de la pala
    Vec3 swTip[SWOOSH_N], swMid[SWOOSH_N];
    int swN = 0;
    // CPU
    bool botPlanned = false, botStarted = false;
    bool botDone = false;  // ya ha intentado darle a esta pelota (si falla, no vuelve a probar hasta el siguiente golpe)
    Vec3 botContact, botStand;
    float botContactT = 0, botNoise = 0, botStrength = 0.7f, botWait = 0, botAim = 0;
    int botType = SHOT_MID;
};

// Punto de la mira en la pared: u en [-1, 1] frontis, u < -1 pared izquierda
Vec3 aimPoint(float u, float y) {
    if (u >= -1.0f) return Vec3(lerpf(XL + 0.25f, XR - 0.35f, (u + 1) * 0.5f), y, 0.03f);
    return Vec3(XL + 0.03f, y, clampv(-1.0f - u, 0.0f, 1.0f) * AIM_WALL_LEN);
}
// Adónde apunta un rayo (desde la cámara): frontis (z = 0) o pared izquierda (x = XL). Si antes llega al suelo, cuenta
// el punto del suelo (como si apuntara a la pared justo encima). Devuelve false si no va hacia el frontis.
bool aimFromRay(const Vec3& o, const Vec3& d, float& u) {
    if (d.z > -0.02f) return false;
    float t = -o.z / d.z;
    if (d.y < 0 && o.y + d.y * t < 0) t = -o.y / d.y;  // llega antes al suelo
    Vec3 h = o + d * t;
    if (h.x >= XL) {
        u = clampv((h.x - (XL + 0.25f)) / ((XR - 0.35f) - (XL + 0.25f)) * 2 - 1, -1.0f, 1.0f);
        return true;
    }
    // pared izquierda: el punto donde el rayo cruza x = XL
    if (d.x >= 0) return false;
    float tw = (XL - o.x) / d.x;
    float z = o.z + d.z * tw;
    u = -1.0f - clampv(z / AIM_WALL_LEN, 0.0f, 1.0f);
    return true;
}
// Altura de la mira dibujada según el tipo de golpe (orientativa)
float aimHeight(int type) { return type == SHOT_DROP ? 1.5f : type == SHOT_LONG ? 4.4f : 2.7f; }
int shotTypeOf(const Ctl& c) { return c.b ? SHOT_DROP : c.a ? SHOT_LONG : SHOT_MID; }

class PalaScene : public Scene {
public:
    explicit PalaScene(const MatchConfig& cfg) : cfg_(cfg) {
        fronton_.build();
        doubles_ = !cfg_.training && cfg_.doubles;
        n_ = cfg_.training ? 1 : doubles_ ? 4 : 2;
        target_ = palaPoints(cfg_.rounds);
#if defined(START_SCENE) && (START_SCENE == 15 || START_SCENE == 19)
        target_ = 2;  // prueba: partido corto para ver el final y los resultados
#endif
        if (cfg_.demo) target_ = 1000;  // de fondo en el título: no acaba nunca
        level_ = BOT_LEVELS[clampv(cfg_.level, 0, 2)];
        // Huecos: banaka 0 contra 1; binaka 0-1 contra 2-3. Los jugadores humanos (k < numPlayers) van en orden, y
        // los huecos que sobran son de la CPU; binaka con 2 "aurrez aurre", cada humano en un equipo
        int order[MAXP] = {0, 1, 2, 3};
        if (doubles_ && cfg_.numPlayers == 2 && !cfg_.together) order[1] = 2, order[2] = 1;
        for (int i = 0; i < n_; i++) {
            Player& p = pl_[i];
            int k = order[i];
            p.pad = k;
            p.bot = cfg_.bot[k] || k >= cfg_.numPlayers;
            p.prof = &save::data().profiles[cfg_.profile[k] % MAX_PROFILES];
            p.showAim = !p.bot;
#if defined(START_SCENE) && START_SCENE == 18
            if (i == 0) p.showAim = true;  // prueba: la CPU juega como si fuera el jugador 1 (se ve su mira y su puntero)
#endif
            p.pel.setup(Appearance::from(*p.prof));
        }
        server_ = 0;
        resetPositions();
        // El tutorial sale solo la primera vez (luego, en la pausa: "Nola jokatu")
        showHowTo_ = cfg_.training && !pl_[0].bot && !cfg_.demo && !save::data().settings.seenHowTo[1];
        if (showHowTo_) howTo_.start();
        if (cfg_.demo) state_ = ST_SERVE;
        camTarget_ = Vec3(0, 1, 16);
        camDist_ = 34;
    }

    void update(float dt) override;
    void draw() override;

private:
    int padFor(const Player& p) const { return input::pad(p.pad).connected ? p.pad : 0; }
    // Equipos: banaka cada uno es un equipo; binaka los huecos 0-1 y 2-3. En el entrenamiento, uno solo
    int team(int i) const { return cfg_.training ? 0 : doubles_ ? i / 2 : i; }
    int teamSize() const { return doubles_ ? 2 : 1; }
    int member(int t, int k) const { return doubles_ ? t * 2 + k : t; }
    int otherTeam(int t) const { return cfg_.training ? t : 1 - t; }
    int leader() const { return teamScore_[0] >= teamScore_[1] ? 0 : 1; }
    void teamName(int t, char* buf, int len) const;
    int pickHitter(int t) const;
    Vec3 rolePos(int i) const;
    bool isFront(int i) const;
    bool needsNunchuk() const;
    int missing() const;  // Wii Remote de un humano que no está (1..4), 0 si están todos
    void resetPositions();
    void startDrop(int i);
    void readHuman(int i);
    void updatePlayer(int i, float dt);
    void updateBot(int i, float dt);
    void tryHit(int i);
    void doHit(int i, const HitInfo& h);
    Vec3 solveShot(const Vec3& P, const Vec3& A, float vh, float depth) const;
    void onBallEvent(const BallEvent& e);
    void endPoint(int loserTeam, const char* why, const Vec3& at);
    void checkRecords();
    void addLabel(const char* t, const Vec3& pos, Color c, float size = 1);
    void addFx(int kind, const Vec3& pos, Color c, float size);
    void enterResults();
    void updateCamera(float dt);
    bool inView(const Vec3& eye, const Vec3& q) const;
    void drawEffects2D();
    void drawHud();
    void drawHowTo();
    void drawResults();
    void drawPause();
    bool closest(int i, Contact& c) const;

    MatchConfig cfg_;
    BotLevel level_;
    Fronton fronton_;
    int n_ = 1, target_ = 15;
    bool doubles_ = false;
    Player pl_[MAXP];
    int teamScore_[2] = {0, 0};
    int nextServer_[2] = {1, 0};  // binaka: quién del equipo saca la próxima vez que el equipo recupere el saque
    Ball ball_;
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
    int server_ = 0, hitter_ = 0, mustTeam_ = 0, teamHitter_ = 0, lastWinner_ = -1;
    int rallyHits_ = 0, streak_ = 0, best_ = 0, longestRally_ = 0;
    FloatLabel labels_[8];
    int numLabels_ = 0;
    Fx fx_[12];
    float shake_ = 0, hitstop_ = 0, newRecord_ = 0, waitNunchuk_ = 0;
    Vec3 camTarget_, camEyeDraw_, camTargetDraw_;
    float camFovDraw_ = CAM_FOV;
    float camDist_ = 12;
    mutable float camDistTry_ = 12, camFovTry_ = CAM_FOV;
    float camFov_ = CAM_FOV;
    bool paused_ = false;
    ui::ListMenu pauseMenu_, resultsMenu_;
    ui::Confirm sure_;
    float resultsT_ = 0;
    bool showHowTo_ = false;
    PalaHowTo howTo_;
};

int PalaScene::missing() const {
    // Por mando (binaka "aurrez aurre" el 2.º jugador está en el hueco 2)
    bool human[MAXP] = {false, false, false, false};
    for (int i = 0; i < n_; i++)
        if (!pl_[i].bot) human[pl_[i].pad % MAXP] = true;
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
        float y = path_.p[k].y;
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
        if (d < bestD) {
            bestD = d;
            best = m;
        }
    }
    return best;
}

bool PalaScene::needsNunchuk() const {
    for (int i = 0; i < n_; i++)
        if (!pl_[i].bot && !input::pad(padFor(pl_[i])).nunchuk) return true;
    return false;
}

void PalaScene::resetPositions() {
    for (int i = 0; i < n_; i++) {
        Player& p = pl_[i];
        bool srv = i == server_;
        p.pel.pos = srv ? Vec3(-0.6f, 0, SERVE_Z) : Vec3(1.4f, 0, RECEIVE_Z);
        if (doubles_ && !srv) {
            // Binaka: el compañero del que saca, detrás de él; los que restan, uno delante y otro atrás
            if (team(i) == team(server_)) p.pel.pos = Vec3(2.6f, 0, SERVE_Z + 3.0f);
            else p.pel.pos = i == member(team(i), 0) ? Vec3(-2.0f, 0, RECEIVE_Z - 1.5f) : Vec3(1.2f, 0, RECEIVE_Z + 2.0f);
        }
        p.pel.vel = Vec3();
        p.pel.setMood(Pelotari::MOOD_NONE);
        p.pending = false;
        p.botPlanned = p.botStarted = p.botDone = false;
        p.botWait = frand(0.9f, 1.5f);
    }
    ball_.live = false;
    rally_ = false;
    serving_ = false;
    rallyHits_ = 0;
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
void PalaScene::startDrop(int i) {
    Player& p = pl_[i];
    p.pel.dropBall();
    ball_ = Ball();
    ball_.live = true;
    ball_.drop = true;
    ball_.pos = p.pel.dropPoint();
    ball_.vel = Vec3(0, DROP_VY, 0);
    rally_ = true;
    serving_ = false;
    hitter_ = teamHitter_ = i;
    mustTeam_ = team(i);
    state_ = ST_RALLY;
    stateT_ = 0;
    sinceBounce_ = 1;
    for (int k = 0; k < n_; k++) pl_[k].botPlanned = pl_[k].botDone = false;
}

bool PalaScene::closest(int i, Contact& c) const {
    const Vec3& me = pl_[i].pel.pos;
    float best = 1e9f;
    bool found = false;
    auto consider = [&](const Vec3& b, float t, int bnc, float since) {
        if (b.y < REACH_Y_MIN || b.y > REACH_Y_MAX) return;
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
    const float span = HIT_WINDOW * WINDOW_SOFT;
    // Lo que ya ha pasado (golpe tarde)…
    for (int k = 1; k < HIST_N && k * HIST_DT <= span; k++) {
        int idx = (histHead_ - k + HIST_N) % HIST_N;
        if (histOk_[idx]) consider(hist_[idx], -k * HIST_DT, histBnc_[idx], histSince_[idx]);
    }
    // …lo de ahora y lo que viene (golpe pronto)
    if (ball_.hittable()) consider(ball_.pos, 0, ball_.bounces, sinceBounce_);
    for (int k = 0; k < path_.n && (k + 1) * BallPath::DT <= span; k++)
        if (path_.ok[k]) consider(path_.p[k], (k + 1) * BallPath::DT, path_.bnc[k], path_.sinceB[k]);
    return found;
}

// Latigazo: ¿le da? ¿con qué calidad? (punto dulce de tiempo, sitio y altura)
void PalaScene::tryHit(int i) {
    Player& p = pl_[i];
    const Ctl& c = p.ctl;
    int side = ball_.live && ball_.pos.x < p.pel.pos.x ? -1 : 1;
    float h = ball_.live ? ball_.pos.y : 1.0f;
    if (!rally_ || mustTeam_ != team(i) || p.pending) {
        p.pel.swing(side, h, 0.05f, c.strength);  // golpe al aire
        return;
    }
    Contact ct;
    bool found = closest(i, ct);
    bool volley = found && !ball_.drop && ct.bnc == 0;
    bool bp = found && !ball_.drop && ct.bnc == 1 && ct.sinceB < BOTE_PRONTO_T;
    float win = lerpf(WINDOW_SOFT, WINDOW_STRONG, c.strength) * (volley || bp ? WINDOW_VOLLEY : 1.0f);
    float hitWin = HIT_WINDOW * win, sweetT = SWEET_TIME * win;
    if (!found || fabsf(ct.tau) > hitWin || ct.dist > REACH) {
        p.pel.swing(side, h, 0.05f, c.strength);
        audio::play(SFX_WHOOSH, 0.5f, frand(1.0f, 1.2f));
        if (ball_.live && length(ball_.pos - p.pel.pos) < 4.0f) addLabel(txt::MISS, p.pel.pos + Vec3(0, 2.0f, 0), rgba(0xD0, 0xD0, 0xD0));
        return;
    }
    float at = fabsf(ct.tau);
    float qt = at <= sweetT ? 1.0f : clampv(1.0f - (at - sweetT) / (hitWin - sweetT), 0.0f, 1.0f);
    float dd = fabsf(ct.dist - SWEET_DIST), tol = SWEET_DIST_TOL * win;
    float qd = dd <= tol ? 1.0f : lerpf(1.0f, SWEET_DIST_MIN_Q, clampv((dd - tol) / SWEET_DIST_FALL, 0.0f, 1.0f));
    float y = ct.at.y;
    float qh = (y >= SWEET_Y_LO || bp) && y <= SWEET_Y_HI ? 1.0f
             : y < SWEET_Y_LO ? lerpf(0.45f, 1.0f, clampv((y - REACH_Y_MIN) / (SWEET_Y_LO - REACH_Y_MIN), 0.0f, 1.0f))
                              : lerpf(1.0f, 0.5f, clampv((y - SWEET_Y_HI) / (REACH_Y_MAX - SWEET_Y_HI), 0.0f, 1.0f));
    HitInfo hit;
    hit.q = qt * qd * qh;
    hit.tau = ct.tau;
    hit.dist = ct.dist;
    hit.strength = c.strength;
    hit.aim = p.aim;
    hit.type = shotTypeOf(c);
    hit.volley = volley;
    hit.bp = bp;
    side = ct.at.x < p.pel.pos.x ? -1 : 1;
    p.pel.swing(side, ct.at.y, fmaxf(ct.tau, 0.02f), c.strength);
    if (ct.tau > 0.02f) {
        p.pending = true;
        p.pendingT = ct.tau;
        p.pendingHit = hit;
    } else {
        doHit(i, hit);
    }
}

// Velocidad para que la pelota vaya de P hacia la mira A (en el frontis o en la pared) con velocidad horizontal vh y
// bote, de vuelta, lo más cerca posible de `depth`: prueba alturas en la pared simulando la pelota de verdad
Vec3 PalaScene::solveShot(const Vec3& P, const Vec3& A, float vh, float depth) const {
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
                    valid &= E.at.y > CHAPA_H + 0.08f && E.at.y < TOP_LINE - 0.3f && E.at.x < XR - 0.1f;
                if (E.type == BE_FLOOR) {
                    if (E.before) valid = false;
                    else if (E.at.x > XR) valid = false;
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

// Lanza la pelota: hacia la mira, con la velocidad de la fuerza, a la profundidad del tipo de golpe; la calidad mete
// error (de dirección, de altura) y quita velocidad
void PalaScene::doHit(int i, const HitInfo& h) {
    Player& p = pl_[i];
    bool serve = ball_.drop;
    Vec3 P = ball_.pos;
    float err = 1.0f - h.q;
    float rally = 1.0f + fminf(rallyHits_ * RALLY_SPEEDUP, RALLY_SPEEDUP_MAX);
    float vh = lerpf(SHOT_SPEED[h.type][0], SHOT_SPEED[h.type][1], h.strength) * rally *
               (h.volley || h.bp ? SPEED_VOLLEY : 1.0f) * lerpf(SHOT_MIN_SPEED_Q, 1.0f, h.q);
    float depth = serve ? SERVE_DEPTH[h.type] + (h.strength - 0.5f) * 1.5f
                        : lerpf(SHOT_DEPTH[h.type][0], SHOT_DEPTH[h.type][1], h.strength);
    // Pronto = hacia el ancho; tarde = hacia la pared (además del error al azar)
    float timingSign = h.tau > 0 ? 1.0f : -1.0f;
    float u = h.aim + frand(-1, 1) * AIM_ERR * err + timingSign * AIM_ERR_TIMING * err;
    if (serve) u = clampv(u, -1.0f, 1.0f);  // el saque, sin biparetas
    u = clampv(u, -2.0f, 1.15f);
    Vec3 A = aimPoint(u, 0);
    Vec3 v = solveShot(P, A, vh, depth);
    v.y += frand(-1, 1) * HEIGHT_ERR * err * err;
    ball_.vel = v;
    ball_.needFrontis = true;
    ball_.bounces = 0;
    ball_.drop = false;
    ball_.rolling = false;
    serving_ = serve;
    hitter_ = i;
    mustTeam_ = otherTeam(team(i));
    rallyHits_++;
    trailN_ = 0;
    for (int k = 0; k < n_; k++) pl_[k].botPlanned = pl_[k].botDone = false;
    // La trayectoria nueva ya (los demás se mueven en este mismo frame) y quién va a por ella
    path_.predict(ball_, 2.5f, sinceBounce_);
    teamHitter_ = pickHitter(mustTeam_);
    if (!cfg_.training)
        for (int k = 0; k < teamSize(); k++) pl_[member(mustTeam_, k)].pel.splitStep();

    p.last = h;
    p.lastShow = 1.0f;
    // Valoración y efectos
    Vec3 lp = P + Vec3(0, 0.7f, 0);
    if (h.q >= Q_GREAT) p.greats++;
    if (u < -1.05f && !serve) p.biparetas++;
    if (h.q >= Q_GREAT) addLabel(txt::GREAT, lp, UI_GOLD, 1.1f);
    else if (h.q >= Q_GOOD) addLabel(txt::GOOD, lp, UI_WHITE);
    else addLabel(txt::HIT_BAD, lp, rgba(0xC8, 0xC8, 0xD0), 0.9f);
    if (h.volley) addLabel(txt::VOLLEY, lp + Vec3(0, 0.9f, 0), UI_TEAL_GLOW, 0.8f);
    else if (h.bp) addLabel(txt::BOTE_PRONTO, lp + Vec3(0, 0.9f, 0), UI_TEAL_GLOW, 0.8f);
    if (u < -1.05f && !serve) addLabel(txt::BIPARETA, lp + Vec3(0, h.volley || h.bp ? 1.8f : 0.9f, 0), UI_GOLD, 0.8f);
    addFx(1, P, h.q >= Q_GREAT ? UI_GOLD : UI_WHITE, 0.6f + 0.8f * h.strength * h.q);
    float pan = clampv(P.x / 6.0f, -1.0f, 1.0f);
    audio::play(SFX_PALA, 0.5f + 0.5f * h.strength, frand(0.95f, 1.05f) + 0.12f * h.strength + (h.q < Q_GOOD ? -0.15f : 0), pan);
    if (!p.bot) input::rumble(padFor(p), 0.03f + 0.09f * h.strength * (0.5f + 0.5f * h.q));
    if (h.q >= Q_GREAT && rallyHits_ >= 5) fronton_.clap(0.9f);  // el público aprecia el buen peloteo
    if (h.q >= Q_GREAT && h.strength > 0.55f) {
        hitstop_ = 0.035f + 0.04f * h.strength;
        shake_ = fmaxf(shake_, 0.03f * h.strength);
    }
}

void PalaScene::checkRecords() {
    PalaRecords& r = save::data().pala;
    const Player* human = nullptr;
    for (int i = 0; i < n_ && !human; i++)
        if (!pl_[i].bot) human = &pl_[i];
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
        newRecord_ = 2.5f;
        save::write();
        audio::play(SFX_BELL, 0.5f);
    }
}

void PalaScene::endPoint(int loserTeam, const char* why, const Vec3& at) {
    if (!rally_) return;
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
            if (!rally_ || !e.first) break;
            addFx(0, e.at, e.at.y < CHAPA_H ? UI_RED : UI_WHITE, 1.0f);
            if (e.at.y < CHAPA_H) {
                audio::play(SFX_BAD, 0.6f, 1.3f);
                endPoint(team(hitter_), txt::CHAPA, e.at);
            } else if (e.at.y > TOP_LINE) {
                endPoint(team(hitter_), txt::TOO_HIGH, e.at);
            } else if (e.at.x > XR) {
                endPoint(team(hitter_), txt::OUT, e.at);
            } else if (cfg_.training) {
                streak_++;
                best_ = streak_ > best_ ? streak_ : best_;
            }
            break;
        case BE_FLOOR:
            audio::play(SFX_BOTE, 0.35f, frand(0.95f, 1.1f), clampv(e.at.x / 6.0f, -1.0f, 1.0f));
            sinceBounce_ = 0;
            if (!rally_) break;
            if (ball_.drop) {
                if (e.bounces >= 2) endPoint(team(server_), txt::FALTA, e.at);
                break;
            }
            if (e.before) {
                endPoint(team(hitter_), txt::SHORT, e.at);
                break;
            }
            if (e.bounces == 1) {
                if (e.at.x > XR) endPoint(team(hitter_), txt::OUT, e.at);
                else if (e.at.z > COURT_LEN) endPoint(team(hitter_), txt::LONG, e.at);
                else if (serving_ && e.at.z < FALTA_Z) endPoint(team(hitter_), txt::FALTA, e.at);
                else if (serving_ && e.at.z > PASA_Z) endPoint(team(hitter_), txt::PASA, e.at);
            } else if (e.bounces >= 2) {
                endPoint(mustTeam_, txt::TWO_BOUNCES, e.at);
            }
            break;
        case BE_BACK:
            // Pared del fondo sin botar antes: larga
            if (rally_ && !e.before && e.bounces == 0 && !ball_.drop) endPoint(team(hitter_), txt::LONG, e.at);
            break;
        case BE_WALL:
            audio::play(SFX_FRONTIS, 0.45f, frand(1.05f, 1.15f), -1.0f);
            break;
    }
}

void PalaScene::readHuman(int i) {
    Player& p = pl_[i];
    const input::Pad& in = input::pad(padFor(p));
    Ctl& c = p.ctl;
    c.mx = in.stickX;
    c.my = in.stickY;
    c.zDown = (in.down & WPAD_NUNCHUK_BUTTON_Z) != 0;
    // Puntero: rayo desde la cámara del último frame dibujado hasta la pared
    c.pointer = false;
    p.ptrOk = in.irValid;
    if (in.irValid) {
        p.ptrX = in.irX;
        p.ptrY = in.irY;
        Vec3 f = normalize(camTargetDraw_ - camEyeDraw_);
        Vec3 r = normalize(cross(f, Vec3(0, 1, 0)));
        Vec3 up = cross(r, f);
        float halfH = tanf(camFovDraw_ * 0.5f * DEG), halfW = halfH * gfx::screenW() / gfx::SCREEN_H;
        float nx = in.irX / gfx::screenW() * 2 - 1, ny = 1 - in.irY / gfx::SCREEN_H * 2;
        c.pointer = aimFromRay(camEyeDraw_, f + r * (nx * halfW) + up * (ny * halfH), c.pu);
    }
    c.a = (in.held & WPAD_BUTTON_A) != 0;
    c.b = (in.held & WPAD_BUTTON_B) != 0;
    c.aDown = (in.down & WPAD_BUTTON_A) != 0;
    c.whipStart = in.whipStart;
    c.whip = in.whip.happened;
    c.strength = in.whip.strength;
}

// La CPU: se coloca a la distancia de la pala, se planta, apunta, elige el tipo de golpe y golpea con su error de nivel
void PalaScene::updateBot(int i, float dt) {
    Player& p = pl_[i];
    Pelotari& pel = p.pel;
    Ctl& c = p.ctl;
    c = Ctl();
    Vec3 goal(!cfg_.training ? 1.2f : 0.5f, 0, RECEIVE_Z - 1.0f);  // esperar en el centro, atrás
    if (doubles_) goal = state_ == ST_SERVE ? pel.pos : rolePos(i);  // binaka: en su sitio (al sacar, donde está)

    if (state_ == ST_SERVE && server_ == i) {
        goal = pel.pos;
        p.botWait -= dt;
        if (p.botWait <= 0) c.aDown = true;
    } else if (rally_ && mustTeam_ == team(i) && teamHitter_ == i) {
        if (!p.botPlanned && !p.botDone) {
            // Dónde darle: normalmente tras el bote a media altura; a veces bote pronto o volea (según el riesgo)
            int pick = -1;
            bool tryBp = !ball_.drop && frand() < level_.risk * 0.25f;
            bool tryVolley = !ball_.drop && !tryBp && frand() < level_.risk * 0.2f;
            for (int k = 0; k < path_.n && pick < 0; k++) {
                if (!path_.ok[k] || path_.p[k].z > COURT_LEN - 0.3f || path_.p[k].z < 3.0f) continue;
                float y = path_.p[k].y;
                if (tryVolley && path_.bnc[k] == 0 && y > 0.6f && y < 1.6f && path_.p[k].z > 8) pick = k;
                else if (tryBp && path_.bnc[k] == 1 && path_.sinceB[k] < 0.06f && y > 0.15f) pick = k;
            }
            for (int k = 0; k < path_.n && pick < 0; k++) {
                if (!path_.ok[k] || path_.p[k].z > COURT_LEN - 0.3f) continue;
                bool after = ball_.drop || path_.bnc[k] >= 1;
                float y = path_.p[k].y;
                if (after && y > 0.5f && y < 1.35f && (ball_.drop || path_.p[k].z > 3.0f)) pick = k;
            }
            for (int k = 0; k < path_.n && pick < 0; k++)
                if (path_.ok[k] && path_.p[k].y > 0.4f && path_.p[k].y < 1.9f) pick = k;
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
                p.botNoise = frand(-1, 1) * (frand() < level_.mistake ? BOT_MISTAKE_NOISE : level_.timingNoise);
                // De derecha (la pelota a su derecha, +X) salvo pegado a la pared
                float off = SWEET_DIST + frand(-1, 1) * level_.distNoise;
                bool reves = p.botContact.x - off < XL + 0.45f;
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
                float r = level_.risk;
                p.botType = SHOT_MID;
                if (vs && minZ > 21 && frand() < 0.5f * r) p.botType = SHOT_DROP;
                else if (vs && maxZ < 16 && frand() < 0.7f) p.botType = SHOT_LONG;
                else if (frand() < 0.3f) p.botType = frand() < 0.5f ? SHOT_LONG : SHOT_DROP;
                if (ball_.drop) p.botType = frand() < 0.5f ? SHOT_MID : SHOT_LONG;
                float away = vs ? (avgX > 0.5f ? -1.0f : 1.0f) : (frand() < 0.5f ? -1.0f : 1.0f);
                p.botAim = away < 0 ? -0.4f - 1.3f * r * frand() : 0.25f + 0.6f * r * frand();
                if (ball_.drop) p.botAim = frand(-0.5f, 0.5f);
                p.botStrength = p.botType == SHOT_DROP ? frand(0.15f, 0.45f) : frand(0.45f, 0.75f + 0.25f * r);
            }
        }
        if (p.botPlanned) {
            p.botContactT -= dt;
            goal = ball_.drop ? pel.pos : p.botStand;
            // Apunta con su "puntero" y fija la mira en el último tramo (como un jugador); los botones del tipo de golpe
            c.pointer = true;
            c.pu = p.botAim;
            if (p.botContactT < BOT_LOCK_T && !p.aimLocked) c.zDown = true;
            c.a = p.botType == SHOT_LONG;
            c.b = p.botType == SHOT_DROP;
            c.strength = p.botStrength;
            if (!p.botStarted && p.botContactT <= p.botNoise + 0.08f) {
                c.whipStart = true;
                p.botStarted = true;
            }
            if (p.botContactT <= p.botNoise && !p.pending) {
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
    // Ya ha golpeado: suelta la mira
    if (!p.botPlanned && p.aimLocked && !p.pending && p.swingHold <= 0) c.zDown = true;
    // El stick que llevaría al objetivo
    Vec3 d = goal - pel.pos;
    d.y = 0;
    float len = length(d);
    float k = len > 0.05f ? fminf(len * 1.5f, 1.0f) * level_.speed / len : 0;
    c.mx = d.x * k;
    c.my = -d.z * k;
}

void PalaScene::updatePlayer(int i, float dt) {
    Player& p = pl_[i];
    Pelotari& pel = p.pel;
    bool canPlay = state_ == ST_SERVE || state_ == ST_RALLY || state_ == ST_POINT;
    if (canPlay) {
        if (p.bot) updateBot(i, dt);
        else readHuman(i);
    } else {
        p.ctl = Ctl();
        // Al acabar, banaka el perdedor se aparta (detrás del ganador, hacia la derecha de la pantalla) para no taparlo;
        // binaka el compañero del ganador se pone a su lado
        if ((state_ == ST_FINISH || state_ == ST_RESULTS) && !cfg_.training) {
            int w = member(leader(), 0);
            bool mate = team(i) == leader();
            if (i != w && (mate || !doubles_)) {
                Vec3 d = pl_[w].pel.pos + (mate ? Vec3(FINISH_MATE_X, 0, 0) : Vec3(-1.5f, 0, 1.8f)) - pel.pos;
                d.y = 0;
                float len = length(d);
                if (len > 0.1f) {
                    float k = fminf(len * 2.0f, 2.5f) / len;
                    p.ctl.mx = d.x * k / PLAYER_SPEED;
                    p.ctl.my = -d.z * k / PLAYER_SPEED;
                }
            }
        }
    }
    const Ctl& c = p.ctl;

    // Moverse (solo el Nunchuk) y apuntar (puntero; Z fija o suelta la mira)
    Vec3 want(c.mx * PLAYER_SPEED, 0, -c.my * PLAYER_SPEED);
    if (c.zDown && canPlay) {
        p.aimLocked = !p.aimLocked;
        audio::play(p.aimLocked ? SFX_OK : SFX_MOVE, p.bot ? 0.15f : 0.45f, p.aimLocked ? 1.25f : 1.0f);
        // al soltarla, salta otra vez adonde apunta el puntero
    }
    p.swingHold = fmaxf(0.0f, p.swingHold - dt);
    if (c.whipStart && canPlay) {
        // El puntero sale disparado con el golpe: la mira se queda donde estaba hace AIM_SWING_LOOKBACK s
        float back = 0;
        int k = p.aimHistHead;
        for (int n = 0; n < AIM_HIST_N; n++) {
            k = (k + AIM_HIST_N - 1) % AIM_HIST_N;
            back += p.aimHistDt[k];
            if (back >= AIM_SWING_LOOKBACK) break;
        }
        if (!p.aimLocked) p.aim = p.aimTarget = p.aimHist[k];
        p.swingHold = AIM_SWING_HOLD;
    }
    if (c.pointer && !p.aimLocked && p.swingHold <= 0) p.aimTarget = c.pu;
    p.aim = approach(p.aim, p.aimTarget, AIM_RATE, dt);
    p.aimHist[p.aimHistHead] = p.aim;
    p.aimHistDt[p.aimHistHead] = dt;
    p.aimHistHead = (p.aimHistHead + 1) % AIM_HIST_N;
    p.aimGlow = approach(p.aimGlow, p.aimLocked ? 1.0f : 0.0f, 12, dt);
    if (state_ == ST_SERVE && server_ == i) want = Vec3(want.x, 0, 0);  // al sacar, solo de lado
    pel.vel = approachv(pel.vel, want, PLAYER_ACCEL, dt);
    if (canPlay) {
        // (la A con la que se salta la intro no saca: hace falta otra pulsación)
        if (state_ == ST_SERVE && server_ == i && c.aDown && stateT_ > 0.3f) startDrop(i);
        if (c.whipStart && rally_ && mustTeam_ == team(i) && ball_.live) {
            int side = ball_.pos.x < pel.pos.x ? -1 : 1;
            pel.swing(side, ball_.pos.y, 0.09f, fmaxf(c.strength, 0.5f));  // la pala ya va hacia la pelota
            audio::play(SFX_WHOOSH, 0.3f, frand(1.15f, 1.3f), clampv(pel.pos.x / 6.0f, -1.0f, 1.0f));
        }
        if (c.whip) tryHit(i);
    }

    // Golpe que llegó pronto: la pelota llega ahora a su lado
    if (p.pending) {
        p.pendingT -= dt;
        if (p.pendingT <= 0) {
            p.pending = false;
            if (rally_ && mustTeam_ == team(i) && ball_.hittable()) doHit(i, p.pendingHit);
        }
    }

    pel.pos += pel.vel * dt;
    pel.pos.x = clampv(pel.pos.x, XL + 0.35f, XR + 4.0f);
    pel.pos.z = clampv(pel.pos.z, 1.5f, COURT_LEN + 3.0f);

    // Preparar la pala cuando le toca y la pelota viene
    if (rally_ && mustTeam_ == team(i) && (!p.bot || teamHitter_ == i) && !ball_.needFrontis) {
        int side = ball_.pos.x < pel.pos.x ? -1 : 1;
        float near = 1.0f - smooth01((length(ball_.pos - pel.pos) - 2.5f) / 9.0f);
        pel.prepare(side, ball_.pos.y, ball_.vel.z > 0 || ball_.drop ? near : 0);
    } else {
        pel.prepare(1, 1.0f, 0);
    }
    pel.update(dt);
    p.lastShow = fmaxf(0.0f, p.lastShow - dt * 0.55f);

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

void PalaScene::enterResults() {
    state_ = ST_RESULTS;
    stateT_ = 0;
    resultsT_ = 0;
    resultsMenu_ = ui::ListMenu();
    resultsMenu_.count = 2;
    resultsMenu_.horizontal = true;
    audio::play(SFX_CHEER, 0.6f);
    fronton_.cheer(3.0f);
}

void PalaScene::update(float dt) {
    time_ += dt;
    u32 downAll = input::allDown();

    if (paused_ && sure_.open) {
        int r = sure_.update(dt, downAll);
        if (r == 1) (sure_.action == 2 ? scenes::goMatch(makePalaScene, cfg_) : scenes::go(makeMainMenu()));
        return;
    }
    if (paused_) {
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
    if (state_ != ST_RESULTS && !cfg_.demo && (downAll & WPAD_BUTTON_PLUS)) {
        paused_ = true;
        pauseMenu_ = ui::ListMenu();
        pauseMenu_.count = 4;
        input::stopRumble();
        audio::play(SFX_OK, 0.6f);
        return;
    }
    // Sin Nunchuk no se juega: todo quieto hasta que se conecte
    // Sin el Wii Remote de un humano, o sin Nunchuk, no se juega: todo quieto hasta que se conecte
    if (state_ != ST_RESULTS && (missing() || needsNunchuk())) {
        input::stopRumble();
        // Mientras falte el Nunchuk, cada 3 s se reinicia ese mando sin IR por si lo acaban de enchufar
        waitNunchuk_ += dt;
        if (needsNunchuk() && waitNunchuk_ > 3.0f) {
            waitNunchuk_ = 0;
            for (int i = 0; i < n_; i++)
                if (!pl_[i].bot && !input::pad(padFor(pl_[i])).nunchuk) input::refreshExpansion(padFor(pl_[i]));
        }
        return;
    }
    waitNunchuk_ = 0;

    if (hitstop_ > 0) {
        hitstop_ -= dt;
        return;
    }

    stateT_ += dt;
    switch (state_) {
        case ST_INTRO:
            if (stateT_ > PALA_INTRO_T || (stateT_ > 0.6f && (downAll & WPAD_BUTTON_A))) {
                state_ = ST_SERVE;
                stateT_ = 0;
                audio::play(SFX_BELL, 0.5f);
            }
            break;
        case ST_SERVE:
        case ST_RALLY:
            break;
        case ST_POINT:
            if (stateT_ > 2.2f) {
                bool over = !cfg_.training && (teamScore_[0] >= target_ || teamScore_[1] >= target_);
                if (over) {
                    state_ = ST_FINISH;
                    stateT_ = 0;
                    audio::play(SFX_BELL, 0.7f);
                    audio::play(SFX_CHEER, 0.6f);
                    fronton_.cheer(3.0f);
                    for (int i = 0; i < n_; i++)
                        pl_[i].pel.setMood(team(i) == leader() ? Pelotari::MOOD_HAPPY : Pelotari::MOOD_SAD);
                } else {
                    resetPositions();
                    state_ = ST_SERVE;
                    stateT_ = 0;
                }
            }
            break;
        case ST_FINISH:
            if (stateT_ > 3.0f || (stateT_ > 1.0f && (downAll & WPAD_BUTTON_A))) enterResults();
            break;
        case ST_RESULTS:
            resultsT_ += dt;
            if (resultsT_ > 0.8f) {
                int r = resultsMenu_.update(dt, downAll);
                if (r == 0) scenes::goMatch(makePalaScene, cfg_);
                else if (r == 1 || r == -2) scenes::go(makeMainMenu());
            }
            break;
    }

    // Pelota: física, reglas, historial (para los golpes tardíos) y estela
    if (ball_.live) {
        BallEvent ev[8];
        int k = ball_.step(dt, ev, 8);
        sinceBounce_ += dt;
        for (int e = 0; e < k; e++) onBallEvent(ev[e]);
        histAcc_ += dt;
        while (histAcc_ >= HIST_DT) {
            histAcc_ -= HIST_DT;
            histHead_ = (histHead_ + 1) % HIST_N;
            hist_[histHead_] = ball_.pos;
            histOk_[histHead_] = rally_ && ball_.hittable();
            histBnc_[histHead_] = (unsigned char)clampv(ball_.bounces, 0, 9);
            histSince_[histHead_] = sinceBounce_;
        }
        path_.predict(ball_, 2.5f, sinceBounce_);
        memmove(trail_ + 1, trail_, sizeof(Vec3) * (TRAIL_N - 1));
        trail_[0] = ball_.pos;
        trailN_ = trailN_ < TRAIL_N ? trailN_ + 1 : TRAIL_N;
        if (!rally_ && state_ == ST_POINT && stateT_ > 1.6f) ball_.live = false;
    } else {
        path_.n = 0;
        path_.landing = -1;
        for (bool& ok : histOk_) ok = false;
    }

    for (int i = 0; i < n_; i++) updatePlayer(i, dt);
    // No se atraviesan: cada uno se aparta la mitad
    for (int a = 0; a < n_; a++)
        for (int b = a + 1; b < n_; b++) {
            Vec3 d = pl_[b].pel.pos - pl_[a].pel.pos;
            d.y = 0;
            float len = length(d);
            if (len < PLAYER_GAP) {
                Vec3 dir = len > 0.01f ? d * (1.0f / len) : Vec3(1, 0, 0);
                Vec3 push = dir * ((PLAYER_GAP - len) * 0.5f);
                pl_[a].pel.pos -= push;
                pl_[b].pel.pos += push;
            }
        }
    fronton_.update(dt);
    for (int i = 0; i < numLabels_; i++) labels_[i].t += dt;
    while (numLabels_ > 0 && labels_[0].t > 1.3f) {
        memmove(labels_, labels_ + 1, sizeof(FloatLabel) * (numLabels_ - 1));
        numLabels_--;
    }
    for (Fx& f : fx_) f.t += dt;
    newRecord_ = fmaxf(0.0f, newRecord_ - dt);
    shake_ = approach(shake_, 0, 10, dt);
    updateCamera(dt);
}

// ¿Cabe el punto q en la pantalla con la cámara en `eye` mirando a lo largo de -dir?
bool PalaScene::inView(const Vec3& eye, const Vec3& q) const {
    // La cámara mira a target + CAM_LOOK_UP: su dirección real depende de la distancia (aproximada con la del objetivo)
    Vec3 dir = normalize(Vec3(CAM_DIR_X, CAM_DIR_Y, CAM_DIR_Z));
    Vec3 f = normalize(-dir * camDistTry_ + Vec3(0, CAM_LOOK_UP, 0));
    Vec3 v = q - eye;
    float z = dot(v, f);
    if (z < 1.0f) return false;
    Vec3 right = normalize(cross(f, Vec3(0, 1, 0)));
    Vec3 up = cross(right, f);
    float t = tanf(camFovTry_ * 0.5f * DEG) * CAM_MARGIN;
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
    Vec3 ball = ball_.live ? ball_.pos : me + Vec3(0.4f, 0.2f, -1.5f);
    ball.y = clampv(ball.y, 0.0f, 4.0f);
    // Tras el tanto la pelota está muerta: la cámara se queda con el pelotari
    bool deadBall = state_ == ST_POINT || !ball_.live;
    Vec3 target = lerpv(me, ball, deadBall ? 0.15f : CAM_BALL_WEIGHT);
    float zk = clampv(ball.z / COURT_LEN, 0.0f, 1.0f);
    float dist = lerpf(CAM_DIST_NEAR, CAM_DIST_FAR, smooth01(zk));
    if (state_ == ST_SERVE || (state_ == ST_RALLY && ball_.drop)) dist = CAM_DIST_NEAR + 1.0f;
    // Que quepan el que golpea (pies y cabeza), la pelota y los humanos: primero se abre el ángulo, luego se aleja
    float fov = CAM_FOV;
    for (int k = 0; k < 60 && dist < CAM_DIST_MAX; k++) {
        Vec3 eye = target + dir * dist;
        camDistTry_ = dist;
        camFovTry_ = fov;
        bool ok = inView(eye, pl_[focus].pel.pos) && inView(eye, pl_[focus].pel.pos + Vec3(0, 1.7f, 0)) &&
                  (deadBall || inView(eye, ball));
        // Los humanos siempre; al sacar, los dos (que se vea al que resta)
        for (int i = 0; i < n_; i++)
            if (!pl_[i].bot || state_ == ST_SERVE) ok = ok && inView(eye, pl_[i].pel.pos) && inView(eye, pl_[i].pel.pos + Vec3(0, 1.7f, 0));
        if (ok) break;
        if (fov < CAM_FOV_MAX) fov += 2.0f;
        else dist += 0.5f;
    }
    if (state_ == ST_INTRO) {
        // la presentación la hace draw(); aquí la cámara ya espera en su sitio de juego
        camTarget_ = target;
        camDist_ = dist;
        camFov_ = fov;
        return;
    } else if (state_ == ST_FINISH || state_ == ST_RESULTS) {
        dist = CAM_DIST_NEAR + 2.0f;
        fov = CAM_FOV;
        target = pl_[member(leader(), 0)].pel.pos + Vec3(0, 0.9f, 0);
    }
    camTarget_ = approachv(camTarget_, target, CAM_RATE, dt);
    camDist_ = approach(camDist_, dist, CAM_RATE * 0.8f, dt);
    camFov_ = approach(camFov_, state_ == ST_INTRO || state_ == ST_FINISH || state_ == ST_RESULTS ? CAM_FOV : fov, CAM_RATE, dt);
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
    if (state_ == ST_FINISH || state_ == ST_RESULTS) {
        // Final (estilo Resort): de frente al ganador, desde el frontis; en los resultados, a la izquierda del panel
        // Binaka, entre los dos ganadores (el compañero se pone a su lado) y un poco más lejos
        Vec3 w = pl_[member(leader(), 0)].pel.pos;
        if (doubles_) w = w + Vec3(FINISH_MATE_X * 0.5f, 0, 0);
        float back = doubles_ ? 4.8f : 3.6f;
        float k = smooth01((state_ == ST_FINISH ? stateT_ : 3.0f + resultsT_) / 1.2f);
        float side = state_ == ST_RESULTS ? smooth01(resultsT_ / 0.6f) : 0;
        Vec3 e(w.x + 0.8f, 1.5f, w.z - back), t = w + Vec3((doubles_ ? -1.9f : -1.1f) * side, 0.85f, 0);  // mirando a +Z: la derecha es −X
        cam.eye = lerpv(cam.eye, e, k);
        cam.target = lerpv(cam.target, t, k);
        cam.fov = lerpf(camFov_, 40.0f, k);
    }
    if (state_ == ST_INTRO && !cfg_.demo) {
        // Presentación (estilo Resort): el frontón de Urteta desde lo alto de las gradas, junto a las columnas, mirando
        // al frontis con el tejado de madera encima; de ahí baja a la cancha
        float a = smooth01(stateT_ / PALA_INTRO_T), k = smooth01((stateT_ - 1.3f) / (PALA_INTRO_T - 1.4f));
        Vec3 e0 = lerpv(Vec3(XR + 2.6f, 3.7f, 27.0f), Vec3(XR + 2.2f, 4.1f, 21.0f), a), t0(-2.0f, 6.2f, 1.0f);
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
    gfx::setFog(false);

    for (int i = 0; i < n_; i++) world.drawShadow(pl_[i].pel.pos, 0.36f, 0.36f);
    if (ball_.live) {
        world.drawShadow(Vec3(ball_.pos.x, 0, ball_.pos.z), 0.1f, 0.1f);
        // Ayuda: dónde va a botar
        if (SHOW_LANDING && !save::data().settings.hideLanding && rally_ && path_.landing >= 0) {
            static Mesh ring;
            if (!ring.valid()) {
                MeshBuilder b;
                const int N = 28;
                const Color c = rgba(0xFF, 0xFF, 0xFF, 170);
                for (int i = 0; i < N; i++) {
                    float a0 = i * 2 * PI / N, a1 = (i + 1) * 2 * PI / N;
                    Vec3 i0(cosf(a0) * 0.75f, 0, sinf(a0) * 0.75f), o0(cosf(a0), 0, sinf(a0));
                    Vec3 i1(cosf(a1) * 0.75f, 0, sinf(a1) * 0.75f), o1(cosf(a1), 0, sinf(a1));
                    b.tri(i0, o0, o1, c, Vec3(0, 1, 0));
                    b.tri(i0, o1, i1, c, Vec3(0, 1, 0));
                }
                b.build(ring);
            }
            const Vec3& l = path_.p[path_.landing];
            float r = 0.32f * (1.0f + 0.12f * sinf(time_ * 9));
            gfx::setLighting(false);
            gfx::setBlend(true);
            gfx::setDepth(true, false);
            gfx::drawMesh(ring, Xf().translate(Vec3(l.x, 0.02f, l.z)).scale(r));
            gfx::setDepth(true, true);
            gfx::setBlend(false);
            gfx::setLighting(true);
        }
    }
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
        for (int k = 2; k < trailN_; k += 1)
            gfx::drawMesh(ghostMesh, Xf().translate(trail_[k]).scale(BALL_DRAW_R * (1.0f - k / (float)TRAIL_N * 0.7f)));
        gfx::setLighting(true);
        gfx::setDepth(true, true);
        gfx::setBlend(false);
        gfx::drawMesh(ballMesh, Xf().translate(ball_.pos).scale(BALL_DRAW_R));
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
    if (state_ == ST_RESULTS) drawResults();
    if (paused_) drawPause();
    if (paused_) sure_.draw(sure_.action == 2 ? txt::SURE_RESTART : txt::SURE_QUIT);
}

// Efectos en 2D sobre la escena: estela de la pala, anillos en el frontis, chispas del golpe y la mira
void PalaScene::drawEffects2D() {
    // Contorno de la pelota para que se lea siempre sobre el suelo claro y el frontis
    if (ball_.live) {
        Vec3 f = normalize(camTargetDraw_ - camEyeDraw_);
        Vec3 up = normalize(cross(normalize(cross(f, Vec3(0, 1, 0))), f));
        float sx, sy, ux, uy;
        if (gfx::project(ball_.pos, sx, sy) && gfx::project(ball_.pos + up * BALL_DRAW_R, ux, uy)) {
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
    // Mira de cada humano en la pared (más viva y con candado cuando está fijada con Z)
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        if (!p.showAim || !(state_ == ST_RALLY || state_ == ST_SERVE)) continue;
        float sx, sy;
        int type = shotTypeOf(p.ctl);
        if (!gfx::project(aimPoint(p.aim, aimHeight(type)), sx, sy)) continue;
        Color col = FAV_COLORS[p.prof->color % NUM_COLORS];
        float g = p.aimGlow, pulse = 1.0f + 0.12f * sinf(time_ * 10) * g;
        float r = (16 + 8 * g) * pulse;
        gfx::ring(sx, sy, r, r + 4 + 2 * g, withAlpha(rgba(0x20, 0x30, 0x40), 0.35f + 0.4f * g), 24);
        gfx::ring(sx, sy, r - 3, r + 2 + 2 * g, withAlpha(col, 0.45f + 0.55f * g), 24);
        gfx::rect(sx - 1, sy - r - 6, 2, 10, withAlpha(col, 0.5f + 0.5f * g));
        gfx::rect(sx - 1, sy + r - 4, 2, 10, withAlpha(col, 0.5f + 0.5f * g));
        gfx::rect(sx - r - 6, sy - 1, 10, 2, withAlpha(col, 0.5f + 0.5f * g));
        gfx::rect(sx + r - 4, sy - 1, 10, 2, withAlpha(col, 0.5f + 0.5f * g));
        float named = fmaxf(g, p.ctl.a || p.ctl.b ? 1.0f : 0.0f);
        if (named > 0.5f) font::draw(txt::SHOT_NAMES[type], sx, sy + r + 6, 20, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_CENTER, named);
        if (g > 0.05f) {
            // candado: la mira no sigue al puntero
            float lx = sx + r + 12, ly = sy - r - 8;
            gfx::arc(lx, ly - 4, 5, 8, PI, 2 * PI, withAlpha(rgba(0x20, 0x30, 0x40), g), 10);
            gfx::arc(lx, ly - 4, 5.5f, 7.5f, PI, 2 * PI, withAlpha(UI_WHITE, g), 10);
            gfx::roundRect(lx - 9, ly - 4, 18, 14, 4, withAlpha(col, g));
            gfx::rect(lx - 1, ly, 2, 5, withAlpha(UI_WHITE, g));
            // y adónde apunta el puntero ahora (un punto pequeño)
            float qx = p.ptrX, qy = p.ptrY;
            bool ok = p.ptrOk;
            if (p.bot) ok = gfx::project(aimPoint(p.ctl.pu, aimHeight(type)), qx, qy);
            if (ok) {
                gfx::circle(qx, qy, 7, withAlpha(rgba(0x20, 0x30, 0x40), 0.5f * g), 12);
                gfx::circle(qx, qy, 4.5f, withAlpha(col, 0.8f * g), 12);
            }
        }
    }
}

void PalaScene::drawHud() {
    const float W = gfx::screenW();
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
    if (state_ == ST_RESULTS) return;

    // Marcador (estilo Resort: placa de cristal con los dos nombres y los tantos grandes)
    if (cfg_.training) {
        gfx::roundRectGrad(30, 22, 250, 78, 22, UI_GLASS_TOP, UI_GLASS_BOTTOM);
        font::plain(txt::STREAK, 52, 30, 22, UI_TEAL);
        snprintf(buf, sizeof(buf), "%d", streak_);
        font::draw(buf, 52, 50, 44, UI_WHITE, UI_TEAL);
        font::plain(txt::BEST, 258, 30, 22, UI_TEAL, ALIGN_RIGHT);
        snprintf(buf, sizeof(buf), "%d", best_);
        font::draw(buf, 258, 50, 44, UI_WHITE, UI_TEAL, ALIGN_RIGHT);
    } else {
        float pw = doubles_ ? 580 : 470, px = W / 2 - pw / 2, py = 18;
        gfx::roundRect(px - 3, py - 3, pw + 6, 82, 26, rgba(0x10, 0x60, 0x90, 120));
        gfx::roundRectGrad(px, py, pw, 76, 24, UI_GLASS_TOP, UI_GLASS_BOTTOM);
        for (int i = 0; i < 2; i++) {
            const Player& p = pl_[member(i, 0)];
            bool left = i == 0;
            Align al = left ? ALIGN_LEFT : ALIGN_RIGHT;
            Color col = FAV_COLORS[p.prof->color % NUM_COLORS];
            float nx = left ? px + 46 : px + pw - 46;
            if (!doubles_) {
                gfx::roundRect(left ? px + 14 : px + pw - 30, py + 16, 16, 44, 8, col);
                font::plain(p.prof->name, nx, py + 12, 26, UI_TEXT, al);
                if (p.bot) {
                    snprintf(buf, sizeof(buf), "%s · %s", txt::CPU, txt::LEVELS[clampv(cfg_.level, 0, 2)]);
                    font::plain(buf, nx, py + 43, 17, UI_TEXT_LIGHT, al);
                }
            } else {
                // Binaka: los dos nombres, cada uno con su color (y "CPU" pequeño si lo es)
                for (int k = 0; k < 2; k++) {
                    const Player& q = pl_[member(i, k)];
                    float ly = py + 8 + k * 30;
                    gfx::roundRect(left ? px + 14 : px + pw - 30, ly + 4, 16, 24, 8, FAV_COLORS[q.prof->color % NUM_COLORS]);
                    font::plain(q.prof->name, nx, ly, 22, UI_TEXT, al);
                    if (q.bot) {
                        float w = font::width(q.prof->name, 22);
                        font::plain(txt::CPU, left ? nx + w + 8 : nx - w - 8, ly + 6, 14, UI_TEXT_LIGHT, al);
                    }
                }
            }
            if (team(server_) == i) gfx::circle(left ? px + 22 : px + pw - 22, py + 68, 6, rgba(0xF6, 0xF4, 0xEC), 12);
            snprintf(buf, sizeof(buf), "%d", teamScore_[i]);
            float pop = lastWinner_ == i && state_ == ST_POINT ? 1.0f + 0.25f * (1 - smooth01(stateT_ / 0.5f)) : 1.0f;
            font::draw(buf, W / 2 + (left ? -40 : 40), py + 12 - 6 * (pop - 1), 50 * pop, UI_WHITE, UI_TEAL, ALIGN_CENTER);
        }
        font::plain("-", W / 2, py + 16, 40, UI_TEAL, ALIGN_CENTER);
        snprintf(buf, sizeof(buf), txt::POINTS_N, target_);
        font::draw(buf, W / 2, py + 80, 18, UI_WHITE, UI_TEAL, ALIGN_CENTER);
    }

    // Flecha sobre quien tiene que dar (binaka, sobre los dos del equipo)
    for (int k = 0; rally_ && n_ > 1 && k < teamSize(); k++) {
        const Player& p = pl_[member(mustTeam_, k)];
        float sx, sy;
        if (gfx::project(p.pel.pos + Vec3(0, 2.0f, 0), sx, sy)) {
            float b = 4 * sinf(time_ * 8);
            Color c = FAV_COLORS[p.prof->color % NUM_COLORS];
            gfx::triangle(sx - 13, sy - 20 + b, sx + 13, sy - 20 + b, sx, sy + b, UI_WHITE);
            gfx::triangle(sx - 9, sy - 17 + b, sx + 9, sy - 17 + b, sx, sy - 4 + b, c);
        }
    }

    // Abajo, un hueco por humano: con 1-2, a izquierda y derecha como siempre; con 3-4, en fila y en pequeño
    int nh = 0, hk[MAXP] = {0, 0, 0, 0};
    for (int i = 0; i < n_; i++)
        if (!pl_[i].bot) hk[i] = nh++;
    bool compact = nh >= 3;
    float slotW = compact ? W / nh : W;
    auto slotX = [&](int i) {
        if (n_ == 1) return W / 2;
        if (compact) return slotW * (hk[i] + 0.5f);
        return nh == 2 && hk[i] == 1 ? W * 0.73f : W * 0.27f;
    };

    // Último golpe de cada humano: momento (goiz / berandu, con la zona buena) y sitio (cerca / lejos)
    for (int i = 0; i < n_; i++) {
        const Player& p = pl_[i];
        if (p.bot || p.lastShow <= 0) continue;
        float a = smooth01(p.lastShow * 3);
        float cx = slotX(i), cy = 420, w = compact ? fminf(200.0f, slotW - 80) : 200;
        gfx::roundRect(cx - w / 2 - 34 - (compact ? 0 : 36), cy - 30, w + 68 + (compact ? 0 : 72), 60, 18, withAlpha(rgba(0x10, 0x30, 0x48, 150), a));
        if (compact) gfx::roundRect(cx - w / 2 - 30, cy - 26, 6, 52, 3, withAlpha(FAV_COLORS[p.prof->color % NUM_COLORS], a));
        auto bar = [&](float y, float v, float good, const char* lo, const char* hi, const char* name) {
            if (compact) lo = "<", hi = ">";  // en pequeño no caben "Berandu" / "Goiz"
            gfx::roundRect(cx - w / 2, y - 4, w, 8, 4, withAlpha(rgba(255, 255, 255, 120), a));
            gfx::roundRect(cx - good * w / 2, y - 4, good * w, 8, 4, withAlpha(UI_GREEN, a));
            float mx = cx + clampv(v, -1.0f, 1.0f) * w / 2;
            gfx::circle(mx, y, 7, withAlpha(UI_GOLD, a), 14);
            font::plain(lo, cx - w / 2 - 8, y - 10, 17, withAlpha(UI_WHITE, a), ALIGN_RIGHT);
            font::plain(hi, cx + w / 2 + 8, y - 10, 17, withAlpha(UI_WHITE, a), ALIGN_LEFT);
            (void)name;
        };
        float hw = HIT_WINDOW * lerpf(WINDOW_SOFT, WINDOW_STRONG, p.last.strength);
        bar(cy - 12, p.last.tau / hw, SWEET_TIME / HIT_WINDOW, txt::LATE, txt::EARLY, txt::TIME);
        bar(cy + 12, (p.last.dist - SWEET_DIST) / (REACH - SWEET_DIST), SWEET_DIST_TOL / (REACH - SWEET_DIST), "<", ">", txt::PLACE);
    }

    // Tipo de golpe que se va a hacer (según los botones) para cada humano en juego
    if (state_ == ST_RALLY || state_ == ST_SERVE) {
        for (int i = 0; i < n_; i++) {
            const Player& p = pl_[i];
            if (p.bot || p.lastShow > 0.3f) continue;
            int type = shotTypeOf(p.ctl);
            float cx = slotX(i), cy = 428;
            if (compact) {
                // Solo el golpe elegido, en una pastilla del color del jugador
                float pw = fminf(150.0f, slotW - 16);
                gfx::roundRect(cx - pw / 2, cy - 16, pw, 32, 16, rgba(0x10, 0x30, 0x48, 150));
                gfx::roundRect(cx - pw / 2 + 4, cy - 12, 8, 24, 4, FAV_COLORS[p.prof->color % NUM_COLORS]);
                font::plain(txt::SHOT_NAMES[type], cx + 6, cy - 11, 19, type == SHOT_MID ? rgba(0xD0, 0xE0, 0xE8) : UI_WHITE, ALIGN_CENTER);
                continue;
            }
            const char* keys[3] = {"B", "", "A"};
            for (int t = 0; t < 3; t++) {
                float x = cx + (t - 1) * 104;
                bool on = t == type;
                gfx::roundRect(x - 48, cy - 16, 96, 32, 16, on ? UI_TEAL : rgba(0x10, 0x30, 0x48, 110));
                if (keys[t][0]) ui::buttonIcon(x - 33, cy, keys[t], 11, on ? UI_TEAL_GLOW : rgba(0x80, 0x88, 0x94));
                font::plain(txt::SHOT_NAMES[t], x + (keys[t][0] ? 10 : 0), cy - 11, 19, on ? UI_WHITE : rgba(0xD0, 0xE0, 0xE8), ALIGN_CENTER);
            }
        }
    }

    // Saque (en el entrenamiento, a la izquierda de la tarjeta "Nola jo")
    // También en el primer saque de la lehiaketa si juega algún humano
    bool anyHuman = false;
    for (int i = 0; i < n_; i++) anyHuman |= !pl_[i].bot;
    bool firstPoint = !cfg_.training && teamScore_[0] + teamScore_[1] == 0;
    bool howTo = (cfg_.training || firstPoint) && (state_ == ST_SERVE || (state_ == ST_INTRO && stateT_ > PALA_INTRO_T - 1.0f)) &&
                 anyHuman;
    if (state_ == ST_SERVE && !pl_[server_].bot) {
        // Abajo a la derecha, sobre la contracancha: arriba están el frontis y la mira
        float cx = W * 0.78f, cy = 286;
        float s = 1.0f + 0.04f * sinf(time_ * 6);
        font::draw(txt::SERVE, cx, cy, 46 * s, UI_GOLD, rgba(0x60, 0x30, 0x10), ALIGN_CENTER);
        float tw = font::width(txt::SERVE_HOW, 24);
        font::draw(txt::SERVE_HOW, cx + 13, cy + 52, 24, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_CENTER);
        ui::buttonIcon(cx - tw / 2 - 6, cy + 66, "A", 13);
    }
    if (howTo) drawHowTo();
    if (state_ == ST_POINT && !cfg_.training && lastWinner_ >= 0 && stateT_ > 0.5f) {
        float a = smooth01((stateT_ - 0.5f) / 0.3f);
        char name[48];
        teamName(lastWinner_, name, sizeof(name));
        snprintf(buf, sizeof(buf), txt::POINT_FOR, name);
        font::draw(buf, W / 2, 140, doubles_ ? 38 : 44, UI_WHITE, UI_TEAL, ALIGN_CENTER, a);
        // El kantaria: el tanteo cantado, primero el que va ganando
        int hi = teamScore_[leader()], lo = teamScore_[1 - leader()];
        char second[24];
        snprintf(second, sizeof(second), "%s", txt::NUMBERS[clampv(lo, 0, 22)]);
        second[0] = (char)(second[0] - 'A' + 'a');  // "Bi eta zero!": la segunda, en minúscula (todas empiezan por A-Z)
        snprintf(buf, sizeof(buf), txt::CHANT, txt::NUMBERS[clampv(hi, 0, 22)], second);
        float s = 1.0f + 0.04f * sinf(time_ * 5);
        font::draw(buf, W / 2, 196, 32 * s, UI_GOLD, rgba(0x60, 0x30, 0x10), ALIGN_CENTER, smooth01((stateT_ - 0.8f) / 0.3f));
    }
    if (state_ == ST_INTRO) {
        float a = smooth01(stateT_ / 0.4f) * (1 - smooth01((stateT_ - 2.0f) / 0.4f));
        font::draw(cfg_.training ? txt::TRAINING : txt::COMPETITION, W / 2, 130, 56, UI_WHITE, UI_TEAL, ALIGN_CENTER, a);
        if (cfg_.training) snprintf(buf, sizeof(buf), "%s", txt::PALA_TRAINING_SUB);
        else snprintf(buf, sizeof(buf), txt::POINTS_N, target_);
        font::draw(buf, W / 2, 196, 30, UI_WHITE, UI_TEAL, ALIGN_CENTER, a);
        font::draw(txt::PALA_PLACE, W / 2, 400, 26, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_CENTER, a);
    } else if (state_ == ST_FINISH) {
        float s = easeOutBack(clampv(stateT_ / 0.3f, 0.0f, 1.0f));
        char name[48];
        teamName(leader(), name, sizeof(name));
        snprintf(buf, sizeof(buf), "%s: %s!", txt::WINNER, name);
        font::draw(buf, W / 2, 130, (doubles_ ? 42 : 52) * s + 1, UI_GOLD, rgba(0x80, 0x30, 0x10), ALIGN_CENTER);
    }

    if (newRecord_ > 0) {
        float s = 1 + 0.05f * sinf(time_ * 8);
        font::draw(txt::NEW_RECORD, W / 2, 200, 40 * s, UI_GOLD, rgba(0x80, 0x30, 0x10), ALIGN_CENTER, smooth01(newRecord_ * 2));
    }
    if (int m = missing()) {
        snprintf(buf, sizeof(buf), txt::CONNECT_REMOTE, m);
        drawConnectOverlay(buf, txt::REMOTE_LOST);
    } else if (needsNunchuk()) {
        drawConnectOverlay(txt::CONNECT_NUNCHUK, txt::NUNCHUK_NEEDED);
    }
}

// Tarjeta "Nola jo" del entrenamiento: los controles de la pala
void PalaScene::drawHowTo() {
    float pw = HOWTO_W, ph = 36 + txt::PALA_HOW_N * 32, px = 20, py = 112;
    gfx::roundRectGrad(px, py, pw, ph, 20, UI_GLASS_TOP, UI_GLASS_BOTTOM);
    font::plain(txt::HOW_TO, px + pw / 2, py + 6, 26, UI_TEAL, ALIGN_CENTER);
    for (int i = 0; i < txt::PALA_HOW_N; i++) {
        float y = py + 40 + i * 32;
        font::plain(txt::PALA_HOW[i][0], px + 14, y, 19, UI_TEXT);
        font::plain(txt::PALA_HOW[i][1], px + 128, y + 2, 16, UI_TEXT_LIGHT);
    }
}

void PalaScene::drawResults() {
    // Panel a la derecha: a la izquierda, el ganador celebrándolo (la cámara lo pone ahí)
    const float W = gfx::screenW();
    char buf[64];
    float a = smooth01(resultsT_ / 0.4f);
    ui::fade(0.2f * a);
    float pw = fminf(500.0f, W * 0.6f), ph = 70 + 2 * 66 + 84;
    float px = W - pw - 24 + (1 - easeOutCubic(resultsT_ / 0.5f)) * 80, py = 46;
    ui::panel(px, py, pw, ph);
    font::plain(txt::RESULTS, px + pw / 2, py + 14, 34, UI_TEXT, ALIGN_CENTER);
    int first = leader();
    char name[48];
    for (int r = 0; r < 2; r++) {
        int t = r == 0 ? first : 1 - first;
        float y = py + 64 + r * 66;
        if (r == 0) gfx::roundRect(px + 14, y - 4, pw - 28, 62, 16, rgba(0xFF, 0xF0, 0xB8));
        snprintf(buf, sizeof(buf), "%d.", r + 1);
        font::plain(buf, px + 28, y + 4, 28, r == 0 ? rgba(0xD8, 0x98, 0x10) : UI_TEXT_LIGHT);
        // Un punto por pelotari (binaka, dos) y las estadísticas del equipo
        int greats = 0, biparetas = 0;
        for (int k = 0; k < teamSize(); k++) {
            const Player& p = pl_[member(t, k)];
            ui::colorDot(px + 76 + (teamSize() == 2 ? (k ? 7 : -7) : 0), y + 20 + (teamSize() == 2 ? (k ? 8 : -8) : 0), teamSize() == 2 ? 8 : 10, FAV_COLORS[p.prof->color % NUM_COLORS]);
            greats += p.greats;
            biparetas += p.biparetas;
        }
        teamName(t, name, sizeof(name));
        font::plain(name, px + 96, y + 4 + (doubles_ ? 3 : 0), doubles_ ? 24 : 28, UI_TEXT);
        snprintf(buf, sizeof(buf), "%d", teamScore_[t]);
        font::plain(buf, px + pw - 30, y + 4, 30, UI_TEXT, ALIGN_RIGHT);
        snprintf(buf, sizeof(buf), txt::STATS_LINE, greats, biparetas);
        font::plain(buf, px + 96, y + 35, 17, UI_TEXT_LIGHT);
    }
    snprintf(buf, sizeof(buf), txt::LONGEST_RALLY, longestRally_);
    font::plain(buf, px + pw / 2, py + ph - 78, 19, UI_TEXT_LIGHT, ALIGN_CENTER);
    teamName(first, name, sizeof(name));
    snprintf(buf, sizeof(buf), "%s: %s!", txt::WINNER, name);
    font::draw(buf, px + pw / 2, py + ph - 48, doubles_ ? 26 : 32, UI_GOLD, rgba(0x80, 0x30, 0x10), ALIGN_CENTER, a);
    float bw = (pw - 16) / 2, by = py + ph + 42;
    ui::menuButton(resultsMenu_, 0, px + bw / 2, by, bw, 58, txt::PLAY_AGAIN);
    ui::menuButton(resultsMenu_, 1, px + pw - bw / 2, by, bw, 58, txt::TO_MENU);
}

void PalaScene::drawPause() {
    const float W = gfx::screenW();
    ui::fade(0.5f);
    float pw = 420, ph = 370;
    ui::panel(W / 2 - pw / 2, 240 - ph / 2, pw, ph);
    font::plain(txt::PAUSE, W / 2, 240 - ph / 2 + 16, 36, UI_TEXT, ALIGN_CENTER);
    const char* items[4] = {txt::CONTINUE, txt::HOWTO, txt::RESTART, txt::TO_MENU};
    for (int i = 0; i < 4; i++) ui::menuButton(pauseMenu_, i, W / 2, 148 + i * 68, 320, 56, items[i]);
}

}  // namespace

Scene* makePalaScene(const MatchConfig& cfg) { return new PalaScene(cfg); }
