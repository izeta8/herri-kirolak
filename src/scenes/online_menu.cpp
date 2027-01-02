// Online: cuántos sois aquí → Miis → crear sala, entrar con el código de un amigo o buscar rival → la sala (quién contra
// quién) → partido. La conexión y el partido los lleva game/online; aquí solo se enseña lo que dice.
#include <stdio.h>
#include <string.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/ui.h"
#include "game/character.h"
#include "game/online.h"
#include "game/palette.h"
#include "game/text.h"
#include "scenes/common.h"
#include "scenes/miiselect.h"
#include "scenes/scenes.h"

namespace {

enum Step { ST_WHO, ST_MIIS, ST_CONNECTING, ST_MENU, ST_CODE, ST_QUEUE, ST_ROOM };
const float PANEL_Y = 130, PANEL_H = 220, FEET_Y = 290, CAM_FOV = 21, CAM_DIST = 12;
const Color TEAM_COLORS[2] = {0xD8343CFF, 0x1E8CE8FF};  // como en Posizioak
const int KEYS = 12;  // teclado del código: 1-9, borrar, 0, OK
MatchConfig s_cfg;    // los de aquí: se recuerdan mientras el juego esté encendido

class OnlineScene : public Scene {
public:
    bool menuMusic() const override { return true; }
    explicit OnlineScene(bool preview = false) : preview_(preview) {
        s_cfg.sport = 1;
        s_cfg.training = false;
        if (preview_) {
            fakeRoom();
            enter(ST_WHO);
            return;
        }
        enter(stepFor(online::phase()));
    }

    void update(float dt) override {
        t_ += dt;
        errorT_ = fmaxf(0.0f, errorT_ - dt);
        for (float& h : hop_) h = fmaxf(0.0f, h - dt * 3.0f);
        if (preview_) {  // una pantalla cada 2 s
            static const Step PAGES[] = {ST_WHO, ST_MENU, ST_CODE, ST_QUEUE, ST_ROOM};
            const int k = (int)(t_ / 2);
            const Step want = PAGES[k < 4 ? k : 4];
            if (want != step_) enter(want);
            if (k >= 6) fake_.doubles = false, fake_.n = 1, fake_.code = 9038;
        } else {
            if (online::takeStart()) {
                MatchConfig cfg = s_cfg;
                cfg.online = true;
                cfg.doubles = online::match().doubles;
                cfg.rounds = online::match().rounds;
                cfg.level = online::match().level;
                cfg.numPlayers = MAX_PLAYERS;
                scenes::goMatch(makePalaScene, cfg);
                return;
            }
            if (scenes::transitioning()) return;
            if (const online::Error e = online::error()) {
                error_ = e;
                errorT_ = 5;
                audio::play(SFX_BAD, 0.5f);
            }
#ifdef ONLINE_AUTO
            automatic(dt);
#endif
            // La pantalla sigue a la conexión
            const Step now = stepFor(online::phase());
            if (now == ST_WHO) {
                if (step_ > ST_MIIS) enter(ST_WHO);
            } else if (now != step_ && !(now == ST_MENU && step_ == ST_CODE)) {
                enter(now);
            }
        }
        const u32 down = input::allDown();
        switch (step_) {
            case ST_WHO: {
                const int r = menu_.update(dt, down);
                if (r == -2) scenes::go(makeMainMenu(1));
                else if (r >= 0) {
                    s_cfg.numPlayers = r + 1;
                    enter(ST_MIIS);
                }
                break;
            }
            case ST_MIIS: {
                const MiiSelect::Result r = miis_.update(s_cfg, dt);
                if (r == MiiSelect::BACK) enter(ST_WHO);
                else if (r == MiiSelect::DONE) connect();
                break;
            }
            case ST_CONNECTING:
                if (back(down)) leave();
                break;
            case ST_MENU: {
                const int r = menu_.update(dt, down);
                if (r == -2) leave();
                else if (r == 0) online::create();
                else if (r == 1) enter(ST_CODE);
                else if (r == 2) online::queue(s_cfg.numPlayers > 1);
                break;
            }
            case ST_CODE: updateCode(dt, down); break;
            case ST_QUEUE:
                if (back(down)) online::leaveRoom();
                break;
            case ST_ROOM: updateRoom(dt, down); break;
        }
    }

