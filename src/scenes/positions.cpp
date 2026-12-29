// Posizioak (lehiaketa de los deportes por equipos: la pala): quién contra quién, estilo Wii Sports / Wii Party.
// Arriba, pestañas banaka / binaka. En medio, los dos equipos con sus huecos y Miis 3D que saltan al moverse.
// Abajo, los tantos (10 / 15 / 22): al elegirlos empieza la partida. B (o botón Atzera) vuelve a elegir pelotari.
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

const float PANEL_Y = 160, PANEL_H = 204;  // los dos paneles de los equipos
const float FEET_Y = 302;                  // pies de los Miis (2D)
const float CAM_FOV = 21, CAM_DIST = 12;   // cámara de los Miis: lejos y estrecha, casi sin perspectiva
const Color TEAM_COLORS[2] = {0xD8343CFF, 0x1E8CE8FF};  // 1. taldea rojo, 2. taldea azul

class PositionsScene : public Scene {
public:
    bool menuMusic() const override { return true; }
    explicit PositionsScene(const MatchConfig& cfg) : cfg_(cfg) {
        cfg_.training = false;
        nh_ = 0;
        for (int k = 0; k < MAX_PLAYERS; k++) nh_ += isHuman(cfg_, k);
        forced_ = nh_ >= 3;
        if (forced_) cfg_.doubles = true;
        fixSlots();
        menu_.count = 3;
        menu_.horizontal = true;
        menu_.sel = clampv(cfg_.rounds - 1, 0, 2);
        for (int k = 0; k < MAX_PLAYERS; k++) {
            drawX_[k] = -1;
            hopT_[k] = 0;
        }
    }

    void update(float dt) override {
        t_ += dt;
        for (int k = 0; k < MAX_PLAYERS; k++) hopT_[k] = fmaxf(0.0f, hopT_[k] - dt * 3.0f);
        ui::usePointer();
        u32 all = input::allDown();
        if ((all & WPAD_BUTTON_B) || ui::backClicked(all)) {
            if (all & WPAD_BUTTON_B) audio::play(SFX_BACK, 0.7f);
            scenes::go(makeSetupScene(&cfg_));
            return;
        }
        bool usedA = false;
        if ((all & WPAD_BUTTON_MINUS) && !forced_) setDoubles(!cfg_.doubles);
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
                    if (inRect(in.irX, in.irY, toggleX(f) - 74, 114, 148, 32)) {
                        setDoubles(f == 1);
                        usedA = true;
                    }
            }
        }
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
    int humanAt(int s) const {
        for (int k = 0; k < MAX_PLAYERS; k++)
            if (isHuman(cfg_, k) && cfg_.slot[k] == s) return k;
        return -1;
    }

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
        if (!d)
            for (int k = 0; k < MAX_PLAYERS; k++)
                if (cfg_.slot[k] >= 0) cfg_.slot[k] = cfg_.slot[k] / 2 * 2;
        fixSlots();
        for (int k = 0; k < MAX_PLAYERS; k++) hopT_[k] = 0.8f;
        audio::play(SFX_MOVE, 0.6f);
    }

    void moveTo(int k, int s) {
        if (s == cfg_.slot[k] || !slotUsed(s)) return;
        int o = humanAt(s);
        if (o >= 0) {
            cfg_.slot[o] = cfg_.slot[k];
            hopT_[o] = 1.0f;
        }
        cfg_.slot[k] = s;
        hopT_[k] = 1.0f;
        audio::play(SFX_MOVE, 0.7f, 1.15f);
        if (input::pad(k).connected) input::rumble(k, 0.04f);
    }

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
    float toggleX(int f) const { return gfx::screenW() / 2 + (f == 0 ? -80 : 80); }

    void drawSteps();

    MatchConfig cfg_;
    ui::ListMenu menu_;
    int nh_ = 0;
    bool forced_ = false;
    float t_ = 0;
    float drawX_[MAX_PLAYERS];
    float hopT_[MAX_PLAYERS];  // 1 → 0: saltito parabólico estilo Wii Party al cambiar de hueco
};

