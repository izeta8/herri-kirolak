// Menú principal estilo Wii Party / Wii Sports (tarjeta destacada "Jokatu" + mosaico + Mii 3D saludando),
// y pantalla de récords con pestañas estilo Wii Sports Resort.
#include <stdio.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/ui.h"
#include "game/online.h"
#include "game/palette.h"
#include "game/text.h"
#include "scenes/common.h"
#include "scenes/scenes.h"

namespace {

class MainMenu : public Scene {
public:
    bool menuMusic() const override { return true; }
    explicit MainMenu(int sel) {
        online::leaveAll();  // en el menú no se está en ninguna sala
        menu_.count = 5;
        menu_.sel = clampv(sel, 0, 4);
        waveT_ = 1.6f;  // el Mii saluda al entrar al menú
    }

    void update(float dt) override {
        t_ += dt;
        waveT_ = fmaxf(0.0f, waveT_ - dt);
        u32 down = input::allDown();
        // Navegación natural en el mosaico: 0 = Jokatu (arriba); debajo, dos filas de dos: 1 2 / 3 4
        int prevSel = menu_.sel;
        int want = prevSel;
        if (down & WPAD_BUTTON_DOWN) want = prevSel == 0 ? 1 : prevSel >= 3 ? 0 : prevSel + 2;
        else if (down & WPAD_BUTTON_UP) want = prevSel == 0 ? 3 : prevSel >= 3 ? prevSel - 2 : 0;
        else if ((down & (WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT)) && prevSel > 0) want = prevSel % 2 ? prevSel + 1 : prevSel - 1;
        if (want != prevSel) {
            menu_.sel = want;
            audio::play(SFX_MOVE, 0.6f);
        }
        // Pasamos solo A/B a ListMenu (las flechas ya las manejó la cuadrícula; el puntero sigue activo)
        int r = menu_.update(dt, down & (WPAD_BUTTON_A | WPAD_BUTTON_B));
        if (menu_.sel != prevSel) waveT_ = 0.9f;  // el Mii reacciona brevemente al cambiar
        if (r == 0) scenes::go(makeSetupScene());
        else if (r == 1) scenes::go(makeOnlineScene());
        else if (r == 2) scenes::go(makeRecordsScene());
        else if (r == 3) scenes::go(makeSettingsScene());
        else if (r == 4) scenes::openExitDialog();
        else if (r == -2) scenes::go(makeTitleScene());
    }

    void draw() override {
        gfx::begin2D();
        ui::background(t_);
        const float W = gfx::screenW();
        const bool wide = gfx::widescreen();
        // Mii del jugador 1 a la derecha sobre la peana luminosa, saludando y mirando hacia el menú
        float lookYaw = sinf(t_ * 0.65f) * 0.35f - 0.15f;
        if (ui::pointer().valid) lookYaw = clampv((ui::pointer().x - W * 0.78f) * 0.0012f, -0.45f, 0.45f);
        drawCharacterPreview(Appearance::from(save::data().profiles[0]), (wide ? 1.05f : 0.85f), lookYaw, t_,
                             waveT_ > 0 ? 1.0f : 0.0f);
        gfx::begin2D();
        ui::header(txt::GAME_TITLE, ui::ICON_SPORTS);

        // Mosaico izquierdo estilo Wii Party: tarjeta grande "Jokatu" y debajo Online, Errekorrak, Aukerak e Irten
        float areaW = wide ? 452.0f : 386.0f;
        float x0 = wide ? 42.0f : 22.0f;
        float cx = x0 + areaW * 0.5f;
        ui::menuCard(menu_, 0, cx, 142, areaW, 120, txt::PLAY, txt::GAME_SUBTITLE, UI_BLUE, ui::ICON_SPORTS);

        float gap = 14.0f;
        float tw = (areaW - gap) * 0.5f;
        float th = 84.0f;
        float lx = x0 + tw * 0.5f, rx = x0 + tw + gap + tw * 0.5f;
        ui::menuCard(menu_, 1, lx, 258, tw, th, txt::ONLINE, nullptr, UI_GREEN, ui::ICON_PLAYERS);
        ui::menuCard(menu_, 2, rx, 258, tw, th, txt::RECORDS, nullptr, UI_ORANGE, ui::ICON_RECORDS);
        ui::menuCard(menu_, 3, lx, 356, tw, th, txt::SETTINGS, nullptr, UI_TEAL, ui::ICON_SETTINGS);
        ui::menuCard(menu_, 4, rx, 356, tw, th, txt::EXIT, nullptr, UI_RED, ui::ICON_EXIT);

        ui::hints(txt::SELECT, txt::BACK);
    }

private:
    ui::ListMenu menu_;
    float t_ = 0;
    float waveT_ = 0;
};

class RecordsScene : public Scene {
public:
    bool menuMusic() const override { return true; }
    void update(float dt) override {
        t_ += dt;
        u32 down = input::allDown();
        ui::usePointer();
        if (ui::backClicked(down)) {
            scenes::go(makeMainMenu(2));
            return;
        }
        const float W = gfx::screenW();
        if (down & WPAD_BUTTON_A) {
            if (ui::pointerOver(W / 2 - 210, 74, 196, 44)) {
                if (page_ != 0) {
                    page_ = 0;
                    audio::play(SFX_MOVE, 0.6f);
                }
                return;
            }
            if (ui::pointerOver(W / 2 + 14, 74, 196, 44)) {
                if (page_ != 1) {
                    page_ = 1;
                    audio::play(SFX_MOVE, 0.6f);
                }
                return;
            }
        }
        if (down & WPAD_BUTTON_B) {
            audio::play(SFX_BACK, 0.7f);
            scenes::go(makeMainMenu(2));
            return;
        }
        if (down & (WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT)) {
            page_ = 1 - page_;
            audio::play(SFX_MOVE, 0.6f);
        }
    }

