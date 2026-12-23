// Portada: el logo en el cielo y, debajo, los protagonistas mirando a cámara: un aizkolari cortando y un pelotari a cada
// lado. La cámara baja del cielo, las letras caen una a una y la txapela se pone la última. Cuando el tronco se parte,
// los tres lo celebran con confeti y empieza otro.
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
#include "games/aizkolaritza/aizkolari.h"
#include "games/aizkolaritza/log.h"
#include "games/pala/pelotari.h"
#include "scenes/scenes.h"
#include "scenes/title_logo.h"

namespace {

const float LETTER_T0 = 0.55f, LETTER_GAP = 0.06f, LETTER_DROP = 0.42f;  // s: primera letra, entre letras y lo que cae cada una
const float BERET_T = LETTER_T0 + (LOGO_N - 1) * LETTER_GAP + 0.25f;     // la txapela, la última
const float PRESS_T = BERET_T + 0.5f;
const float CAM_DOWN_T = 1.5f;  // s que tarda la cámara en bajar del cielo
const float LOGO_Y = 24;
const int CONFETTI = 56;

struct Paper {
    float x, y, vx, vy, spin, phase;
    Color c;
};

class TitleScene : public Scene {
public:
    TitleScene() {
        chips_.init();
        log_.reset();
        const Profile* pr = save::data().profiles;
        aizk_.setup(Appearance::from(pr[0]), &log_);
        aizk_.setReady();
        for (int i = 0; i < 2; i++) {
            Appearance look = Appearance::from(pr[1 + i]);
            look.txapela = 1;
            pel_[i].setup(look);
            pel_[i].pos = Vec3(i ? 1.7f : -1.7f, 0, 1.15f);
            pel_[i].face(i ? -0.22f : 0.22f);
            swingT_[i] = 2.2f + i * 1.3f;
        }
    }

    void update(float dt) override {
        t_ += dt;
        if (t_ > 0.5f && (input::allDown() & (WPAD_BUTTON_A | WPAD_BUTTON_PLUS))) {
            audio::play(SFX_OK);
            scenes::go(makeMainMenu());
        }
        if (t_ >= BERET_T + LETTER_DROP * 0.6f && !beretDown_) {
            beretDown_ = true;
            audio::play(SFX_BOTE, 0.5f, 0.9f);
        }
        sharedWorld().update(dt);
        updateAizkolari(dt);
        for (int i = 0; i < 2; i++) {
            // Los pelotaris esperan botando un poco y, de vez en cuando, ensayan un golpe: derecha, derecha, revés
            Pelotari& p = pel_[i];
            const bool party = log_.splitting();
            if (party != party_[i]) p.setMood(party ? Pelotari::MOOD_HAPPY : Pelotari::MOOD_NONE);
            party_[i] = party;
            swingT_[i] -= dt;
            if (!party) {
                const int side = swings_[i] % 3 == 2 ? -1 : 1;
                p.prepare(side, 1.0f, swingT_[i] < 0.45f ? 1.0f : 0.0f);
                if (swingT_[i] <= 0) {
                    p.swing(side, 1.0f, 0.12f, 0.8f);
                    audio::play(SFX_WHOOSH, 0.16f, frand(1.0f, 1.15f), i ? 0.5f : -0.5f);
                    swings_[i]++;
                    swingT_[i] = frand(2.2f, 3.6f);
                }
            } else {
                swingT_[i] = fmaxf(swingT_[i], 1.2f);
            }
            p.update(dt);
        }
        log_.update(dt);
        chips_.update(dt);
        for (int i = 0; i < numPaper_; i++) {
            Paper& q = paper_[i];
            q.vy = fminf(q.vy + 420 * dt, 95);
            q.vx *= 1 - 1.4f * dt;
            q.x += (q.vx + sinf(t_ * 3 + q.phase) * 26) * dt;
            q.y += q.vy * dt;
        }
    }