void PositionsScene::draw() {
    const float W = gfx::screenW();
    char buf[64];
    gfx::begin2D();
    ui::background(t_);
    ui::header(txt::POSITIONS, ui::ICON_POSITION);
    drawSteps();

    // Ayuda breve arriba
    float hw = fmaxf(font::width(txt::POS_HELP, 19), font::width(txt::POS_KEYS, 14)) + 36;
    gfx::roundRect(W / 2 - hw / 2, 65, hw, 42, 16, rgba(255, 255, 255, 215));
    font::plain(txt::POS_HELP, W / 2, 67, 19, UI_TEXT, ALIGN_CENTER);
    font::plain(txt::POS_KEYS, W / 2, 88, 14, UI_TEXT_LIGHT, ALIGN_CENTER);

    // Pestañas Banaka / Binaka estilo Wii Sports Resort
    for (int f = 0; f < 2; f++) {
        bool on = cfg_.doubles == (f == 1);
        if (forced_ && !on) continue;
        float cx = forced_ ? W / 2 : toggleX(f);
        float tx = cx - 74, ty = 113, tw = 148, th = 32;
        gfx::roundRect(tx, ty + 2, tw, th, 16, rgba(0x06, 0x26, 0x4E, 36));
        gfx::roundRect(tx, ty, tw, th, 16, on ? UI_WHITE : rgba(255, 255, 255, 200));
        gfx::roundRectGrad(tx + 2.5f, ty + 2.5f, tw - 5, th - 5, 13.5f,
                           on ? UI_SKY_L : UI_PEARL_TOP,
                           on ? UI_BLUE_DARK : rgba(0xDC, 0xE8, 0xF2, 220));
        font::plain(f == 0 ? txt::SINGLES : txt::DOUBLES, cx, ty + 4, 20, on ? UI_WHITE : UI_TEXT_LIGHT, ALIGN_CENTER);
    }
    if (!forced_) ui::buttonIcon(W / 2 - 174, 129, "-", 12, rgba(0x76, 0x82, 0x90));

    // Paneles de los equipos con borde de color y rayado fino Wii
    for (int team = 0; team < 2; team++) {
        float px = panelX(team), pw = panelW();
        gfx::roundRect(px + 1, PANEL_Y + 5, pw, PANEL_H, 22, rgba(0x06, 0x24, 0x48, 36));
        gfx::roundRect(px - 2.5f, PANEL_Y - 2.5f, pw + 5, PANEL_H + 5, 23, withAlpha(TEAM_COLORS[team], 0.78f));
        gfx::roundRectGrad(px, PANEL_Y, pw, PANEL_H, 20, UI_PEARL_TOP, rgba(0xDE, 0xEE, 0xFA, 240));
        for (float sy = PANEL_Y + 14; sy < PANEL_Y + PANEL_H - 12; sy += 6.0f)
            gfx::rect(px + 10, sy, pw - 20, 1.5f, rgba(0x70, 0x9C, 0xC4, 18));
        snprintf(buf, sizeof(buf), txt::TEAM_N, team + 1);
        float bw = font::width(buf, 20) + 32;
        gfx::roundRect(px + 16, PANEL_Y - 14, bw, 28, 14, UI_WHITE);
        gfx::roundRect(px + 18, PANEL_Y - 12, bw - 4, 24, 12, TEAM_COLORS[team]);
        font::plain(buf, px + 16 + bw / 2, PANEL_Y - 11, 19, UI_WHITE, ALIGN_CENTER);
    }
    // Emblema "VS" central estilo Wii Sports
    gfx::circle(W / 2, PANEL_Y + PANEL_H * 0.5f + 2, 20, rgba(0x06, 0x26, 0x4E, 45), 22);
    gfx::circle(W / 2, PANEL_Y + PANEL_H * 0.5f, 20, UI_WHITE, 22);
    gfx::circle(W / 2, PANEL_Y + PANEL_H * 0.5f, 17, UI_SKY_L, 22);
    font::draw("VS", W / 2, PANEL_Y + PANEL_H * 0.5f - 11, 18, UI_WHITE, UI_BLUE_DARK, ALIGN_CENTER);

    int order[MAX_PLAYERS];
    teamSlots(cfg_, order);
    int who[4] = {-1, -1, -1, -1};
    for (int s = 0; s < 4; s++)
        if (slotUsed(s)) who[s] = cfg_.doubles ? order[s] : order[s / 2];

    // Sombra bajo cada hueco + etiqueta Aurrean/Atzean
    for (int s = 0; s < 4; s++) {
        if (who[s] < 0) continue;
        float x = slotX(s);
        gfx::roundRect(x - 42, FEET_Y - 5, 84, 12, 6, rgba(0x16, 0x38, 0x58, 52));
        if (cfg_.doubles)
            font::plain(s % 2 == 0 ? txt::FRONT : txt::BACK_ROW, x, FEET_Y + 42, 15, UI_TEXT_LIGHT, ALIGN_CENTER);
    }

    // Los Miis en 3D con salto parabólico al moverse
    Camera cam;
    cam.eye = Vec3(0, 0.9f, CAM_DIST);
    cam.target = Vec3(0, 0.9f, 0);
    cam.fov = CAM_FOV;
    gfx::begin3D(cam);
    float unit = tanf(CAM_FOV * 0.5f * DEG) * CAM_DIST / (gfx::SCREEN_H / 2);
    for (int s = 0; s < 4; s++) {
        int k = who[s];
        if (k < 0) continue;
        float x = slotX(s);
        float hop = 0;
        if (isHuman(cfg_, k)) {
            if (drawX_[k] < 0) drawX_[k] = x;
            drawX_[k] = approach(drawX_[k], x, 1600, 1.0f / 60.0f);
            x = drawX_[k];
            hop = sinf(hopT_[k] * PI) * 0.28f;
        }
        const Profile& pr = save::data().profiles[cfg_.profile[k] % MAX_PROFILES];
        CharacterModel* m = characterCache(Appearance::from(pr));
        CharacterPose p;
        p.pos = Vec3((x - W / 2) * unit, 0.9f - (FEET_Y - gfx::SCREEN_H / 2) * unit + hop, 0);
        p.yaw = sinf(t_ * 0.9f + s) * 0.24f;
        p.lean = sinf(t_ * 1.6f + s) * 0.03f;
        p.squash = hop > 0.02f ? -0.10f * sinf(hopT_[k] * PI) : 0.0f;
        p.blink = fmodf(t_ + s * 0.9f, 3.5f) < 0.12f;
        Xf root = Xf().translate(p.pos).rotateY(p.yaw);
        float sway = sinf(t_ * 1.6f + s) * 0.02f;
        if (hop > 0.05f) {
            p.handL = root.apply(Vec3(-0.30f, 0.95f, 0.08f));
            p.handR = root.apply(Vec3(0.30f, 0.95f, 0.08f));
        } else {
            p.handL = root.apply(Vec3(-0.21f, 0.47f + sway, 0.05f));
            p.handR = root.apply(Vec3(0.21f, 0.47f - sway, 0.05f));
        }
        drawCharacter(*m, p);
    }

    // Etiquetas de nombre + insignia de jugador Wii / CPU
    gfx::begin2D();
    for (int s = 0; s < 4; s++) {
        int k = who[s];
        if (k < 0) continue;
        bool human = isHuman(cfg_, k);
        float x = human && drawX_[k] >= 0 ? drawX_[k] : slotX(s);
        const Profile& pr = save::data().profiles[cfg_.profile[k] % MAX_PROFILES];
        Color col = FAV_COLORS[pr.color % NUM_COLORS];
        float tw = fmaxf(font::width(pr.name, 19) + 42, 108.0f);
        ui::glassPill(x - tw / 2, FEET_Y + 10, tw, 28, 14, 0);
        ui::colorDot(x - tw / 2 + 15, FEET_Y + 24, 6.5f, col);
        font::plain(pr.name, x + 7, FEET_Y + 13, 19, UI_TEXT, ALIGN_CENTER);
        float bx = x + tw / 2 - 2, by = FEET_Y + 10;
        if (human) {
            Color pc = WII_P_COLORS[k % 4];
            gfx::circle(bx, by, 13, UI_WHITE, 18);
            gfx::circle(bx, by, 10.5f, pc, 18);
            snprintf(buf, sizeof(buf), "%d", k + 1);
            font::draw(buf, bx, by - 10, 17, UI_WHITE, shade(pc, 0.55f), ALIGN_CENTER);
        } else {
            gfx::roundRect(bx - 22, by - 11, 44, 22, 11, UI_GOLD);
            font::plain(txt::CPU, bx, by - 9, 15, rgba(0x60, 0x30, 0x10), ALIGN_CENTER);
        }
    }

    // Los tantos (empiezan la partida): alineados a la derecha del botón Atzera
    float btnCenter = W / 2 + 64;
    float btnW = fminf(164.0f, (W - 220) / 3.0f - 10);
    for (int i = 0; i < 3; i++) {
        snprintf(buf, sizeof(buf), txt::POINTS_N, palaPoints(i + 1));
        ui::menuButton(menu_, i, btnCenter + (i - 1) * (btnW + 12), 426, btnW, 56, buf, txt::GO);
    }
    ui::hints(nullptr, txt::BACK);
}

void PositionsScene::drawSteps() {
    int n = 5 + (sport(cfg_.sport).botLevels && cfg_.numPlayers < 4 ? 1 : 0);
    ui::stepIndicator(n - 1, n, txt::STEP_NAMES[6]);
}

}  // namespace

Scene* makePositionsScene(const MatchConfig& cfg) { return new PositionsScene(cfg); }
