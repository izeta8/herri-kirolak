// Preparar partida estilo Wii Sports Resort / Wii Party:
// kirola (mosaico de tarjetas ilustradas) → modua → jokalari kopurua (con siluetas Mii) → enbor kopurua →
// [maila (con estrellas)] → cada jugador elige su Mii, uno por uno (miiselect) → Posizioak.
#include <stdio.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/tuning.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/sports.h"
#include "game/text.h"
#include "scenes/miiselect.h"
#include "scenes/scenes.h"

namespace {

enum Step { STEP_SPORT, STEP_MODE, STEP_PLAYERS, STEP_ROUNDS, STEP_LEVEL, STEP_CHARS, STEP_POSITIONS };

// Lo último que se eligió (mientras el juego esté encendido): "Jokatu" empieza con eso marcado
MatchConfig s_last;

// ------------------------------------------------------------------ mini-ilustraciones de deportes (estilo wsr-r2.png)
void drawArtAizko(float x, float y, float w, float h, float anim, bool enabled) {
    (void)enabled;
    // Cielo azul soleado y montes verdes de Usurbil
    gfx::roundRectGrad(x, y, w, h, 10, rgba(0x2A, 0x9E, 0xF4), rgba(0x9E, 0xDF, 0xFF));
    gfx::circle(x + w * 0.22f, y + h * 0.28f, h * 0.16f, rgba(255, 255, 255, 220), 16);
    gfx::circle(x + w * 0.30f, y + h * 0.26f, h * 0.19f, rgba(255, 255, 255, 220), 16);
    gfx::circle(x + w * 0.38f, y + h * 0.30f, h * 0.14f, rgba(255, 255, 255, 220), 16);
    // Colina verde y empedrado
    gfx::roundRect(x + 2, y + h * 0.56f, w - 4, h * 0.42f, 8, rgba(0x5A, 0xB8, 0x4E));
    gfx::roundRect(x + 2, y + h * 0.72f, w - 4, h * 0.26f, 8, rgba(0x9A, 0x98, 0x92));
    // Tronco tumbado con corte en V
    float lx = x + w * 0.18f, ly = y + h * 0.56f, lw = w * 0.64f, lh = h * 0.28f;
    gfx::roundRect(lx, ly + 4, lw, lh, lh * 0.45f, rgba(0x20, 0x28, 0x30, 55));
    gfx::roundRectGrad(lx, ly, lw, lh, lh * 0.45f, BARK, BARK_DARK);
    gfx::circle(lx + lw - lh * 0.45f, ly + lh * 0.5f, lh * 0.42f, WOOD_LIGHT, 16);
    gfx::circle(lx + lw - lh * 0.45f, ly + lh * 0.5f, lh * 0.22f, WOOD_MID, 12);
    // Corte en V en medio del tronco
    float vx = lx + lw * 0.46f;
    gfx::triangle(vx - lh * 0.38f, ly, vx + lh * 0.38f, ly, vx, ly + lh * 0.58f, WOOD_LIGHT);
    // Hacha levantada (se anima un poco al seleccionar)
    float lift = 4.0f * anim;
    float ax = vx - 8, ay = ly - 2 - lift;
    gfx::line(ax + 38, ay - 26, ax - 4, ay + 12, 5.5f, rgba(0xA6, 0x72, 0x3E));
    gfx::triangle(ax - 12, ay - 8, ax + 14, ay - 2, ax - 4, ay + 18, rgba(0xD8, 0xE6, 0xF2));
    gfx::triangle(ax - 10, ay - 6, ax + 10, ay - 1, ax - 4, ay + 14, rgba(0x8A, 0x9C, 0xAE));
    // Astillas volando
    gfx::rect(vx + 16, ly - 10 - lift, 7, 4, WOOD_LIGHT);
    gfx::rect(vx - 26, ly - 12 - lift * 0.5f, 6, 3.5f, WOOD_MID);
}

void drawArtPala(float x, float y, float w, float h, float anim, bool enabled) {
    (void)enabled;
    // Frontón de Urteta estilizado: pared verde + marco rosa + suelo claro + pala + pelota
    gfx::roundRectGrad(x, y, w, h, 10, rgba(0x28, 0x9E, 0xF2), rgba(0x90, 0xDC, 0xFF));
    // Suelo de cancha
    gfx::roundRect(x + 2, y + h * 0.66f, w - 4, h * 0.32f, 8, rgba(0xDC, 0xE0, 0xE4));
    // Frontis verde con marco rosa (Urteta)
    float fx = x + w * 0.14f, fy = y + h * 0.14f, fw = w * 0.56f, fh = h * 0.56f;
    gfx::roundRect(fx - 3, fy - 3, fw + 6, fh + 6, 4, rgba(0xE8, 0x5C, 0x86));
    gfx::rectGrad(fx, fy, fw, fh, rgba(0x22, 0x8E, 0x4E), rgba(0x18, 0x74, 0x3E));
    // Chapa blanca abajo del frontis
    gfx::rect(fx, fy + fh - 6, fw, 3, rgba(0xF6, 0xF8, 0xFA));
    // Pilastra beige a la derecha
    gfx::rect(fx + fw + 3, fy - 3, w * 0.14f, fh + 6, rgba(0xEA, 0xE2, 0xD2));
    gfx::circle(fx + fw + 3 + w * 0.07f, fy + fh * 0.35f, 6, rgba(0xD8, 0x38, 0x38), 12);
    // Raya de falta en el suelo
    gfx::line(x + w * 0.16f, y + h * 0.80f, x + w * 0.84f, y + h * 0.80f, 2.0f, rgba(0xE8, 0x5C, 0x86));
    // Pala de madera + pelota con estela (se mueve suavemente al seleccionar)
    float pop = 4.0f * anim;
    float px = x + w * 0.68f, py = y + h * 0.62f - pop;
    gfx::line(px - 18, py + 20, px + 4, py - 2, 5.5f, WOOD_MID);
    gfx::circle(px + 8, py - 6, 13, rgba(0xE4, 0xBE, 0x80), 16);
    gfx::circle(px + 8, py - 6, 10, WOOD_LIGHT, 16);
    // Pelota blanca con arco de trayectoria
    float bx = x + w * 0.42f, by = y + h * 0.38f - pop * 0.5f;
    gfx::circle(bx + 16, by + 10, 3.2f, rgba(255, 255, 255, 110), 10);
    gfx::circle(bx + 9, by + 5, 4.2f, rgba(255, 255, 255, 165), 10);
    gfx::circle(bx, by, 6.5f, rgba(0x18, 0x26, 0x36, 120), 14);
    gfx::circle(bx, by, 5.5f, UI_WHITE, 14);
}

void drawArtSoon(float x, float y, float w, float h, float anim, bool enabled) {
    (void)anim;
    (void)enabled;
    gfx::roundRectGrad(x, y, w, h, 10, rgba(0xDC, 0xE6, 0xF0, 210), rgba(0xC6, 0xD4, 0xE2, 210));
    ui::drawIcon(ui::ICON_LOCK, x + w * 0.5f, y + h * 0.5f, fminf(w, h) * 0.55f, rgba(0x88, 0x98, 0xAA));
}

class SetupScene : public Scene {
public:
    bool menuMusic() const override { return true; }
    explicit SetupScene(const MatchConfig* resume) {
        if (resume) {
            cfg_ = *resume;
            step_ = STEP_CHARS;
            miis_.start(cfg_, clampv(cfg_.numPlayers - 1, 0, 3));
            return;
        }
        cfg_ = s_last;
        cfg_.demo = false;
        enter(STEP_SPORT);
#ifdef SETUP_PREVIEW
        cfg_.sport = 1;
        cfg_.training = false;
        cfg_.numPlayers = SETUP_PREVIEW % 10 ? SETUP_PREVIEW % 10 : 1;
        enter((Step)(SETUP_PREVIEW / 10));
#endif
    }