    void draw() override;

private:
    static Step stepFor(online::Phase p) {
        switch (p) {
            case online::OFF: return ST_WHO;
            case online::CONNECTING: return ST_CONNECTING;
            case online::IDLE: return ST_MENU;
            case online::QUEUED: return ST_QUEUE;
            default: return ST_ROOM;
        }
    }
    static bool back(u32 down) {
        ui::usePointer();
        if (!(down & WPAD_BUTTON_B) && !ui::backClicked(down)) return false;
        audio::play(SFX_BACK, 0.7f);
        return true;
    }
    void enter(Step s) {
        step_ = s;
        menu_ = ui::ListMenu();
        if (s == ST_WHO) {
            menu_.count = 3;
            menu_.horizontal = true;
            menu_.sel = clampv(s_cfg.numPlayers - 1, 0, 2);
        } else if (s == ST_MIIS) {
            miis_.start(s_cfg, 0);
        } else if (s == ST_MENU) {
            menu_.count = 3;
        } else if (s == ST_CODE) {
            menu_.count = KEYS;
            menu_.cols = 3;
            code_[0] = 0;
            if (preview_) strcpy(code_, "47");
        } else if (s == ST_ROOM) {
            menu_.count = 3;
            menu_.horizontal = true;
            menu_.sel = clampv(room().rounds - 1, 0, 2);
        }
    }
    void connect() {
        Profile mine[3];
        for (int k = 0; k < 3; k++) mine[k] = save::data().profiles[s_cfg.profile[k] % MAX_PROFILES];
        online::connect(mine, s_cfg.numPlayers);
        enter(stepFor(online::phase()));
    }
    void leave() {
        online::leaveAll();
        enter(ST_WHO);
    }

    void updateCode(float dt, u32 down) {
        const int len = strlen(code_);
        menu_.enabled[11] = len == 4;
        const int r = menu_.update(dt, down);
        if (r == -2) {
            if (len) code_[len - 1] = 0;  // B borra; sin nada que borrar, sale
            else enter(ST_MENU);
        } else if (r == 9) {
            if (len) code_[len - 1] = 0;
        } else if (r == 11) {
            if (len == 4 && !preview_) online::join(atoi(code_));
        } else if (r >= 0 && len < 4) {
            code_[len] = r == 10 ? '0' : (char)('1' + r);
            code_[len + 1] = 0;
            if (len == 3) menu_.sel = 11;  // ya está entero: solo falta OK
        }
    }

    void updateRoom(float dt, u32 down) {
        const online::RoomInfo& r = room();
        if (back(down)) {
            if (!preview_) online::leaveRoom();
            return;
        }
        for (int i = 0; i < r.n; i++) {
            if (r.who[i].cid != r.me) continue;
            const input::Pad& in = input::pad(r.who[i].local);
            if (!in.connected) continue;
            const int s = r.who[i].slot, row = r.doubles ? s % 2 : 0;
            int want = -1;
            if (in.down & WPAD_BUTTON_LEFT) want = r.doubles ? row : 0;
            if (in.down & WPAD_BUTTON_RIGHT) want = r.doubles ? 2 + row : 1;
            if (r.doubles && (in.down & WPAD_BUTTON_UP)) want = s / 2 * 2;
            if (r.doubles && (in.down & WPAD_BUTTON_DOWN)) want = s / 2 * 2 + 1;
            if (want >= 0 && want != s && !preview_) {
                online::setSlot(r.who[i].local, want);
                hop_[want] = 1;
                audio::play(SFX_MOVE, 0.7f, 1.15f);
            }
        }
        if (preview_) menu_.update(dt, 0);
        if (!r.amHost() || preview_) return;
        if ((down & WPAD_BUTTON_MINUS) && r.n <= 2) online::setConfig(!r.doubles, r.rounds, r.level), audio::play(SFX_MOVE, 0.6f);
        if ((down & WPAD_BUTTON_PLUS) && r.doubles) online::setConfig(r.doubles, r.rounds, (r.level + 1) % 3), audio::play(SFX_MOVE, 0.6f);
        if (!canStart()) return;
        const int b = menu_.update(dt, down & WPAD_BUTTON_A);
        // (las flechas mueven de sitio a cada uno: los tantos se eligen con el puntero, o con 1 y 2)
        if (down & WPAD_BUTTON_1) menu_.sel = (menu_.sel + 2) % 3, audio::play(SFX_MOVE, 0.5f);
        if (down & WPAD_BUTTON_2) menu_.sel = (menu_.sel + 1) % 3, audio::play(SFX_MOVE, 0.5f);
        if (b >= 0) {
            online::setConfig(r.doubles, b + 1, r.level);
            online::startMatch();
        }
    }
    bool canStart() const {
        const online::RoomInfo& r = room();
        for (int i = 0; i < r.n; i++)
            if (r.who[i].cid != r.me) return true;
        return false;
    }

