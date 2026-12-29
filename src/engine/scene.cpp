#include "engine/scene.h"
#include <stdio.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/tuning.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/sports.h"
#include "game/text.h"
#include "scenes/dev.h"
#include "scenes/scenes.h"

float Scene::musicVolume() const { return tuning::MENU_MUSIC_VOL; }

namespace scenes {

static Scene* s_cur = nullptr;
static Scene* s_next = nullptr;
static float s_fade = 1.0f;  // 1 = blanco (fundido estilo Wii Sports / Wii Party)
static bool s_fadingOut = false;

// Menú HOME estilo Nintendo Wii: banda superior oscura ("HOME Menua" + botón "Itxi"),
// dos grandes cápsulas centrales ("Homebrew Channel" / "Hasierara") con confirmación estilo Wii,
// y banda inferior oscura con el Wii Remote, pilas P1..P4 y ajuste rápido de vibración.
static bool s_homeOpen = false;
static ui::ListMenu s_homeMenu;
static ui::Confirm s_homeConfirm;
static float s_homeAnim = 0;
// Páginas, como en la consola: principal → "Wii Remote aukerak" (vibración, reconectar) → reconectando
enum HomePage { HOME_MAIN, HOME_REMOTE, HOME_RECONNECT };
static HomePage s_homePage = HOME_MAIN;
static ui::ListMenu s_remoteMenu;
static float s_reconT = 0;                 // s desde que empezó la búsqueda
static float s_reconFull = 0;              // s con los cuatro conectados
const float RECON_IGNORE_T = 1.5f;         // al empezar, los mandos aún se están soltando
const float RECON_MAX_T = 60.0f;           // sin nadie: se deja de buscar y vuelve a valer pulsar cualquier botón
static float s_homeT = 0;
static bool s_exit = false;

void start(Scene* first) {
    s_cur = first;
    s_fade = 1.0f;
}

static Scene* (*s_make)(const MatchConfig&) = nullptr;
static MatchConfig s_makeCfg;

void go(Scene* next) {
    if (s_next) delete s_next;
    s_next = next;
    s_make = nullptr;
    s_fadingOut = true;
}

void goMatch(Scene* (*make)(const MatchConfig&), const MatchConfig& cfg) {
    if (s_next) delete s_next;
    s_next = nullptr;
    s_make = make;
    s_makeCfg = cfg;
    s_fadingOut = true;
}

bool transitioning() { return s_fadingOut || s_next || s_make; }
float musicVolume() { return s_cur ? s_cur->musicVolume() : tuning::MENU_MUSIC_VOL; }
bool menuMusic() { return s_cur && !s_make && s_cur->menuMusic(); }

// Pila compacta en la barra oscura de HOME (si connected == false, contorno apagado como en la Wii)
static void drawHomeBattery(float x, float y, int bars, bool connected) {
    Color frame = connected ? rgba(0xE8, 0xF0, 0xF8) : rgba(0x52, 0x5A, 0x66);
    gfx::roundRect(x, y, 42, 18, 4, frame);
    gfx::rect(x + 42, y + 5, 3, 8, frame);
    gfx::roundRect(x + 2, y + 2, 38, 14, 3, rgba(0x14, 0x18, 0x20));
    if (!connected) return;
    Color fill = bars >= 2 ? rgba(0x46, 0xD8, 0x72) : bars == 1 ? UI_GOLD : UI_RED;
    for (int i = 0; i < 4; i++)
        if (i < bars || (bars == 0 && i == 0)) gfx::rect(x + 4 + i * 8.8f, y + 4, 7.2f, 10, fill);
}

static void drawHome() {
    const float W = gfx::screenW();
    const float a = easeOutCubic(s_homeAnim);
    gfx::begin2D();
    ui::fade(0.46f * a, rgba(0x04, 0x0C, 0x18));

    // --- Banda superior negra mate con línea azul celeste ---
    const float topH = 74.0f;
    float topY = (a - 1.0f) * topH;
    gfx::rectGrad(0, topY, W, topH, UI_HOME_BAR, UI_HOME_BAR_BOT);
    gfx::rect(0, topY + topH - 3, W, 3, UI_CYAN);
    font::plain(txt::HOME_TITLE, 34, topY + 19, 32, UI_WHITE);

    // Botón cápsula "Itxi" arriba a la derecha con icono circular de casita HOME
    if (s_homePage == HOME_MAIN) {
        float bw = 178, bh = 46, cx = W - 114, cy = topY + 36;
        s_homeMenu.place(2, cx - bw / 2, cy - bh / 2, bw, bh);
        float anim = s_homeMenu.anim[2];
        float s = 1.0f + 0.05f * easeOutBack(anim);
        float rw = bw * s, rh = bh * s;
        float bx = cx - rw / 2, by = cy - rh / 2;
        ui::glassPill(bx, by, rw, rh, rh / 2, anim, s_homeMenu.press[2]);
        gfx::circle(bx + 24, cy, 16, mixColor(UI_BLUE, UI_CYAN, anim), 20);
        ui::drawIcon(ui::ICON_HOME, bx + 24, cy, 20, UI_WHITE);
        font::plain(txt::HOME_CLOSE, bx + 48 + (rw - 56) * 0.5f, cy - 13, 24,
                    mixColor(UI_TEXT, UI_BLUE_DARK, anim), ALIGN_CENTER);
    }

    // --- Centro: botones estilo Wii ("Homebrew Channel" / "Hasierara"), o la página de los mandos ---
    const float centerY = 220 + (1.0f - a) * 28;
    const float gap = fminf(340.0f, W * 0.42f);
    const float btnW = fminf(296.0f, W * 0.38f);
    if (s_homePage == HOME_MAIN) {
        ui::menuButton(s_homeMenu, 0, W / 2 - gap * 0.5f, centerY, btnW, 88, txt::HOME_HBC);
        ui::menuButton(s_homeMenu, 1, W / 2 + gap * 0.5f, centerY, btnW, 88, txt::HOME_RESET);
    } else if (s_homePage == HOME_REMOTE) {
        char rbuf[48];
        snprintf(rbuf, sizeof(rbuf), "%s: %s", txt::SET_RUMBLE, save::data().settings.rumbleOff ? txt::NO : txt::YES);
        ui::menuButton(s_remoteMenu, 0, W / 2 - gap * 0.5f, centerY - 30, btnW, 84, rbuf);
        ui::menuButton(s_remoteMenu, 1, W / 2 + gap * 0.5f, centerY - 30, btnW, 84, txt::HOME_RECONNECT);
        ui::menuButton(s_remoteMenu, 2, W / 2, centerY + 66, 200, 54, txt::HOME_BACK);
    } else {
        // Reconectar: los cuatro huecos se van llenando en el orden en que se pulsa 1+2
        ui::panel(W / 2 - 290, 92, 580, 252);
        font::plain(txt::RECONNECT_TITLE, W / 2, 104, 32, UI_TEXT, ALIGN_CENTER);
        font::plain(txt::RECONNECT_SUB, W / 2, 142, 19, UI_TEXT_LIGHT, ALIGN_CENTER);
        int next = 0;
        while (next < input::MAX_PADS && s_reconT > RECON_IGNORE_T && input::pad(next).connected) next++;
        for (int i = 0; i < input::MAX_PADS; i++) {
            const bool conn = s_reconT > RECON_IGNORE_T && input::pad(i).connected;
            const float cx = W / 2 + (i - 1.5f) * 118, pulse = 0.5f + 0.5f * sinf(s_homeT * 6.0f);
            const Color col = conn ? WII_P_COLORS[i] : i == next ? mixColor(rgba(0xC4, 0xCE, 0xDA), WII_P_COLORS[i], pulse * 0.6f) : rgba(0xD4, 0xDC, 0xE6);
            gfx::roundRect(cx - 50, 172, 100, 124, 16, col);
            gfx::roundRect(cx - 46, 176, 92, 116, 13, conn ? mixColor(UI_WHITE, col, 0.18f) : UI_WHITE);
            char num[4];
            snprintf(num, sizeof(num), "%d", i + 1);
            if (conn) ui::wiimote2D(cx - 38, 184, 0.86f, i, 1);
            font::plain(num, conn ? cx + 24 : cx, 208, conn ? 38 : 46, col, ALIGN_CENTER);
        }
        if (next > 0) {
            const float tw = font::width(txt::RECONNECT_DONE, 24);
            ui::buttonIcon(W / 2 - tw / 2 - 6, 320, "A", 14);
            font::plain(txt::RECONNECT_DONE, W / 2 + 14, 306, 24, UI_BLUE_DARK, ALIGN_CENTER);
        }
    }

    // --- Banda inferior negra mate con Wii Remote, pilas P1..P4 y vibración ---
    const float botH = 114.0f;
    float botY = 480.0f - botH * a;
    gfx::rectGrad(0, botY, W, botH, UI_HOME_BAR_BOT, UI_HOME_BAR);
    gfx::rect(0, botY, W, 3, UI_CYAN);

    // Wii Remote asomando a la izquierda (como el menú HOME de la Wii)
    float pulse = 0.5f + 0.5f * sinf(s_homeT * 5.0f);
    ui::wiimote2D(fmaxf(34.0f, W * 0.08f), botY - 12, 1.05f, 0, pulse);

    // Cápsula de estado de los 4 mandos: P1 [||||] | P2 [    ] | P3 [    ] | P4 [    ]
    float pillW = fminf(488.0f, W - 190.0f);
    float pillX = W * 0.5f - pillW * 0.5f + 26.0f;
    float pillY = botY + 14.0f;
    gfx::roundRect(pillX - 1.5f, pillY - 1.5f, pillW + 3, 36, 18, rgba(0x88, 0x9A, 0xAE, 210));
    gfx::roundRect(pillX, pillY, pillW, 33, 16.5f, rgba(0x0E, 0x12, 0x1A, 245));
    float slotW = pillW / 4.0f;
    for (int i = 0; i < input::MAX_PADS; i++) {
        float sx = pillX + i * slotW;
        if (i > 0) gfx::rect(sx, pillY + 5, 1.5f, 23, rgba(0x5A, 0x66, 0x76, 180));
        bool conn = input::pad(i).connected;
        char lbl[4];
        snprintf(lbl, sizeof(lbl), "P%d", i + 1);
        font::plain(lbl, sx + 14, pillY + 6, 20, conn ? WII_P_COLORS[i] : rgba(0x52, 0x5A, 0x66));
        drawHomeBattery(sx + slotW - 56, pillY + 7.5f, input::batteryBars(i), conn);
    }

    // Debajo de las pilas, "Wii Remote aukerak" (como en la consola)
    if (s_homePage == HOME_MAIN) {
        float rw = 290, rh = 38, rcx = pillX + pillW * 0.5f, rcy = botY + 82;
        s_homeMenu.place(3, rcx - rw / 2, rcy - rh / 2, rw, rh);
        float anim = s_homeMenu.anim[3];
        float s = 1.0f + 0.04f * easeOutBack(anim);
        float bw = rw * s, bh = rh * s;
        gfx::roundRect(rcx - bw / 2, rcy - bh / 2, bw, bh, bh / 2,
                       mixColor(rgba(0x40, 0x4A, 0x58, 220), UI_CYAN, anim));
        gfx::roundRect(rcx - bw / 2 + 2, rcy - bh / 2 + 2, bw - 4, bh - 4, bh / 2 - 2,
                       mixColor(rgba(0x1E, 0x24, 0x30, 240), rgba(0x18, 0x3C, 0x5E, 245), anim));
        font::plain(txt::HOME_REMOTE_SET, rcx, rcy - 11, 21, UI_WHITE, ALIGN_CENTER);
    }

    // Diálogo de confirmación estilo Wii (con rayas finas) encima de HOME
    if (s_homeConfirm.open) {
        s_homeConfirm.draw(s_homeConfirm.action == 0 ? txt::EXIT_QUESTION : txt::HOME_RESET_Q);
    }
}

// Aviso de pilas bajas: una vez cuando un mando baja del 20 % (y otra si se cambian y vuelven a bajar)
static bool s_lowShown[input::MAX_PADS];
static float s_lowT = 0;
static int s_lowPad = 0;
static void updateBatteryToast(float dt) {
    s_lowT = fmaxf(0.0f, s_lowT - dt);
    for (int i = 0; i < input::MAX_PADS; i++) {
        bool low = input::batteryLow(i);
        if (low && !s_lowShown[i]) {
            s_lowShown[i] = true;
            s_lowT = 5.0f;
            s_lowPad = i;
        } else if (!low && input::pad(i).connected) {
            s_lowShown[i] = false;
        }
    }
}

static void drawBatteryToast() {
    if (s_lowT <= 0) return;
    char buf[64];
    snprintf(buf, sizeof(buf), txt::BATTERY_LOW, s_lowPad + 1);
    float w = gfx::screenW(), tw = font::width(buf, 20) + 84;
    float a = clampv(s_lowT * 2, 0.0f, 1.0f), y = 12 - (1 - a) * 20;
    gfx::begin2D();
    gfx::roundRect(w / 2 - tw / 2 - 2, y - 2, tw + 4, 40, 20, withAlpha(UI_RED, 0.55f * a));
    gfx::roundRect(w / 2 - tw / 2, y, tw, 36, 18, withAlpha(rgba(255, 255, 255, 245), a));
    ui::battery(w / 2 - tw / 2 + 14, y + 9, 0);
    font::plain(buf, w / 2 + 22, y + 7, 20, withAlpha(UI_RED, a), ALIGN_CENTER);
}

static void openRemotePage() {
    s_homePage = HOME_REMOTE;
    s_remoteMenu = ui::ListMenu();
    s_remoteMenu.count = 3;
    s_remoteMenu.horizontal = true;
    s_remoteMenu.sel = 1;
}

static void updateRemotePage(float dt, u32 down) {
    if (s_homePage == HOME_RECONNECT) {
        s_reconT += dt;
        if (s_reconT < RECON_IGNORE_T) return;
        const int n = input::connectedCount();
        s_reconFull = n == input::MAX_PADS ? s_reconFull + dt : 0;
        const bool done = n > 0 && (down & (WPAD_BUTTON_A | WPAD_BUTTON_HOME));
        if (done || s_reconFull > 1.2f || (n == 0 && s_reconT > RECON_MAX_T)) {
            input::stopReconnect();
            audio::play(SFX_OK, 0.6f);
            openRemotePage();
        }
        return;
    }
    const int r = s_remoteMenu.update(dt, down);
    if (r == 0) {
        save::data().settings.rumbleOff = !save::data().settings.rumbleOff;
        save::applySettings();
        save::write();
        if (!save::data().settings.rumbleOff) input::rumble(ui::pointer().valid ? ui::pointer().pad : 0, 0.14f);
    } else if (r == 1) {
        s_homePage = HOME_RECONNECT;
        s_reconT = s_reconFull = 0;
        input::startReconnect();
    } else if (r == 2 || r == -2 || (down & WPAD_BUTTON_HOME)) {
        s_homePage = HOME_MAIN;
        audio::play(SFX_BACK, 0.6f);
    }
}

static bool s_openRequest = false;
static int s_openSel = 2;
void openExitDialog() {
    s_openRequest = true;
    s_openSel = 0;  // desde "Irten" del menú: marca "Homebrew Channel"
}

bool frame(float dt) {
    ui::updatePointer();
    updateBatteryToast(dt);
    // Menú HOME global: congela la escena actual
    bool justOpened = false;
    if (!s_homeOpen && !transitioning() && (s_openRequest || input::anyDown(WPAD_BUTTON_HOME) >= 0)) {
        int wantSel = s_openRequest ? s_openSel : 2;  // botón HOME: marca "Itxi" por seguridad
        s_openRequest = false;
        justOpened = true;
        s_homeOpen = true;
        s_homeAnim = 0;
        s_homeT = 0;
        s_homeConfirm.open = false;
        s_homePage = HOME_MAIN;
        s_homeMenu = ui::ListMenu();
        s_homeMenu.count = 4;
        s_homeMenu.horizontal = true;
        s_homeMenu.sel = wantSel;
        input::stopRumble();
        audio::play(SFX_OK, 0.6f);
    }
#ifdef HOME_DEMO  // prueba sin mando: abre el menú HOME y pasa por sus tres páginas (3 s cada una)
    static float demoT = 0;
    demoT += dt;
    if (demoT > 1.0f && !s_homeOpen) openExitDialog();
    if (s_homeOpen && s_homePage == HOME_MAIN && demoT > 4.0f && demoT < 5.0f) openRemotePage();
    if (s_homeOpen && s_homePage == HOME_REMOTE && demoT > 7.0f && demoT < 7.5f) {
        s_homePage = HOME_RECONNECT;
        s_reconT = 0;
        input::startReconnect();
        demoT = 8.0f;
    }
#endif
    if (justOpened) {
    } else if (s_homeOpen) {
        s_homeT += dt;
        s_homeAnim = approach(s_homeAnim, 1.0f, 12.0f, dt);
        u32 down = input::allDown();
        if (s_homePage != HOME_MAIN) {
            updateRemotePage(dt, down);
        } else if (s_homeConfirm.open) {
            int cr = s_homeConfirm.update(dt, down);
            if (cr == 1) {
                if (s_homeConfirm.action == 0) {
                    s_exit = true;
                } else {
                    s_homeOpen = false;
                    s_homeAnim = 0;
                    go(makeTitleScene());
                }
            } else if (down & WPAD_BUTTON_HOME) {
                s_homeConfirm.open = false;
                audio::play(SFX_BACK, 0.6f);
            }
        } else {
            int r = s_homeMenu.update(dt, down);
            if (r == 0 || r == 1) {
                s_homeConfirm.ask(r);
            } else if (r == 2 || r == -2 || (down & WPAD_BUTTON_HOME)) {
                s_homeOpen = false;
                s_homeAnim = 0;
                if (down & WPAD_BUTTON_HOME) audio::play(SFX_BACK, 0.6f);
            } else if (r == 3) {
                openRemotePage();
            }
        }
    } else if (s_fadingOut) {
        s_fade = fminf(1.0f, s_fade + dt * 4.5f);
        if (s_fade >= 1.0f) {
            s_fadingOut = false;
            if (s_make) {  // en blanco: ahora se construye la partida
                s_next = s_make(s_makeCfg);
                s_make = nullptr;
            }
            if (s_next) {
                delete s_cur;
                s_cur = s_next;
                s_next = nullptr;
            }
        }
    } else {
        s_fade = fmaxf(0.0f, s_fade - dt * 4.5f);
        if (s_cur) s_cur->update(dt);
    }

    gfx::beginFrame();
    if (s_cur) s_cur->draw();
    gfx::begin2D();
    ui::fade(smooth01(s_fade), UI_WHITE);  // fundido en blanco luminoso estilo Wii Sports / Wii Party
    if (s_homeOpen) drawHome();
    drawBatteryToast();
    ui::drawPointers();  // la mano de cada mando, si la escena (o HOME) usa el puntero
    dev::drawOverlay();
    gfx::endFrame();
    return !s_exit;
}

}  // namespace scenes