    void update(float dt) override {
        t_ += dt;
        stepT_ += dt;
        u32 down = input::allDown();
        if (step_ == STEP_CHARS) {
            const MiiSelect::Result r = miis_.update(cfg_, dt);
            if (r == MiiSelect::BACK) back();
            else if (r == MiiSelect::DONE) {
                s_last = cfg_;
                if (teams()) scenes::go(makePositionsScene(cfg_));
                else scenes::goMatch(sport(cfg_.sport).makeMatch, cfg_);
            }
            return;
        }
        int r = menu_.update(dt, down);
        if (r == -2) {
            back();
            return;
        }
        if (r < 0) return;
        switch (step_) {
            case STEP_SPORT:
                cfg_.sport = r;
                enter(STEP_MODE);
                break;
            case STEP_MODE:
                cfg_.training = r == 0;
                if (cfg_.training) {
                    cfg_.numPlayers = 1;
                    cfg_.rounds = 1;
                    enter(STEP_CHARS);
                } else {
                    enter(STEP_PLAYERS);
                }
                break;
            case STEP_PLAYERS:
                cfg_.numPlayers = r + 1;
                enter(!teams() ? STEP_ROUNDS : askLevel() ? STEP_LEVEL : STEP_CHARS);
                break;
            case STEP_ROUNDS:
                cfg_.rounds = r + 1;
                enter(sport(cfg_.sport).botLevels ? STEP_LEVEL : STEP_CHARS);
                break;
            case STEP_LEVEL:
                cfg_.level = r;
                enter(STEP_CHARS);
                break;
            default:
                break;
        }
    }