    const online::RoomInfo& room() const { return preview_ ? fake_ : online::room(); }
    void fakeRoom() {  // prueba: la sala sin servidor (escena 29)
        fake_.code = 4721;
        fake_.doubles = true;
        fake_.host = 1;
        fake_.me = 1;
        fake_.n = 3;
        for (int i = 0; i < 3; i++) {
            fake_.who[i].prof = save::data().profiles[i];
            fake_.who[i].cid = i == 2 ? 2 : 1;
            fake_.who[i].local = i % 2;
            fake_.who[i].slot = i;
        }
    }

#ifdef ONLINE_AUTO
    // Prueba sin manos (scripts/online-test.ps1): entra, busca rival y juega con la CPU de mano
    void automatic(float dt) {
        autoT_ += dt;
        if (autoT_ < 1.0f) return;
        autoT_ = 0;
        s_cfg.numPlayers = ONLINE_AUTO;
#ifndef ONLINE_DOUBLES
#define ONLINE_DOUBLES 0
#endif
        if (online::phase() == online::OFF) connect();
#ifdef ONLINE_CODED  // con sala y código (server.py --code 4721): el primero la crea, los demás entran y el anfitrión empieza
        else if (online::phase() == online::IDLE) tried_ ? online::create() : online::join(4721), tried_ = !tried_;
        else if (online::phase() == online::ROOM && room().code != 4721) online::leaveRoom();
        else if (online::phase() == online::ROOM && room().amHost() && canStart()) online::startMatch();
#else
        else if (online::phase() == online::IDLE) online::queue(ONLINE_DOUBLES);
        else if (online::phase() == online::ROOM) online::leaveRoom();
#endif
    }
    float autoT_ = 0;
    bool tried_ = false;
#endif

    // Ayuda de una línea, sobre una pastilla clara (el fondo es la plaza)
    static void help(const char* s) {
        const float W = gfx::screenW(), size = font::fit(s, 17, W - 70), w = font::width(s, size) + 32;
        gfx::roundRect(W / 2 - w / 2, 354, w, 27, 13, rgba(255, 255, 255, 215));
        font::plain(s, W / 2, 358, size, UI_TEXT, ALIGN_CENTER);
    }
    void drawMenu();
    void drawCode();
    void drawBusy(const char* text);
    void drawRoom();
    float slotX(int s) const {
        const float W = gfx::screenW(), pw = W / 2 - 36;
        const int team = room().doubles ? s / 2 : s;
        const float px = team == 0 ? 24 : W / 2 + 12;
        return room().doubles ? px + pw * (s % 2 == 0 ? 0.28f : 0.72f) : px + pw / 2;
    }