    void draw() override {
        World& world = sharedWorld();
        gfx::begin2D();
        world.drawSky();
        // Cámara baja y de frente: los protagonistas abajo y el cielo detrás del logo
        const float down = easeOutCubic(clampv(t_ / CAM_DOWN_T, 0.0f, 1.0f));
        Camera cam;
        cam.fov = 42;
        cam.eye = Vec3(sinf(t_ * 0.22f) * 0.9f, 0.9f, 6.3f);
        cam.target = Vec3(sinf(t_ * 0.22f) * 0.25f, lerpf(5.5f, 1.9f, down), 0);
        gfx::begin3D(cam);
        world.setCameraHide(cam.eye, false);
        world.draw();
        // Resplandor detrás del logo, para que destaque; antes de los protagonistas, para no dejarlos pálidos
        const float glow = smooth01((t_ - 0.4f) / 0.8f);
        gfx::begin2D();
        gfx::glow(gfx::screenW() / 2, LOGO_Y + 95, 390, rgba(0xFF, 0xFF, 0xFF, (u8)(130 * glow)), 40);
        gfx::begin3D(cam);
        world.drawShadow(log_.pos, tuning::LOG_LENGTH * 0.55f, tuning::LOG_RADIUS * 1.6f);
        for (Pelotari& p : pel_) world.drawShadow(p.pos, 0.38f, 0.38f);
        log_.draw();
        aizk_.draw();
        for (Pelotari& p : pel_) p.draw();
        chips_.draw();

        gfx::begin2D();
        drawConfetti();
        drawLogo();
        drawPress();
        if (t_ < 0.35f) ui::fade(1 - t_ / 0.35f, UI_WHITE);
    }

private:
    void updateAizkolari(float dt) {
        if (log_.splitting()) {
            if (log_.splitTime() > 3.0f) {
                log_.reset();
                chips_.clear();
                aizk_.reset();
                aizk_.setReady();
                last_ = 0;
                botT_ = 0.8f;
            }
        } else if (aizk_.phase() == Aizkolari::READY && t_ > CAM_DOWN_T) {
            botT_ -= dt;
            if (botT_ <= 0) {
                last_ = last_ <= 0 ? 1 : -1;
                aizk_.chop(0.9f, (float)last_);
                botT_ = frand(0.35f, 0.6f);
            }
        }
        aizk_.update(dt);
        if (!aizk_.impact()) return;
        // Solo corta por delante, para no dar nunca la espalda: con el último golpe el tronco se parte del todo
        log_.addDepth(0, fmaxf(fminf(tuning::LOG_RADIUS * 0.11f, tuning::LOG_RADIUS - log_.depth[0]), 0.0f));
        chips_.spawn(log_.impactPoint(0, 0), Vec3(0, 0, 1), 6, 0.9f);
        audio::play(SFX_CHOP, 0.3f, frand(0.92f, 1.08f));
        if (log_.depth[0] >= tuning::LOG_RADIUS * 0.98f) {
            log_.addDepth(1, 2 * tuning::LOG_RADIUS - log_.total());
            log_.startSplit();
            aizk_.celebrate();
            audio::play(SFX_SPLIT, 0.45f);
            sharedWorld().cheer(2.5f);
            throwConfetti();
        }
    }

    void throwConfetti() {
        const Color cols[5] = {rgba(0xE8, 0x2C, 0x2C), rgba(0x18, 0xA8, 0x50), UI_WHITE, UI_GOLD, UI_CYAN};
        const float W = gfx::screenW();
        numPaper_ = CONFETTI;
        for (int i = 0; i < CONFETTI; i++) {
            const bool right = i & 1;  // dos cañones, uno a cada lado
            paper_[i] = {right ? W + 6 : -6, frand(300, 380), (right ? -1 : 1) * frand(120, 620), frand(-520, -260),
                         frand(4, 9), frand(0, 6.28f), cols[i % 5]};
        }
    }

