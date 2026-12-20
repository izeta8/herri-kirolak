// Posizioak (lehiaketa de los deportes por equipos: la pala): quién contra quién.
// Arriba, banaka / binaka (con 3-4 jugadores, siempre binaka). En medio, los dos equipos con sus huecos (binaka,
// aurrean y atzean): cada jugador mueve su Mii con la cruceta de SU mando (←/→ de equipo, ↑/↓ delante/atrás) o
// apuntando a un hueco y A; si el hueco es de otro jugador, se cambian. Los huecos libres los juega la CPU.
// Abajo, los tantos (10 / 15 / 22): al elegirlos empieza la partida. B vuelve a elegir pelotari.
#include <stdio.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/text.h"
#include "scenes/common.h"
#include "scenes/scenes.h"

namespace {

// Huecos (MatchConfig::slot): 0 = 1. taldea aurrean, 1 = 1. taldea atzean, 2 = 2. taldea aurrean, 3 = 2. taldea atzean
const float PANEL_Y = 160, PANEL_H = 214;  // los dos paneles de los equipos
const float FEET_Y = 308;                  // pies de los Miis (2D)
const float CAM_FOV = 21, CAM_DIST = 12;   // cámara de los Miis: lejos y estrecha, casi sin perspectiva
const Color TEAM_COLORS[2] = {0xD8343CFF, 0x2C7CD8FF};  // 1. taldea rojo, 2. taldea azul

class PositionsScene : public Scene {
public:
    explicit PositionsScene(const MatchConfig& cfg) : cfg_(cfg) {
        cfg_.training = false;
        nh_ = 0;
        for (int k = 0; k < MAX_PLAYERS; k++) nh_ += isHuman(cfg_, k);
        forced_ = nh_ >= 3;  // con 3-4 no caben banaka
        if (forced_) cfg_.doubles = true;
        fixSlots();
        menu_.count = 3;
        menu_.horizontal = true;
        menu_.sel = clampv(cfg_.rounds - 1, 0, 2);
        for (int k = 0; k < MAX_PLAYERS; k++) drawX_[k] = -1;
    }

    void update(float dt) override {
        t_ += dt;
        ui::usePointer();
        u32 all = input::allDown();
        if (all & WPAD_BUTTON_B) {
            audio::play(SFX_BACK, 0.7f);
            scenes::go(makeSetupScene(&cfg_));
            return;
        }
        bool usedA = false;
        if ((all & WPAD_BUTTON_MINUS) && !forced_) setDoubles(!cfg_.doubles);
        // Cada jugador con su mando: cruceta o puntero + A
        for (int k = 0; k < MAX_PLAYERS; k++) {
            if (!isHuman(cfg_, k)) continue;
            const input::Pad& in = input::pad(k);
            if (!in.connected) continue;
            int s = cfg_.slot[k], team = s / 2, row = s % 2;
            if (in.down & WPAD_BUTTON_LEFT) moveTo(k, 0 * 2 + (cfg_.doubles ? row : 0));
            if (in.down & WPAD_BUTTON_RIGHT) moveTo(k, 1 * 2 + (cfg_.doubles ? row : 0));
            if (cfg_.doubles && (in.down & WPAD_BUTTON_UP)) moveTo(k, team * 2);
            if (cfg_.doubles && (in.down & WPAD_BUTTON_DOWN)) moveTo(k, team * 2 + 1);
            if ((in.down & WPAD_BUTTON_A) && in.irValid) {
                for (int q = 0; q < 4; q++)
                    if (slotUsed(q) && hitSlot(q, in.irX, in.irY)) {
                        moveTo(k, q);
                        usedA = true;
                    }
                for (int f = 0; f < 2 && !forced_; f++)
                    if (inRect(in.irX, in.irY, toggleX(f) - 70, 114, 140, 30)) {
                        setDoubles(f == 1);
                        usedA = true;
                    }
            }
        }
        // Los tantos: A sobre uno (o, sin puntero, el marcado) empieza la partida. La cruceta es para moverse
        bool aOk = !usedA && (menu_.hovered() >= 0 || !ui::pointer().valid);
        int r = menu_.update(dt, all & (aOk ? WPAD_BUTTON_A : 0));
        if (r >= 0) {
            cfg_.rounds = r + 1;
            rememberSetup(cfg_);
            scenes::goMatch(sport(cfg_.sport).makeMatch, cfg_);
        }
    }