    Step step_ = ST_WHO;
    bool preview_ = false;
    online::RoomInfo fake_;
    ui::ListMenu menu_;
    MiiSelect miis_;
    char code_[5] = "";
    online::Error error_ = online::ERR_NONE;
    float t_ = 0, errorT_ = 0;
    float hop_[4] = {0, 0, 0, 0};
};

void OnlineScene::draw() {
    const float W = gfx::screenW();
    gfx::begin2D();
    ui::background(t_);
    char buf[8];
    switch (step_) {
        case ST_WHO:
            ui::header(txt::ONLINE, ui::ICON_PLAYERS);
            font::draw(txt::ONLINE_WHO, W / 2, 104, font::fit(txt::ONLINE_WHO, 34, W - 60), UI_TEXT, UI_WHITE, ALIGN_CENTER);
            for (int i = 0; i < 3; i++) {
                snprintf(buf, sizeof(buf), "%d", i + 1);
                const float x = W / 2 + (i - 1) * 178;
                ui::menuButton(menu_, i, x, 248, 160, 134, buf);
                for (int k = 0; k <= i; k++) ui::drawIcon(ui::ICON_PLAYERS, x + (k - i * 0.5f) * 24.0f, 344, 22, WII_P_COLORS[k]);
            }
            ui::hints(txt::SELECT, txt::BACK);
            break;
        case ST_MIIS:
            miis_.draw(s_cfg);
            ui::header(txt::CHOOSE_PELOTARI, ui::ICON_PLAYERS);
            ui::hints(txt::SELECT, txt::BACK, txt::TXAPELA);
            break;
        case ST_CONNECTING: drawBusy(txt::ONLINE_CONNECTING); break;
        case ST_MENU: drawMenu(); break;
        case ST_CODE: drawCode(); break;
        case ST_QUEUE: drawBusy(txt::ONLINE_SEARCHING); break;
        case ST_ROOM: drawRoom(); break;
    }
    if (errorT_ > 0) {
        gfx::begin2D();
        const char* e = txt::ONLINE_ERRORS[clampv((int)error_, 0, 8)];
        const float a = fminf(1.0f, errorT_ * 3), w = fminf(font::width(e, 22) + 48, W - 30);
        gfx::roundRect(W / 2 - w / 2, 66, w, 38, 19, withAlpha(UI_RED, a));
        font::plain(e, W / 2, 73, font::fit(e, 22, w - 30), withAlpha(UI_WHITE, a), ALIGN_CENTER);
    }
}

void OnlineScene::drawMenu() {
    const float W = gfx::screenW(), w = fminf(520.0f, W - 80);
    ui::header(txt::ONLINE, ui::ICON_PLAYERS);
    ui::menuCard(menu_, 0, W / 2, 156, w, 88, txt::ONLINE_CREATE, txt::ONLINE_CREATE_SUB, UI_BLUE, ui::ICON_HOME);
    ui::menuCard(menu_, 1, W / 2, 256, w, 88, txt::ONLINE_JOIN, txt::ONLINE_JOIN_SUB, UI_TEAL, ui::ICON_PLAYERS);
    ui::menuCard(menu_, 2, W / 2, 356, w, 88, txt::ONLINE_FIND, txt::ONLINE_FIND_SUB, UI_ORANGE, ui::ICON_PALA);
    ui::hints(txt::SELECT, txt::BACK);
}

void OnlineScene::drawCode() {
    const float W = gfx::screenW();
    ui::header(txt::ONLINE_JOIN, ui::ICON_PLAYERS);
    font::plain(txt::ONLINE_TYPE_CODE, W / 2, 78, 24, UI_TEXT, ALIGN_CENTER);
    const int len = strlen(code_);
    for (int i = 0; i < 4; i++) {
        const float x = W / 2 + (i - 1.5f) * 66;
        gfx::roundRect(x - 28, 110, 56, 62, 12, i == len ? UI_CYAN : rgba(0x9C, 0xB4, 0xCA));
        gfx::roundRect(x - 25, 113, 50, 56, 10, UI_WHITE);
        const char d[2] = {i < len ? code_[i] : '\0', 0};
        if (d[0]) font::draw(d, x, 120, 40, UI_BLUE_DARK, UI_WHITE, ALIGN_CENTER);
    }
    for (int i = 0; i < KEYS; i++) {
        char d[8];
        if (i == 9) strcpy(d, "<");
        else if (i == 11) strcpy(d, "OK");
        else snprintf(d, sizeof(d), "%d", i == 10 ? 0 : i + 1);
        ui::menuButton(menu_, i, W / 2 + (i % 3 - 1) * 112, 210 + (i / 3) * 54, 102, 46, d);
    }
    ui::hints(txt::SELECT, txt::BACK);
}

void OnlineScene::drawBusy(const char* text) {
    const float W = gfx::screenW();
    ui::header(txt::ONLINE, ui::ICON_PLAYERS);
    ui::panel(W / 2 - 210, 160, 420, 150);
    font::draw(text, W / 2, 186, 30, UI_BLUE_DARK, UI_WHITE, ALIGN_CENTER);
    for (int i = 0; i < 8; i++) {
        const float a = i * PI / 4, k = fmodf(t_ * 1.2f - i / 8.0f + 1, 1.0f);
        gfx::circle(W / 2 + cosf(a) * 22, 264 + sinf(a) * 22, 5, withAlpha(UI_BLUE, 1 - 0.8f * k), 12);
    }
    ui::hints(nullptr, txt::BACK);
}

void OnlineScene::drawRoom() {
    const float W = gfx::screenW(), pw = W / 2 - 36;
    const online::RoomInfo& r = room();
    char buf[96];
    ui::header(txt::ONLINE_ROOM, ui::ICON_POSITION);
    if (!preview_ && online::pingMs() >= 0) {
        snprintf(buf, sizeof(buf), txt::ONLINE_PING, online::pingMs());
        font::plain(buf, W - 30, 20, 20, UI_WHITE, ALIGN_RIGHT);
    }
    // El código, grande: se lee por teléfono
    if (r.code) {
        snprintf(buf, sizeof(buf), "%d", r.code);
        const float tw = font::width(txt::ONLINE_GIVE_CODE, 20), cw = font::width(buf, 36), w = tw + cw + 56;
        gfx::roundRect(W / 2 - w / 2, 66, w, 44, 22, rgba(255, 255, 255, 225));
        font::plain(txt::ONLINE_GIVE_CODE, W / 2 - w / 2 + 20, 77, 20, UI_TEXT);
        font::draw(buf, W / 2 + w / 2 - 20, 68, 36, UI_BLUE_DARK, UI_WHITE, ALIGN_RIGHT);
    } else {
        font::plain(r.doubles ? txt::DOUBLES : txt::SINGLES, W / 2, 76, 24, UI_TEXT, ALIGN_CENTER);
    }
    for (int team = 0; team < 2; team++) {
        const float px = team == 0 ? 24 : W / 2 + 12;
        gfx::roundRect(px - 2.5f, PANEL_Y - 2.5f, pw + 5, PANEL_H + 5, 23, withAlpha(TEAM_COLORS[team], 0.78f));
        gfx::roundRectGrad(px, PANEL_Y, pw, PANEL_H, 20, UI_PEARL_TOP, rgba(0xDE, 0xEE, 0xFA, 240));
        snprintf(buf, sizeof(buf), txt::TEAM_N, team + 1);
        const float bw = font::width(buf, 20) + 32;
        gfx::roundRect(px + 16, PANEL_Y - 14, bw, 28, 14, UI_WHITE);
        gfx::roundRect(px + 18, PANEL_Y - 12, bw - 4, 24, 12, TEAM_COLORS[team]);
        font::plain(buf, px + 16 + bw / 2, PANEL_Y - 11, 19, UI_WHITE, ALIGN_CENTER);
    }
    gfx::circle(W / 2, PANEL_Y + PANEL_H * 0.5f, 20, UI_WHITE, 22);
    gfx::circle(W / 2, PANEL_Y + PANEL_H * 0.5f, 17, UI_SKY_L, 22);
    font::draw("VS", W / 2, PANEL_Y + PANEL_H * 0.5f - 11, 18, UI_WHITE, UI_BLUE_DARK, ALIGN_CENTER);

    const int slots = r.doubles ? 4 : 2;
    const online::Person* who[4] = {nullptr, nullptr, nullptr, nullptr};
    for (int i = 0; i < r.n; i++)
        if (r.who[i].slot < slots) who[r.who[i].slot] = &r.who[i];
    for (int s = 0; s < slots; s++) {
        gfx::roundRect(slotX(s) - 42, FEET_Y - 5, 84, 12, 6, rgba(0x16, 0x38, 0x58, 52));
        if (r.doubles) font::plain(s % 2 == 0 ? txt::FRONT : txt::BACK_ROW, slotX(s), FEET_Y + 39, 15, UI_TEXT_LIGHT, ALIGN_CENTER);
    }
    Camera cam;
    cam.eye = Vec3(0, 0.9f, CAM_DIST);
    cam.target = Vec3(0, 0.9f, 0);
    cam.fov = CAM_FOV;
    gfx::begin3D(cam);
    const float unit = tanf(CAM_FOV * 0.5f * DEG) * CAM_DIST / (gfx::SCREEN_H / 2);
    Profile prof[4];
    for (int s = 0; s < slots; s++) {
        if (!who[s] && !r.doubles) continue;  // banaka: el rival aún no ha llegado. Binaka: los libres, la CPU
        prof[s] = who[s] ? who[s]->prof : online::cpuProfile(s);
        const float hop = sinf(hop_[s] * PI) * 0.28f, sway = sinf(t_ * 1.6f + s) * 0.02f;
        CharacterPose p;
        p.pos = Vec3((slotX(s) - W / 2) * unit, 0.9f - (FEET_Y - gfx::SCREEN_H / 2) * unit + hop, 0);
        p.yaw = sinf(t_ * 0.9f + s) * 0.24f;
        p.blink = fmodf(t_ + s * 0.9f, 3.5f) < 0.12f;
        const Xf root = Xf().translate(p.pos).rotateY(p.yaw);
        p.handL = root.apply(Vec3(-0.21f, 0.47f + sway, 0.05f));
        p.handR = root.apply(Vec3(0.21f, 0.47f - sway, 0.05f));
        drawCharacter(*characterCache(Appearance::from(prof[s])), p);
    }
    gfx::begin2D();
    for (int s = 0; s < slots; s++) {
        const float x = slotX(s);
        if (!who[s] && !r.doubles) {
            font::draw("?", x, 196, 70, rgba(0x9C, 0xB4, 0xCA), UI_WHITE, ALIGN_CENTER);
            continue;
        }
        const bool mine = who[s] && who[s]->cid == r.me;
        const float tw = fmaxf(font::width(prof[s].name, 19) + 42, 108.0f);
        ui::glassPill(x - tw / 2, FEET_Y + 9, tw, 28, 14, mine ? 1.0f : 0.0f);
        ui::colorDot(x - tw / 2 + 15, FEET_Y + 23, 6.5f, WII_P_COLORS[s]);  // el color que llevará en el partido
        font::plain(prof[s].name, x + 7, FEET_Y + 12, 19, UI_TEXT, ALIGN_CENTER);
        if (!who[s]) {
            gfx::roundRect(x + tw / 2 - 24, FEET_Y - 2, 44, 22, 11, UI_GOLD);
            font::plain(txt::CPU, x + tw / 2 - 2, FEET_Y, 15, rgba(0x60, 0x30, 0x10), ALIGN_CENTER);
        }
    }

    const float mid = W / 2 + 64;
    if (r.amHost() && canStart()) {
        snprintf(buf, sizeof(buf), r.doubles ? txt::ONLINE_ROOM_KEYS_HOST : txt::ONLINE_ROOM_KEYS_HOST1, txt::LEVELS[clampv(r.level, 0, 2)]);
        help(buf);
        const float bw = fminf(164.0f, (W - 220) / 3.0f - 10);
        for (int i = 0; i < 3; i++) {
            snprintf(buf, sizeof(buf), txt::POINTS_N, palaPoints(i + 1));
            ui::menuButton(menu_, i, mid + (i - 1) * (bw + 12), 426, bw, 56, buf, txt::GO);
        }
    } else {
        help(txt::ONLINE_ROOM_KEYS);
        const char* host = "";
        for (int i = r.n - 1; i >= 0; i--)
            if (r.who[i].cid == r.host) host = r.who[i].prof.name;
        if (canStart()) snprintf(buf, sizeof(buf), txt::ONLINE_HOST_WAIT, host);
        else snprintf(buf, sizeof(buf), "%s", txt::ONLINE_NEED_TWO);
        const float w = font::width(buf, 24) + 50;
        gfx::roundRect(mid - w / 2, 406, w, 42, 21, rgba(255, 255, 255, 215));
        font::plain(buf, mid, 414, 24, UI_TEXT, ALIGN_CENTER);
    }
    ui::hints(nullptr, txt::BACK);
}

}  // namespace

Scene* makeOnlineScene() { return new OnlineScene(); }
Scene* makeOnlinePreview() { return new OnlineScene(true); }
