// Pantalla de título: de fondo, por turnos, un aizkolari de la CPU cortando troncos y un partido de pala entre dos CPUs.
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
#include "scenes/scenes.h"

namespace {

const float DEMO_TIME = 22.0f;  // s de cada demo de fondo

class TitleScene : public Scene {
public:
    ~TitleScene() override { delete pala_; }
    TitleScene() {
        MatchConfig cfg;
        cfg.sport = 1;
        cfg.training = false;
        cfg.numPlayers = 2;
        cfg.bot[0] = cfg.bot[1] = true;
        cfg.profile[0] = 0;
        cfg.profile[1] = 1;
        cfg.demo = true;
        pala_ = makePalaScene(cfg);
        chips_.init();
        log_.reset();
        aizk_.setup(Appearance::from(save::data().profiles[0]), &log_);
        aizk_.setReady();
    }

    bool palaTurn() const { return ((int)(t_ / DEMO_TIME) & 1) == 1; }

    void update(float dt) override {
        t_ += dt;
        if (t_ > 0.5f && (input::allDown() & (WPAD_BUTTON_A | WPAD_BUTTON_PLUS))) {
            audio::play(SFX_OK);
            scenes::go(makeMainMenu());
        }
        if (palaTurn()) {
            pala_->update(dt);
            return;
        }
        sharedWorld().update(dt);
        // Demo: la CPU corta en V alternando lados
        if (log_.splitting()) {
            if (log_.splitTime() > 2.5f) {
                log_.reset();
                chips_.clear();
                aizk_.reset();
                aizk_.setReady();
                last_ = 0;
            }
        } else if (aizk_.phase() == Aizkolari::READY) {
            botT_ -= dt;
            if (botT_ <= 0) {
                if (aizk_.side() == 0 && log_.depth[0] >= tuning::LOG_RADIUS * 0.95f) {
                    aizk_.turnAround();
                } else {
                    last_ = last_ <= 0 ? 1 : -1;
                    aizk_.chop(0.9f, (float)last_);
                }
                botT_ = frand(0.35f, 0.6f);
            }
        }
        aizk_.update(dt);
        if (aizk_.impact()) {
            int side = aizk_.side();
            float gain = tuning::LOG_RADIUS * 0.11f;
            if (side == 0) gain = fminf(gain, tuning::LOG_RADIUS * 1.0f - log_.depth[0]);
            else gain = fminf(gain, 2 * tuning::LOG_RADIUS - log_.total());
            log_.addDepth(side, fmaxf(gain, 0.0f));
            chips_.spawn(log_.impactPoint(side, 0), Vec3(0, 0, side == 0 ? 1.0f : -1.0f), 6, 0.9f);
            audio::play(SFX_CHOP, 0.35f, frand(0.92f, 1.08f));
            if (log_.cut()) {
                log_.startSplit();
                aizk_.celebrate();
                audio::play(SFX_SPLIT, 0.5f);
                sharedWorld().cheer(1.5f);
            }
        }
        log_.update(dt);
        chips_.update(dt);
    }

    void draw() override {
        if (palaTurn()) pala_->draw();
        else drawAizko();
        drawTitle();
    }

    void drawAizko() {
        World& world = sharedWorld();
        gfx::begin2D();
        world.drawSky();
        Camera cam;
        float a = t_ * 0.12f + 0.4f;
        cam.target = log_.center() + Vec3(0, 1.3f, 0);
        // Casi horizontal y algo lejos para que se vean las casas, las gradas y la iglesia alrededor
        cam.eye = cam.target + Vec3(sinf(a) * 6.0f, 0.9f + sinf(t_ * 0.3f) * 0.2f, cosf(a) * 6.0f);
        gfx::begin3D(cam);
        world.setCameraHide(cam.eye, false);
        world.draw();
        world.drawShadow(log_.center(), tuning::LOG_LENGTH * 0.55f, tuning::LOG_RADIUS * 1.6f);
        log_.draw();
        aizk_.draw();
        chips_.draw();
    }

    void drawTitle() {
        gfx::begin2D();
        // Fundido en blanco al cambiar de demo
        float ph = fmodf(t_, DEMO_TIME);
        float flash = t_ > DEMO_TIME * 0.5f ? fmaxf(1.0f - ph / 0.5f, 1.0f - (DEMO_TIME - ph) / 0.5f) : 0;
        if (flash > 0) ui::fade(clampv(flash, 0.0f, 1.0f), UI_WHITE);
        const float W = gfx::screenW();
        float y = 74;
        drawLogo(W / 2, y);
        float blink = 0.55f + 0.45f * sinf(t_ * 4);
        if (t_ > 0.8f && input::connectedCount() == 0) {
            font::draw(txt::TURN_ON_REMOTE, W / 2, 384, 30, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_CENTER, blink);
        } else if (t_ > 0.8f) {
            float tw = font::width(txt::PRESS, 30) + font::width(txt::PRESS_A_TAIL, 30) + 48;
            float x = W / 2 - tw / 2;
            font::draw(txt::PRESS, x, 384, 30, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_LEFT, blink);
            x += font::width(txt::PRESS, 30) + 24;
            ui::buttonIcon(x, 404, "A", 17);
            font::draw(txt::PRESS_A_TAIL, x + 24, 384, 30, UI_WHITE, rgba(0x20, 0x30, 0x40), ALIGN_LEFT, blink);
        }
    }