    void draw() override;

private:
    bool slotUsed(int s) const { return cfg_.doubles || s % 2 == 0; }
    // Humano que está en el hueco s (−1 = CPU)
    int humanAt(int s) const {
        for (int k = 0; k < MAX_PLAYERS; k++)
            if (isHuman(cfg_, k) && cfg_.slot[k] == s) return k;
        return -1;
    }

    // Que cada humano tenga un hueco válido y distinto (lo recordado puede no valer con este número de jugadores)
    void fixSlots() {
        static const int ORDER[2][4] = {{0, 2, -1, -1}, {0, 1, 2, 3}};
        bool taken[4] = {false, false, false, false};
        for (int k = 0; k < MAX_PLAYERS; k++) {
            int s = cfg_.slot[k];
            if (!isHuman(cfg_, k)) {
                cfg_.slot[k] = -1;
                continue;
            }
            if (s >= 0 && s < 4 && slotUsed(s) && !taken[s]) taken[s] = true;
            else cfg_.slot[k] = -1;
        }
        for (int k = 0; k < MAX_PLAYERS; k++) {
            if (!isHuman(cfg_, k) || cfg_.slot[k] >= 0) continue;
            for (int i = 0; i < 4; i++) {
                int s = ORDER[cfg_.doubles][i];
                if (s >= 0 && !taken[s]) {
                    cfg_.slot[k] = s;
                    taken[s] = true;
                    break;
                }
            }
        }
    }

    void setDoubles(bool d) {
        if (d == cfg_.doubles) return;
        cfg_.doubles = d;
        // A banaka: cada uno al de delante de su equipo (fixSlots resuelve si dos coinciden)
        if (!d)
            for (int k = 0; k < MAX_PLAYERS; k++)
                if (cfg_.slot[k] >= 0) cfg_.slot[k] = cfg_.slot[k] / 2 * 2;
        fixSlots();
        audio::play(SFX_MOVE, 0.6f);
    }

    void moveTo(int k, int s) {
        if (s == cfg_.slot[k] || !slotUsed(s)) return;
        int o = humanAt(s);
        if (o >= 0) cfg_.slot[o] = cfg_.slot[k];  // el hueco era de otro: se cambian
        cfg_.slot[k] = s;
        audio::play(SFX_MOVE, 0.7f, 1.1f);
        if (input::pad(k).connected) input::rumble(k, 0.04f);
    }

    // Dónde va cada hueco en la pantalla
    float panelX(int team) const { return team == 0 ? 24 : gfx::screenW() / 2 + 12; }
    float panelW() const { return gfx::screenW() / 2 - 36; }
    float slotX(int s) const {
        int team = s / 2;
        float px = panelX(team), pw = panelW();
        if (!cfg_.doubles) return px + pw / 2;
        return px + pw * (s % 2 == 0 ? 0.28f : 0.72f);
    }
    bool hitSlot(int s, float x, float y) const { return inRect(x, y, slotX(s) - 80, PANEL_Y + 20, 160, PANEL_H - 20); }
    static bool inRect(float x, float y, float rx, float ry, float rw, float rh) {
        return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
    }
    float toggleX(int f) const { return gfx::screenW() / 2 + (f == 0 ? -76 : 76); }

    void drawSteps();