    void drawConfetti() {
        for (int i = 0; i < numPaper_; i++) {
            const Paper& q = paper_[i];
            if (q.y > 490) continue;
            const float h = 3 + 9 * fabsf(sinf(t_ * q.spin + q.phase));  // da vueltas al caer
            gfx::rect(q.x - 4, q.y - h / 2, 8, h, q.c);
        }
    }

    void drawLogo() {
        const float W = gfx::screenW(), s = fminf(1.0f, W / 700.0f);  // en 4:3, más pequeño para que quepa
        gfx::beginImage(texture::get(TEX_LOGO));
        // Un destello recorre las letras cada pocos segundos: cada una da un saltito al pasar
        const float sweep = fmodf(t_ - PRESS_T, 6.0f);
        for (int i = 0; i < LOGO_N; i++) {
            const bool beret = i == LOGO_N - 1;
            const LogoPiece& p = LOGO[i];
            const float t0 = beret ? BERET_T : LETTER_T0 + i * LETTER_GAP;
            const float d = clampv((t_ - t0) / LETTER_DROP, 0.0f, 1.0f);
            if (d <= 0) continue;
            float y = p.y - (1 - easeOutBack(d)) * (beret ? 150 : 110), rot = 0;
            if (t_ > PRESS_T) {
                // La txapela va con la H, que es la primera
                const float k = clampv((sweep - 0.4f - (beret ? 0 : p.x + 280) * 0.0011f) / 0.4f, 0.0f, 1.0f);
                y -= sinf(k * PI) * 9;
                rot = beret ? sinf(k * PI * 2) * 0.10f : 0;
            }
            if (beret) rot += (1 - d) * -0.5f;
            const float u = (p.cell % LOGO_COLS) * LOGO_CELL_U, v = (p.cell / LOGO_COLS) * LOGO_CELL_V;
            gfx::texQuadRot(W / 2 + p.x * s, LOGO_Y + y * s, LOGO_CELL_W * s, LOGO_CELL_H * s, 0.5f, 0.5f, rot, u, v,
                            u + LOGO_CELL_U, v + LOGO_CELL_V, rgba(0xFF, 0xFF, 0xFF, (u8)(255 * smooth01(d * 3))));
        }
        gfx::endTextured();
    }

    // "Sakatu (A)" en una cápsula de cristal, como el resto de botones
    void drawPress() {
        const float d = clampv((t_ - PRESS_T) / 0.4f, 0.0f, 1.0f);
        if (d <= 0) return;
        const float W = gfx::screenW(), cy = 436 + (1 - easeOutBack(d)) * 70, k = 0.5f + 0.5f * sinf(t_ * 3.4f);
        if (input::connectedCount() == 0) {
            const float w = font::width(txt::TURN_ON_REMOTE, 25) + 64;
            ui::glassPill(W / 2 - w / 2, cy - 25, w, 50, 25, 0.35f * k);
            font::plain(txt::TURN_ON_REMOTE, W / 2, cy - 14, 25, UI_TEXT, ALIGN_CENTER);
            return;
        }
        const float tw = font::width(txt::PRESS, 27), w = tw + 46 + 62;
        ui::glassPill(W / 2 - w / 2, cy - 23, w, 46, 23, 0.25f + 0.5f * k);
        font::plain(txt::PRESS, W / 2 - w / 2 + 32, cy - 16, 27, UI_BLUE_DARK);
        ui::buttonIcon(W / 2 + w / 2 - 44, cy, "A", 16 + 1.5f * k, UI_BLUE);
    }

    float t_ = 0, botT_ = 0.3f;
    int last_ = 0;
    bool beretDown_ = false;
    Log log_;
    Chips chips_;
    Aizkolari aizk_;
    Pelotari pel_[2];
    float swingT_[2];
    int swings_[2] = {0, 1};
    bool party_[2] = {false, false};
    Paper paper_[CONFETTI];
    int numPaper_ = 0;
};

}  // namespace

Scene* makeTitleScene() { return new TitleScene(); }