    // Logo propio: letras gruesas que caen una a una con rebote y luego ondean; HERRI en rojo y KIROLAK en verde con
    // borde blanco y sombra; una txapela encima de la H y debajo una cinta blanca con los deportes
    void drawLogo(float cx, float y) {
        const float size = 82;
        const char* title = txt::GAME_TITLE;
        float total = font::width(title, size);
        float x = cx - total / 2;
        float firstX = x;
        bool second = false;
        for (int i = 0; title[i]; i++) {
            char ch[2] = {title[i], 0};
            float cw = font::width(ch, size);
            if (title[i] == ' ') {
                second = true;
                x += cw;
                continue;
            }
            float d = clampv((t_ - 0.15f - i * 0.06f) / 0.45f, 0.0f, 1.0f);
            if (d > 0) {
                float drop = (1 - easeOutBack(d)) * -90;
                float wave = d >= 1 ? sinf(t_ * 2.2f - i * 0.55f) * 3.5f : 0;
                float ly = y + drop + wave;
                Color fill = second ? rgba(0x12, 0x9A, 0x48) : rgba(0xE0, 0x2E, 0x28);
                font::draw(ch, x + cw / 2 + 4, ly + 7, size, rgba(0x08, 0x30, 0x50, 90), rgba(0x08, 0x30, 0x50, 90), ALIGN_CENTER,
                           smooth01(d * 2));
                font::draw(ch, x + cw / 2, ly, size, fill, UI_WHITE, ALIGN_CENTER, smooth01(d * 2));
            }
            x += cw;
        }
        // txapela sobre la H, que cae la primera
        float hd = easeOutBack(clampv((t_ - 0.9f) / 0.45f, 0.0f, 1.0f));
        if (hd > 0) {
            float hx = firstX + font::width("H", size) * 0.5f, hy = y - 6 - (1 - hd) * 60;
            const Color navy = rgba(0x1C, 0x22, 0x34);
            // boina vista de frente: cúpula baja y ala ancha, con borde blanco
            gfx::roundRect(hx - 44 + 3, hy - 13 + 5, 88, 28, 14, rgba(0x08, 0x30, 0x50, 60));
            gfx::circle(hx, hy - 14, 25, UI_WHITE, 24);
            gfx::roundRect(hx - 44, hy - 13, 88, 28, 14, UI_WHITE);
            gfx::circle(hx, hy - 14, 22, navy, 24);
            gfx::roundRect(hx - 41, hy - 10, 82, 22, 11, navy);
            gfx::roundRect(hx - 28, hy - 26, 22, 8, 4, rgba(0x4A, 0x54, 0x6C));  // brillo
            gfx::roundRect(hx - 3, hy - 46, 6, 12, 3, navy);                      // txertena
        }
        // cinta con los deportes
        float rd = easeOutBack(clampv((t_ - 1.1f) / 0.4f, 0.0f, 1.0f));
        if (rd > 0) {
            float tw = font::width(txt::GAME_SUBTITLE, 28) + 60, rw = tw * rd;
            float ry = y + 96;
            gfx::roundRect(cx - rw / 2 + 2, ry + 5, rw, 42, 21, rgba(0x08, 0x30, 0x50, 50));
            gfx::roundRect(cx - rw / 2, ry, rw, 42, 21, UI_WHITE);
            gfx::roundRect(cx - rw / 2 + 4, ry + 4, rw - 8, 34, 17, rgba(0xE6, 0xF6, 0xFC));
            gfx::rect(cx - rw / 2 + 22, ry + 36, (rw - 44) / 2, 3, rgba(0xE0, 0x2E, 0x28));
            gfx::rect(cx, ry + 36, (rw - 44) / 2, 3, rgba(0x12, 0x9A, 0x48));
            if (rd > 0.9f) font::draw(txt::GAME_SUBTITLE, cx, ry + 5, 28, UI_TEAL, UI_WHITE, ALIGN_CENTER);
        }
    }

private:
    Scene* pala_ = nullptr;
    float t_ = 0, botT_ = 1.0f;
    int last_ = 0;
    Log log_;
    Chips chips_;
    Aizkolari aizk_;
};

}  // namespace

Scene* makeTitleScene() { return new TitleScene(); }