    MatchConfig cfg_;
    ui::ListMenu menu_;
    int nh_ = 0;
    bool forced_ = false;
    float t_ = 0;
    float drawX_[MAX_PLAYERS];  // x en pantalla de cada humano (se desliza al cambiar de hueco)
};

void PositionsScene::draw() {
    const float W = gfx::screenW();
    char buf[64];
    gfx::begin2D();
    ui::background(t_);
    ui::header(txt::POSITIONS);
    drawSteps();
    float hw = fmaxf(font::width(txt::POS_HELP, 20), font::width(txt::POS_KEYS, 15)) + 40;
    gfx::roundRect(W / 2 - hw / 2, 64, hw, 44, 18, rgba(255, 255, 255, 190));
    font::plain(txt::POS_HELP, W / 2, 66, 20, UI_TEXT, ALIGN_CENTER);
    font::plain(txt::POS_KEYS, W / 2, 88, 15, UI_TEXT_LIGHT, ALIGN_CENTER);

    // Banaka / binaka
    for (int f = 0; f < 2; f++) {
        bool on = cfg_.doubles == (f == 1);
        if (forced_ && !on) continue;
        float cx = forced_ ? W / 2 : toggleX(f);
        gfx::roundRect(cx - 70, 114, 140, 30, 15, on ? UI_TEAL : rgba(255, 255, 255, 170));
        font::plain(f == 0 ? txt::SINGLES : txt::DOUBLES, cx, 116, 21, on ? UI_WHITE : UI_TEXT_LIGHT, ALIGN_CENTER);
    }
    if (!forced_) {
        ui::buttonIcon(W / 2 - 172, 129, "-", 12, rgba(0x80, 0x88, 0x94));
    }

    // Paneles de los equipos
    for (int team = 0; team < 2; team++) {
        float px = panelX(team), pw = panelW();
        gfx::roundRect(px - 3, PANEL_Y - 3, pw + 6, PANEL_H + 6, 24, withAlpha(TEAM_COLORS[team], 0.55f));
        gfx::roundRectGrad(px, PANEL_Y, pw, PANEL_H, 22, UI_GLASS_TOP, UI_GLASS_BOTTOM);
        snprintf(buf, sizeof(buf), txt::TEAM_N, team + 1);
        float bw = font::width(buf, 20) + 24;
        // pestaña sobre el borde de arriba
        gfx::roundRect(px + 18, PANEL_Y - 14, bw, 28, 14, TEAM_COLORS[team]);
        font::plain(buf, px + 18 + bw / 2, PANEL_Y - 11, 20, UI_WHITE, ALIGN_CENTER);
    }
    font::plain("-", W / 2, PANEL_Y + PANEL_H / 2 - 30, 40, UI_TEAL, ALIGN_CENTER);

    // Quién está en cada hueco (los humanos donde eligieron; la CPU en los libres)
    int order[MAX_PLAYERS];
    teamSlots(cfg_, order);  // (banaka, order[0..1] = equipos)
    int who[4] = {-1, -1, -1, -1};
    for (int s = 0; s < 4; s++)
        if (slotUsed(s)) who[s] = cfg_.doubles ? order[s] : order[s / 2];

    // Sombra bajo cada uno y, binaka, el nombre del sitio
    for (int s = 0; s < 4; s++) {
        if (who[s] < 0) continue;
        float x = slotX(s);
        gfx::roundRect(x - 44, FEET_Y - 6, 88, 14, 7, rgba(0x20, 0x40, 0x60, 60));
        if (cfg_.doubles) font::plain(s % 2 == 0 ? txt::FRONT : txt::BACK_ROW, x, FEET_Y + 44, 16, UI_TEXT_LIGHT, ALIGN_CENTER);  // bajo el nombre
    }

    // Los Miis en 3D: cámara lejana y estrecha; cada uno donde le toca en la pantalla
    Camera cam;
    cam.eye = Vec3(0, 0.9f, CAM_DIST);
    cam.target = Vec3(0, 0.9f, 0);
    cam.fov = CAM_FOV;
    gfx::begin3D(cam);
    float unit = tanf(CAM_FOV * 0.5f * DEG) * CAM_DIST / (gfx::SCREEN_H / 2);  // m por píxel
    for (int s = 0; s < 4; s++) {
        int k = who[s];
        if (k < 0) continue;
        float x = slotX(s);
        if (isHuman(cfg_, k)) {
            if (drawX_[k] < 0) drawX_[k] = x;
            drawX_[k] = approach(drawX_[k], x, 1800, 1.0f / 60.0f);  // se desliza a su hueco nuevo
            x = drawX_[k];
        }
        const Profile& pr = save::data().profiles[cfg_.profile[k] % MAX_PROFILES];
        CharacterModel* m = characterCache(Appearance::from(pr));
        CharacterPose p;
        p.pos = Vec3((x - W / 2) * unit, 0.9f - (FEET_Y - gfx::SCREEN_H / 2) * unit, 0);
        p.yaw = sinf(t_ * 0.9f + s) * 0.25f;
        p.lean = sinf(t_ * 1.6f + s) * 0.03f;
        p.blink = fmodf(t_ + s * 0.9f, 3.5f) < 0.12f;
        Xf root = Xf().translate(p.pos).rotateY(p.yaw);
        float sway = sinf(t_ * 1.6f + s) * 0.02f;
        p.handL = root.apply(Vec3(-0.21f, 0.47f + sway, 0.05f));
        p.handR = root.apply(Vec3(0.21f, 0.47f - sway, 0.05f));
        drawCharacter(*m, p);
    }

    // Etiquetas: nombre y, en los humanos, su número de mando; en la CPU, "CPU" y el nivel
    gfx::begin2D();
    for (int s = 0; s < 4; s++) {
        int k = who[s];
        if (k < 0) continue;
        bool human = isHuman(cfg_, k);
        float x = human && drawX_[k] >= 0 ? drawX_[k] : slotX(s);
        const Profile& pr = save::data().profiles[cfg_.profile[k] % MAX_PROFILES];
        Color col = FAV_COLORS[pr.color % NUM_COLORS];
        float tw = fmaxf(font::width(pr.name, 20) + 44, 110.0f);
        gfx::roundRect(x - tw / 2, FEET_Y + 12, tw, 30, 15, rgba(255, 255, 255, 235));
        ui::colorDot(x - tw / 2 + 16, FEET_Y + 27, 7, col);
        font::plain(pr.name, x + 8, FEET_Y + 16, 20, UI_TEXT, ALIGN_CENTER);
        float bx = x + tw / 2 - 2, by = FEET_Y + 12;
        if (human) {
            // El número del mando, como en la mano del puntero (con borde: hay colores claros)
            gfx::circle(bx, by, 14, UI_TEXT, 18);
            gfx::circle(bx, by, 12, UI_WHITE, 18);
            gfx::circle(bx, by, 10, col, 18);
            snprintf(buf, sizeof(buf), "%d", k + 1);
            font::draw(buf, bx, by - 10, 18, UI_WHITE, UI_TEXT, ALIGN_CENTER);
        } else {
            // CPU (el nivel se eligió antes)
            gfx::roundRect(bx - 22, by - 11, 44, 22, 11, UI_GOLD);
            font::plain(txt::CPU, bx, by - 9, 16, rgba(0x60, 0x30, 0x10), ALIGN_CENTER);
        }
    }

    // Los tantos: empiezan la partida
    for (int i = 0; i < 3; i++) {
        snprintf(buf, sizeof(buf), txt::POINTS_N, palaPoints(i + 1));
        ui::menuButton(menu_, i, W / 2 - 50 + (i - 1) * 186, 420, 172, 56, buf, txt::GO);
    }
    ui::hints(nullptr, txt::BACK);
}

// Los puntos de pasos de "preparar partida" (este es el último)
void PositionsScene::drawSteps() {
    const float W = gfx::screenW();
    int n = 5 + (sport(cfg_.sport).botLevels && cfg_.numPlayers < 4 ? 1 : 0);
    const char* name = txt::STEP_NAMES[6];
    float tw = font::width(name, 22);
    float pw = n * 22 + tw + 40, px = W - pw - 20, py = 22;
    gfx::roundRectGrad(px, py, pw, 40, 20, UI_GLASS_TOP, UI_GLASS_BOTTOM);
    for (int i = 0; i < n; i++) {
        float cx = px + 22 + i * 22;
        if (i < n - 1) gfx::circle(cx, py + 20, 6, UI_TEAL, 14);
        else gfx::circle(cx, py + 20, 8, UI_TEAL_GLOW, 16);
    }
    font::plain(name, px + n * 22 + 22, py + 7, 22, UI_TEAL);
}

}  // namespace

Scene* makePositionsScene(const MatchConfig& cfg) { return new PositionsScene(cfg); }