    void draw() override {
        gfx::begin2D();
        ui::background(t_);
        ui::header(txt::RECORDS, ui::ICON_RECORDS);
        const float W = gfx::screenW();

        // Pestañas estilo Wii Sports Resort (Aizkolaritza / Pala)
        const char* tabs[2] = {txt::AIZKOLARITZA, txt::PALA};
        for (int i = 0; i < 2; i++) {
            float tx = W / 2 + (i == 0 ? -210 : 14), ty = 74, tw = 196, th = 42;
            bool on = page_ == i;
            bool hov = ui::pointerOver(tx, ty, tw, th);
            gfx::roundRect(tx + 1, ty + 3, tw, th, 21, rgba(0x06, 0x28, 0x50, 42));
            gfx::roundRect(tx, ty, tw, th, 21, on ? UI_WHITE : (hov ? UI_CYAN : rgba(255, 255, 255, 200)));
            gfx::roundRectGrad(tx + 3, ty + 3, tw - 6, th - 6, 18,
                               on ? UI_SKY_L : UI_PEARL_TOP,
                               on ? UI_BLUE_DARK : rgba(0xD8, 0xE6, 0xF2, 230));
            if (on)
                gfx::roundRectGrad(tx + 6, ty + 4, tw - 12, 14, 7, rgba(255, 255, 255, 115), rgba(255, 255, 255, 0));
            font::draw(tabs[i], tx + tw / 2, ty + 7, 23, on ? UI_WHITE : UI_TEXT_LIGHT,
                       on ? UI_BLUE_DARK : UI_WHITE, ALIGN_CENTER);
        }

        float pw = fminf(620.0f, W - 48.0f), px = W / 2 - pw / 2;
        ui::panel(px, 128, pw, 266);
        char buf[64], tbuf[32];
        if (page_ == 1) {
            const PalaRecords& r = save::data().pala;
            const char* names[2] = {txt::REC_PALA_STREAK, txt::REC_PALA_RALLY};
            int vals[2] = {r.bestStreak, r.bestRally};
            const char* who[2] = {r.streakName, r.rallyName};
            for (int i = 0; i < 2; i++) {
                float y = 152 + i * 112;
                ui::glassPill(px + 20, y, pw - 40, 94, 18, 0);
                if (vals[i]) ui::medal(px + 54, y + 47, 18, 1);
                else gfx::circle(px + 54, y + 47, 14, rgba(0xD0, 0xDE, 0xEA), 18);
                font::plain(names[i], px + 84, y + 14, 24, UI_TEXT);
                if (vals[i]) {
                    snprintf(tbuf, sizeof(tbuf), txt::REC_HITS, vals[i]);
                    font::draw(tbuf, px + pw - 38, y + 26, 32, UI_BLUE_DARK, UI_WHITE, ALIGN_RIGHT);
                    font::plain(who[i], px + 84, y + 50, 21, UI_TEXT_LIGHT);
                } else {
                    font::plain(txt::NO_RECORD, px + pw - 38, y + 36, 21, UI_TEXT_LIGHT, ALIGN_RIGHT);
                }
            }
        } else {
            for (int i = 0; i < REC_COUNT; i++) {
                float y = 144 + i * 58;
                ui::glassPill(px + 20, y, pw - 40, 48, 24, 0);
                if (i == REC_TRAINING) snprintf(buf, sizeof(buf), "%s", txt::REC_TRAINING);
                else snprintf(buf, sizeof(buf), txt::REC_COMP, i);
                const Record& r = save::data().records[i];
                if (r.timeMs) ui::medal(px + 48, y + 24, 14, 1);
                else gfx::circle(px + 48, y + 24, 11, rgba(0xD0, 0xDE, 0xEA), 16);
                font::plain(buf, px + 72, y + 11, 23, UI_TEXT);
                if (r.timeMs) {
                    ui::formatTime(r.timeMs, tbuf, sizeof(tbuf));
                    font::draw(tbuf, px + pw - 36, y + 6, 30, UI_BLUE_DARK, UI_WHITE, ALIGN_RIGHT);
                    font::plain(r.name, px + pw - 165, y + 12, 20, UI_TEXT_LIGHT, ALIGN_RIGHT);
                } else {
                    font::plain(txt::NO_RECORD, px + pw - 36, y + 13, 20, UI_TEXT_LIGHT, ALIGN_RIGHT);
                }
            }
        }
        if (!save::available()) font::plain(txt::NO_SAVE, W / 2, 398, 16, UI_TEXT_LIGHT, ALIGN_CENTER);
        ui::hints(nullptr, txt::BACK);
    }

private:
    float t_ = 0;
    int page_ = 0;
};

}  // namespace

Scene* makeMainMenu(int sel) { return new MainMenu(sel); }
Scene* makeRecordsScene() { return new RecordsScene(); }
