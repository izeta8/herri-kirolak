// Aukerak: ajustes del juego. Cada fila cambia su valor con la cruceta (←/→) o con A (también con el puntero: A sobre
// la fila o sobre sus flechas). B guarda y vuelve al menú. Abajo se ve dónde se guarda la partida.
// Última fila: "Kolpe proba" (la prueba del gesto de cada deporte): ←/→ eligen el deporte y A la abre.
#include <stdio.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/sports.h"
#include "game/text.h"
#include "scenes/scenes.h"

namespace {

enum Row { R_RUMBLE, R_LANDING, R_SENS, R_LR, R_UD, R_TEST, R_COUNT };

// Al volver de la Kolpe proba, la misma fila y el mismo deporte
int s_sel = 0, s_testSport = 0;

// Siguiente deporte con prueba del gesto en la dirección dir
int nextTestSport(int from, int dir) {
    int n = sportCount(), s = from;
    for (int k = 0; k < n; k++) {
        s = (s + dir + n) % n;
        if (sport(s).makeGestureTest) return s;
    }
    return from;
}

class SettingsScene : public Scene {
public:
    SettingsScene() {
        menu_.count = R_COUNT;
        menu_.sel = s_sel;
        before_ = save::data().settings;
        if (!sport(s_testSport).makeGestureTest) s_testSport = nextTestSport(s_testSport, 1);
    }

    void update(float dt) override {
        t_ += dt;
        u32 down = input::allDown();
        Settings& st = save::data().settings;
        int dir = (down & WPAD_BUTTON_RIGHT) ? 1 : (down & WPAD_BUTTON_LEFT) ? -1 : 0;
        bool open = false;  // A en la fila de la Kolpe proba (no en sus flechas): abrirla
        // Con el puntero, A sobre la flecha izquierda cambia hacia atrás; A en el resto de la fila, hacia delante
        if ((down & WPAD_BUTTON_A) && menu_.hovered() >= 0) {
            int i = menu_.hovered();
            float ax = menu_.rx[i] + menu_.rw[i];
            dir = ui::pointerOver(ax - 220, menu_.ry[i], 60, menu_.rh[i]) ? -1 : 1;
            if (i == R_TEST) dir = ui::pointerOver(ax - 220, menu_.ry[i], 60, menu_.rh[i]) ? -1
                                 : ui::pointerOver(ax - 60, menu_.ry[i], 60, menu_.rh[i]) ? 1 : 0;
            open = i == R_TEST && !dir;
            menu_.sel = i;
            down &= ~WPAD_BUTTON_A;
        } else if (down & WPAD_BUTTON_A) {
            dir = menu_.sel == R_TEST ? 0 : 1;
            open = menu_.sel == R_TEST;
            down &= ~WPAD_BUTTON_A;
        }
        if (open) {
            s_sel = R_TEST;
            audio::play(SFX_OK, 0.8f);
            saveIfChanged();
            scenes::go(sport(s_testSport).makeGestureTest());
            return;
        }
        // En esta pantalla izquierda/derecha cambian el valor, no la fila
        int r = menu_.update(dt, down & ~(WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT));
        if (dir) {
            switch (menu_.sel) {
                case R_RUMBLE: st.rumbleOff = !st.rumbleOff; break;
                case R_LANDING: st.hideLanding = !st.hideLanding; break;
                case R_SENS: st.sensitivity = (u8)((st.sensitivity + dir + 3) % 3); break;
                case R_LR: st.tiltInverted = !st.tiltInverted; break;
                case R_UD: st.raiseInverted = !st.raiseInverted; break;
                case R_TEST: s_testSport = nextTestSport(s_testSport, dir); break;
            }
            save::applySettings();
            audio::play(SFX_MOVE, 0.6f);
            if (menu_.sel == R_RUMBLE && !st.rumbleOff) input::rumble(ui::pointer().valid ? ui::pointer().pad : 0, 0.15f);
            flash_[menu_.sel] = 1.0f;
        }
        for (float& f : flash_) f = fmaxf(0.0f, f - dt * 3);
        if (r == -2) {
            s_sel = 0;
            saveIfChanged();
            scenes::go(makeMainMenu(3));
        }
    }

    // Guardar solo si algo ha cambiado
    void saveIfChanged() {
        const Settings& a = before_;
        const Settings& st = save::data().settings;
        if (a.rumbleOff != st.rumbleOff || a.hideLanding != st.hideLanding || a.sensitivity != st.sensitivity ||
            a.tiltInverted != st.tiltInverted || a.raiseInverted != st.raiseInverted)
            save::write();
        before_ = st;
    }

    void draw() override {
        const float W = gfx::screenW();
        char buf[160];
        gfx::begin2D();
        ui::background(t_);
        ui::header(txt::SETTINGS);
        const Settings& st = save::data().settings;
        const char* labels[R_COUNT] = {txt::SET_RUMBLE, txt::SET_LANDING, txt::SET_AIZKO_SENS, txt::SET_AIZKO_LR,
                                       txt::SET_AIZKO_UD, txt::SET_TEST};
        const char* sens[3] = {txt::SENS_SOFT, txt::SENS_NORMAL, txt::SENS_HARD};
        float pw = fminf(640.0f, W - 60), px = W / 2 - pw / 2;
        for (int i = 0; i < R_COUNT; i++) {
            float y = 92 + i * 46, a = menu_.anim[i];
            menu_.place(i, px, y, pw, 40);
            ui::row(px, y, pw, 40, a);
            font::plain(labels[i], px + 26, y + 8, 24, UI_TEXT);
            const char* v = nullptr;
            switch (i) {
                case R_RUMBLE: v = st.rumbleOff ? txt::NO : txt::YES; break;
                case R_LANDING: v = st.hideLanding ? txt::NO : txt::YES; break;
                case R_SENS: v = sens[st.sensitivity % 3]; break;
                case R_LR: v = st.tiltInverted ? txt::YES : txt::NO; break;
                case R_UD: v = st.raiseInverted ? txt::YES : txt::NO; break;
                case R_TEST: v = sport(s_testSport).name; break;
            }
            float vx = px + pw - 110, s = 1.0f + 0.15f * flash_[i];
            float vs = i == R_TEST ? 20.0f : 26.0f;  // "Aizkolaritza" no cabe entre las flechas a 26
            font::draw(v, vx, y + 6 + (26 - vs) * 0.4f - 2 * flash_[i], vs * s, UI_TEAL, UI_WHITE, ALIGN_CENTER);
            if (a > 0.5f) {
                gfx::triangle(vx - 80, y + 20, vx - 68, y + 11, vx - 68, y + 29, UI_TEAL);
                gfx::triangle(vx + 80, y + 20, vx + 68, y + 11, vx + 68, y + 29, UI_TEAL);
            }
        }
        if (save::available()) snprintf(buf, sizeof(buf), txt::SAVE_WHERE, save::location());
        else snprintf(buf, sizeof(buf), "%s", txt::NO_SAVE);
        float tw = font::width(buf, 17) + 36;
        gfx::roundRect(W / 2 - tw / 2, 370, tw, 28, 14, rgba(255, 255, 255, 200));
        font::plain(buf, W / 2, 374, 17, save::available() ? UI_TEXT_LIGHT : UI_RED, ALIGN_CENTER);
        ui::hints(menu_.sel == R_TEST ? txt::OPEN : txt::EDIT, txt::BACK);
    }

private:
    ui::ListMenu menu_;
    Settings before_;
    float t_ = 0;
    float flash_[R_COUNT] = {};
};

}  // namespace

Scene* makeSettingsScene() { return new SettingsScene(); }