    void draw() override;
    void drawSteps();

private:
    void enter(Step s) {
        step_ = s;
        stepT_ = 0;
        menu_ = ui::ListMenu();
        switch (s) {
            case STEP_SPORT:
                menu_.count = sportCount();
                menu_.horizontal = true;
                menu_.sel = cfg_.sport;
                for (int i = 0; i < sportCount(); i++) menu_.enabled[i] = sport(i).makeMatch != nullptr;
                break;
            case STEP_MODE:
                menu_.count = 2;
                menu_.sel = cfg_.training ? 0 : 1;
                break;
            case STEP_PLAYERS:
                menu_.count = clampv(sport(cfg_.sport).maxPlayers, 1, 4);
                menu_.horizontal = true;
                menu_.sel = clampv(cfg_.numPlayers - 1, 0, menu_.count - 1);
                break;
            case STEP_ROUNDS:
                menu_.count = clampv(sport(cfg_.sport).maxRounds, 1, 3);
                menu_.horizontal = true;
                menu_.sel = clampv(cfg_.rounds - 1, 0, menu_.count - 1);
                break;
            case STEP_LEVEL:
                menu_.count = tuning::NUM_LEVELS;
                menu_.horizontal = true;
                menu_.sel = clampv(cfg_.level, 0, tuning::NUM_LEVELS - 1);
                break;
            case STEP_CHARS:
                for (int i = 0; i < MAX_PLAYERS; i++) cfg_.bot[i] = !cfg_.training && i > 0 && s_last.bot[i];
                miis_.start(cfg_, 0);
                break;
            default:
                break;
        }
    }

    void back() {
        switch (step_) {
            case STEP_SPORT: scenes::go(makeMainMenu(0)); break;
            case STEP_MODE: enter(STEP_SPORT); break;
            case STEP_PLAYERS: enter(STEP_MODE); break;
            case STEP_ROUNDS: enter(STEP_PLAYERS); break;
            case STEP_LEVEL: enter(teams() ? STEP_PLAYERS : STEP_ROUNDS); break;
            case STEP_CHARS:
                if (cfg_.training) enter(STEP_MODE);
                else if (teams()) enter(askLevel() ? STEP_LEVEL : STEP_PLAYERS);
                else enter(sport(cfg_.sport).botLevels ? STEP_LEVEL : STEP_ROUNDS);
                break;
            default: break;
        }
    }

    bool teams() const { return sport(cfg_.sport).teams && !cfg_.training; }
    bool askLevel() const { return sport(cfg_.sport).botLevels && !(teams() && cfg_.numPlayers >= 4); }

    MatchConfig cfg_;
    Step step_ = STEP_SPORT;
    ui::ListMenu menu_;
    float t_ = 0, stepT_ = 0;
    MiiSelect miis_;
};

void SetupScene::draw() {
    const float W = gfx::screenW();
    char buf[64];
    gfx::begin2D();
    ui::background(t_);
    float in = easeOutCubic(clampv(stepT_ / 0.28f, 0.0f, 1.0f));
    float slide = (1 - in) * 64;

    ui::Icon spIcon = cfg_.sport == 0 ? ui::ICON_AIZKO : ui::ICON_PALA;

    switch (step_) {
        case STEP_SPORT: {
            ui::header(txt::CHOOSE_SPORT, ui::ICON_SPORTS);
            // Mosaico estilo Wii Sports Resort (wsr-r2.png): 2 deportes jugables grandes con ilustración arriba,
            // y los próximos "Laster!" en una fila limpia debajo
            float bigW = fminf(344.0f, (W - 72) * 0.5f);
            float bigH = 190.0f;
            float bigGap = 24.0f;
            if (sportCount() >= 1)
                ui::menuCard(menu_, 0, W / 2 - (bigW + bigGap) * 0.5f + slide, 180, bigW, bigH, sport(0).name,
                             sport(0).desc, rgba(0x16, 0x8E, 0x4E), ui::ICON_AIZKO, drawArtAizko);
            if (sportCount() >= 2)
                ui::menuCard(menu_, 1, W / 2 + (bigW + bigGap) * 0.5f + slide, 180, bigW, bigH, sport(1).name,
                             sport(1).desc, UI_BLUE, ui::ICON_PALA, drawArtPala);

            int rest = sportCount() - 2;
            if (rest > 0) {
                float smW = fminf(220.0f, (W - 48 - (rest - 1) * 16.0f) / rest);
                float smGap = 16.0f;
                float totalW = rest * smW + (rest - 1) * smGap;
                float x0 = W / 2 - totalW * 0.5f + smW * 0.5f + slide;
                for (int k = 0; k < rest; k++) {
                    int idx = 2 + k;
                    ui::menuCard(menu_, idx, x0 + k * (smW + smGap), 342, smW, 102, sport(idx).name,
                                 sport(idx).desc, UI_TEXT_LIGHT, ui::ICON_LOCK, drawArtSoon);
                }
            }
            break;
        }
        case STEP_MODE: {
            ui::header(txt::CHOOSE_MODE, spIcon);
            const Sport& sp = sport(cfg_.sport);
            float bw = fminf(540.0f, W - 70);
            ui::menuCard(menu_, 0, W / 2 + slide, 176, bw, 98, txt::TRAINING,
                         sp.trainingDesc ? sp.trainingDesc : txt::TRAINING_DESC, UI_GREEN, ui::ICON_SPORTS);
            ui::menuCard(menu_, 1, W / 2 + slide, 298, bw, 98, txt::COMPETITION,
                         sp.competitionDesc ? sp.competitionDesc : txt::COMPETITION_DESC, UI_ORANGE, ui::ICON_RECORDS);
            break;
        }
        case STEP_PLAYERS: {
            ui::header(txt::COMPETITION, spIcon);
            font::draw(txt::HOW_MANY_PLAYERS, W / 2, 104, 34, UI_TEXT, UI_WHITE, ALIGN_CENTER);
            float cw = fminf(142.0f, (W - 90) / menu_.count - 12);
            float stepX = cw + 18.0f;
            for (int i = 0; i < menu_.count; i++) {
                snprintf(buf, sizeof(buf), "%d", i + 1);
                float x = W / 2 + (i - (menu_.count - 1) * 0.5f) * stepX + slide;
                ui::menuButton(menu_, i, x, 248, cw, 134, buf);
                // Siluetas mini de Mii debajo del número (1..4 jugadores con colores Wii P1..P4)
                for (int k = 0; k <= i; k++) {
                    float mx = x + (k - i * 0.5f) * 24.0f;
                    ui::drawIcon(ui::ICON_PLAYERS, mx, 344, 22, WII_P_COLORS[k % 4]);
                }
            }
            break;
        }
        case STEP_ROUNDS: {
            ui::header(txt::COMPETITION, spIcon);
            font::draw(sport(cfg_.sport).roundsQuestion, W / 2, 108, 34, UI_TEXT, UI_WHITE, ALIGN_CENTER);
            const int* values = sport(cfg_.sport).roundValues;
            for (int i = 0; i < menu_.count; i++) {
                snprintf(buf, sizeof(buf), "%d", values ? values[i] : i + 1);
                float x = W / 2 + (i - (menu_.count - 1) * 0.5f) * 184 + slide;
                ui::menuButton(menu_, i, x, 256, 150, 128, buf);
            }
            break;
        }
        case STEP_LEVEL: {
            ui::header(txt::COMPETITION, spIcon);
            font::draw(txt::CPU_LEVEL, W / 2, 104, 34, UI_TEXT, UI_WHITE, ALIGN_CENTER);
            const Color lc[tuning::NUM_LEVELS] = {UI_GREEN, UI_BLUE, UI_RED};
            const float step = 204.0f;
            for (int i = 0; i < tuning::NUM_LEVELS; i++) {
                float x = W / 2 + (i - (tuning::NUM_LEVELS - 1) * 0.5f) * step + slide;
                ui::menuButton(menu_, i, x, 252, step - 20, 114, txt::LEVELS[i]);
                // 1, 2 o 3 estrellas doradas debajo del botón
                for (int s = 0; s <= i; s++) {
                    float sx = x + (s - i * 0.5f) * 26.0f;
                    ui::drawIcon(ui::ICON_STAR, sx, 336, 22, lc[i]);
                }
            }
            break;
        }
        case STEP_CHARS: {
            miis_.draw(cfg_);
            ui::header(sport(cfg_.sport).chooseChar ? sport(cfg_.sport).chooseChar : txt::CHOOSE_CHAR,
                       ui::ICON_PLAYERS);
            break;
        }
        default:
            break;
    }
    drawSteps();
    ui::hints(txt::SELECT, txt::BACK, step_ == STEP_CHARS ? txt::TXAPELA : nullptr);
}

void SetupScene::drawSteps() {
    Step steps[7];
    int n = 0;
    steps[n++] = STEP_SPORT;
    steps[n++] = STEP_MODE;
    if (!cfg_.training || step_ == STEP_PLAYERS || step_ == STEP_ROUNDS || step_ == STEP_LEVEL) {
        steps[n++] = STEP_PLAYERS;
        if (!sport(cfg_.sport).teams) steps[n++] = STEP_ROUNDS;
        if (askLevel()) steps[n++] = STEP_LEVEL;
    }
    steps[n++] = STEP_CHARS;
    if (teams()) steps[n++] = STEP_POSITIONS;
    int cur = 0;
    for (int i = 0; i < n; i++)
        if (steps[i] == step_) cur = i;
    ui::stepIndicator(cur, n, txt::STEP_NAMES[step_]);
}

}  // namespace

Scene* makeSetupScene(const MatchConfig* resume) { return new SetupScene(resume); }
Scene* makeMiiSelectTest(int players) {
    MatchConfig cfg;
    cfg.training = false;
    cfg.numPlayers = players;
    return new SetupScene(&cfg);
}
void rememberSetup(const MatchConfig& cfg) { s_last = cfg; }
