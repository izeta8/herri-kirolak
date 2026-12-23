#include "scenes/miiselect.h"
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

namespace {

const float CELL_W = 78, CELL_H = 88, GRID_Y = 122;  // hueco de cada Mii (con su separación)
const float PAD = 4;                                 // separación entre huecos
const float CAM_FOV = 21, CAM_DIST = 12;             // cámara de las cabezas: lejos y estrecha, casi sin perspectiva
const float HEAD_SCALE = 1.1f, CHIN = 16;            // tamaño de la cabeza y altura de la barbilla sobre el borde
const int HEADS_PER_FRAME = 2;                       // las cabezas se montan poco a poco para no dar tirones
const float PREVIEW_DELAY = 0.12f;                   // s quieto en un Mii antes de montarlo en grande

float gridX() { return gfx::widescreen() ? 62 : 48; }
float previewX() { return gfx::widescreen() ? 704 : 512; }
const float CPU_W = 104, CPU_H = 36, TOP_Y = 72;

bool inRect(float x, float y, float rx, float ry, float rw, float rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

}  // namespace

MiiSelect::~MiiSelect() { releaseHeads(); }

void MiiSelect::releaseHeads() {
    for (MiiHead& h : heads_) h.release();
    headPage_ = -1;
    built_ = 0;
}

int MiiSelect::cols() const { return gfx::widescreen() ? 6 : 4; }

Profile MiiSelect::profileFor(int player, int index) const {
    if (!console_) return save::data().profiles[index];
    Profile p = save::data().profiles[player];
    p.used = 1;
    setProfileMii(p, index);
    return p;
}

int MiiSelect::takenBy(int index) const {
    // Con menos Miis que jugadores no queda otra que repetir
    if (count_ <= player_) return -1;
    for (int k = 0; k < player_; k++)
        if (slots_[k] == index) return k;
    return -1;
}

int MiiSelect::freeItem(int from, int player) const {
    for (int n = 0; n < count_; n++) {
        const int i = (from + n) % count_;
        bool taken = false;
        for (int k = 0; k < player; k++) taken = taken || slots_[k] == i;
        if (!taken) return i;
    }
    return from % count_;
}

void MiiSelect::start(MatchConfig& cfg, int player) {
    console_ = mii::userCount() > 0;
    count_ = mii::userCount();
    if (!console_)
        while (count_ < MAX_PROFILES && save::data().profiles[count_].used) count_++;
    if (count_ < 1) count_ = 1;
    // Se propone lo que eligió cada uno la última vez
    for (int k = 0; k < MAX_PLAYERS; k++) {
        const int last = console_ ? (int)save::data().profiles[k].mii - 1 : cfg.profile[k];
        slots_[k] = last >= 0 && last < count_ ? last : k % count_;
    }
    enter(cfg, player);
}

void MiiSelect::enter(const MatchConfig& cfg, int player) {
    (void)cfg;
    player_ = player;
    sel_ = shown_ = freeItem(slots_[player], player);
    waveT_ = 1.2f;
    hover_ = -1;
}

void MiiSelect::select(int index) {
    if (index == sel_) return;
    sel_ = index;
    restT_ = 0;
    audio::play(SFX_MOVE, 0.6f);
}

void MiiSelect::flip(int dir) {
    if (pages() < 2) return;
    const int cell = sel_ % perPage(), p = (page() + dir + pages()) % pages();
    arrowT_[dir > 0] = 1;
    select(clampv(p * perPage() + cell, 0, count_ - 1));
}

int MiiSelect::cellAt(float x, float y) const {
    const int c = (int)floorf((x - gridX()) / CELL_W), r = (int)floorf((y - GRID_Y) / CELL_H);
    if (c < 0 || c >= cols() || r < 0 || r >= ROWS) return -1;
    const int i = page() * perPage() + r * cols() + c;
    return i < count_ ? i : -1;
}

// Los que faltan (la CPU) reciben Miis que no haya elegido nadie
void MiiSelect::finish(MatchConfig& cfg) {
    for (int k = 0; k < MAX_PLAYERS; k++) {
        if (k >= cfg.numPlayers) slots_[k] = freeItem(slots_[k], k);
        if (console_) save::data().profiles[k] = profileFor(k, slots_[k]);
        cfg.profile[k] = console_ ? k : slots_[k];
    }
    save::write();
}

MiiSelect::Result MiiSelect::update(MatchConfig& cfg, float dt) {
    t_ += dt;
    restT_ += dt;
    waveT_ = fmaxf(0.0f, waveT_ - dt);
    for (float& a : arrowT_) a = fmaxf(0.0f, a - dt * 4.0f);
    ui::usePointer();

    // Manda el mando de quien elige; si es la CPU o su mando no está, vale cualquiera
    const input::Pad& own = input::pad(player_);
    const bool any = cfg.bot[player_] || !own.connected;
    const u32 all = input::allDown();
    u32 down = any ? all : own.down;
    const bool ptr = any ? ui::pointer().valid : own.irValid;
    const float px = any ? ui::pointer().x : own.irX, py = any ? ui::pointer().y : own.irY;

    const bool canBot = !cfg.training && player_ > 0;
    const float gw = cols() * CELL_W, gx = gridX(), arrowY = GRID_Y + ROWS * CELL_H / 2;
    if ((all & WPAD_BUTTON_B) || ui::backClicked(down)) {
        if (all & WPAD_BUTTON_B) audio::play(SFX_BACK, 0.7f);
        if (player_ == 0) return BACK;
        enter(cfg, player_ - 1);
        return NONE;
    }
    bool toggleBot = (all & WPAD_BUTTON_MINUS) != 0;
    if (ptr) {
        const int h = cellAt(px, py);
        if (h != hover_ && h >= 0 && h != sel_) {
            sel_ = h;
            restT_ = 0;
            ui::hoverFeedback();
        }
        hover_ = h;
        if ((down & WPAD_BUTTON_A) && h < 0) {
            // A sobre las flechas de página o el botón de la CPU; en cualquier otro sitio, elige el Mii marcado
            const int dir = inRect(px, py, gx - 56, arrowY - 30, 56, 60) ? -1 : inRect(px, py, gx + gw, arrowY - 30, 56, 60) ? 1 : 0;
            const bool onCpu = canBot && inRect(px, py, gx + gw - CPU_W - PAD, TOP_Y, CPU_W, CPU_H);
            if (dir && pages() > 1) flip(dir);
            else if (onCpu) toggleBot = true;
            if ((dir && pages() > 1) || onCpu) down &= ~WPAD_BUTTON_A;
        }
    } else {
        hover_ = -1;
    }
    if (toggleBot && canBot) {
        cfg.bot[player_] = !cfg.bot[player_];
        audio::play(SFX_MOVE, 0.6f);
        return NONE;
    }
    if (down & WPAD_BUTTON_PLUS) {
        u8& tx = save::data().profiles[console_ ? player_ : sel_].txapela;
        tx = !tx;
        waveT_ = 0.6f;
        audio::play(SFX_MOVE, 0.6f);
    }

    // Cruceta: por la cuadrícula; al salirse por un lado se pasa de página
    const int C = cols(), base = page() * perPage(), cell = sel_ - base, inPage = clampv(count_ - base, 1, perPage());
    if (down & WPAD_BUTTON_LEFT) {
        if (cell % C > 0) select(sel_ - 1);
        else if (pages() > 1) {
            const int p = (page() + pages() - 1) % pages();
            arrowT_[0] = 1;
            select(clampv(p * perPage() + cell + C - 1, 0, count_ - 1));
        } else select(base + clampv(cell + C - 1, 0, inPage - 1));
    } else if (down & WPAD_BUTTON_RIGHT) {
        if (cell % C < C - 1 && cell + 1 < inPage) select(sel_ + 1);
        else if (pages() > 1) {
            const int p = (page() + 1) % pages();
            arrowT_[1] = 1;
            select(clampv(p * perPage() + cell / C * C, 0, count_ - 1));
        } else select(base + cell / C * C);
    } else if (down & WPAD_BUTTON_DOWN) {
        select(base + (cell + C < inPage ? cell + C : cell / C < (inPage - 1) / C ? inPage - 1 : cell % C));
    } else if (down & WPAD_BUTTON_UP) {
        const int last = (inPage - 1) / C * C + cell % C;
        select(base + (cell >= C ? cell - C : last < inPage ? last : inPage - 1));
    }

    if (sel_ != shown_ && restT_ > PREVIEW_DELAY) {
        shown_ = sel_;
        waveT_ = 0.9f;
    }

    if (down & WPAD_BUTTON_A) {
        if (takenBy(sel_) >= 0) {
            audio::play(SFX_BAD, 0.5f);
            return NONE;
        }
        audio::play(SFX_OK, 0.8f);
        slots_[player_] = sel_;
        if (player_ + 1 < cfg.numPlayers) {
            enter(cfg, player_ + 1);
        } else {
            finish(cfg);
            return DONE;
        }
    }
    return NONE;
}

void MiiSelect::draw(const MatchConfig& cfg) {
    const float W = gfx::screenW(), gx = gridX(), gw = cols() * CELL_W, cx = previewX();
    const Color pc = WII_P_COLORS[player_ % 4];
    const int base = page() * perPage(), inPage = clampv(count_ - base, 0, perPage());
    char buf[64];

    // Cabezas de esta página, montadas de dos en dos
    if (headPage_ != page()) {
        releaseHeads();
        headPage_ = page();
        for (int i = 0; i < MAX_CELLS; i++) pop_[i] = 0;
    }
    if (console_ && mii::available())
        for (int n = 0; n < HEADS_PER_FRAME && built_ < inPage; n++, built_++)
            heads_[built_].build(mii::user(base + built_), 128);

    // Huecos
    for (int i = 0; i < inPage; i++) {
        const float x = gx + (i % cols()) * CELL_W + PAD, y = GRID_Y + (i / cols()) * CELL_H + PAD;
        const float w = CELL_W - 2 * PAD, h = CELL_H - 2 * PAD;
        const bool on = base + i == sel_;
        anim_[i] = approach(anim_[i], on ? 1.0f : 0.0f, 16.0f, 1.0f / 60.0f);
        gfx::roundRect(x + 1, y + 4, w, h, 16, rgba(0x06, 0x28, 0x52, 40));
        if (anim_[i] > 0.02f) {
            const float g = 5 * anim_[i];
            gfx::roundRect(x - g, y - g, w + 2 * g, h + 2 * g, 16 + g, withAlpha(pc, anim_[i]));
        }
        gfx::roundRect(x - 2, y - 2, w + 4, h + 4, 17, UI_WHITE);
        gfx::roundRectGrad(x, y, w, h, 15, UI_PEARL_TOP, rgba(0xBC, 0xE2, 0xF8));
    }

    // Cabezas en 3D
    Camera cam;
    cam.eye = Vec3(0, 0, CAM_DIST);
    cam.target = Vec3(0, 0, 0);
    cam.fov = CAM_FOV;
    gfx::begin3D(cam);
    const float unit = tanf(CAM_FOV * 0.5f * DEG) * CAM_DIST / (gfx::SCREEN_H / 2);
    for (int i = 0; i < inPage; i++) {
        const float x = gx + (i % cols() + 0.5f) * CELL_W, y = GRID_Y + (i / cols() + 1) * CELL_H - PAD - CHIN;
        const bool blink = fmodf(t_ + i * 0.77f, 3.8f) < 0.12f;
        Xf xf = Xf().translate(Vec3((x - W / 2) * unit, (gfx::SCREEN_H / 2 - y) * unit, 0)).rotateY(sinf(t_ * 2.2f) * 0.3f * anim_[i]);
        if (console_ && mii::available()) {
            if (!heads_[i].ready()) continue;
            pop_[i] = fminf(1.0f, pop_[i] + 1.0f / 12.0f);
            heads_[i].draw(xf * Xf().scale(HEAD_SCALE * easeOutBack(pop_[i]) * (1 + 0.08f * anim_[i])), blink);
        } else {
            CharacterModel* m = characterCache(Appearance::from(profileFor(player_, base + i)));
            xf = xf * Xf().scale(HEAD_SCALE * (1 + 0.08f * anim_[i]));
            if (m->mii) m->mii->draw(xf, blink);
            else gfx::drawMesh(blink ? m->headBlink : m->head, xf);
        }
    }

    // El que se está mirando, en grande
    const Profile prof = profileFor(player_, shown_);
    drawCharacterPreview(Appearance::from(prof), (cx - W / 2) / 194.0f, sinf(t_ * 0.8f) * 0.3f, t_, waveT_ > 0 ? 1.0f : 0.0f);
    gfx::begin2D();

    // Ya cogidos: velados y con el número de quien lo tiene
    for (int i = 0; i < inPage; i++) {
        const int who = takenBy(base + i);
        if (who < 0) continue;
        const float x = gx + (i % cols()) * CELL_W + PAD, y = GRID_Y + (i / cols()) * CELL_H + PAD;
        const float w = CELL_W - 2 * PAD, h = CELL_H - 2 * PAD;
        gfx::roundRect(x, y, w, h, 15, rgba(0xE6, 0xEE, 0xF6, 170));
        const Color c = WII_P_COLORS[who % 4];
        gfx::circle(x + w - 12, y + 12, 15, UI_WHITE, 20);
        gfx::circle(x + w - 12, y + 12, 12.5f, c, 20);
        snprintf(buf, sizeof(buf), "%d", who + 1);
        font::draw(buf, x + w - 12, y + 1, 20, UI_WHITE, shade(c, 0.55f), ALIGN_CENTER);
    }

    // De quién es el turno
    snprintf(buf, sizeof(buf), txt::PLAYER_N, player_ + 1);
    const float tw = font::width(buf, 24) + 78;
    ui::glassPill(gx + PAD, TOP_Y, tw, CPU_H, 18, 0);
    ui::remoteLeds(gx + PAD + 32, TOP_Y + CPU_H / 2, player_, true);
    font::draw(buf, gx + PAD + 62, TOP_Y + 5, 24, pc, UI_WHITE);
    if (!cfg.training && player_ > 0) {
        const float bx = gx + gw - CPU_W - PAD;
        const bool on = cfg.bot[player_];
        ui::glassPill(bx, TOP_Y, CPU_W, CPU_H, 18, ui::pointerOver(bx, TOP_Y, CPU_W, CPU_H) ? 1.0f : on ? 0.5f : 0.0f);
        ui::buttonIcon(bx + 22, TOP_Y + CPU_H / 2, "-", 12, rgba(0x76, 0x82, 0x90));
        font::plain(txt::CPU, bx + 44, TOP_Y + 6, 22, on ? UI_BLUE_DARK : UI_TEXT_LIGHT);
    }

    // Páginas
    if (pages() > 1) {
        const float ay = GRID_Y + ROWS * CELL_H / 2;
        ui::circleArrow(gx - 26 - 4 * arrowT_[0], ay, 20, false, ui::pointerOver(gx - 56, ay - 30, 56, 60) ? 1.0f : arrowT_[0]);
        ui::circleArrow(gx + gw + 26 + 4 * arrowT_[1], ay, 20, true, ui::pointerOver(gx + gw, ay - 30, 56, 60) ? 1.0f : arrowT_[1]);
        for (int p = 0; p < pages(); p++)
            gfx::circle(gx + gw / 2 + (p - (pages() - 1) * 0.5f) * 18, GRID_Y + ROWS * CELL_H + 12, p == page() ? 6 : 4,
                        p == page() ? UI_BLUE : rgba(0x7A, 0x9A, 0xB8), 14);
    }

    // Nombre, y aviso si a quien elige le falta el mando
    const float nw = fmaxf(font::width(prof.name, 28) + 62, 150.0f);
    ui::glassPill(cx - nw / 2, TOP_Y, nw, 40, 20, 0.3f);
    ui::colorDot(cx - nw / 2 + 22, TOP_Y + 20, 9, FAV_COLORS[prof.color % NUM_COLORS]);
    font::plain(prof.name, cx + 10, TOP_Y + 4, 28, UI_TEXT, ALIGN_CENTER);
    if (!cfg.bot[player_]) {
        const input::Pad& pad = input::pad(player_);
        const char* warn = nullptr;
        snprintf(buf, sizeof(buf), txt::CONNECT_REMOTE, player_ + 1);
        if (!pad.connected) warn = buf;
        else if (sport(cfg.sport).nunchuk && !pad.nunchuk) warn = txt::CONNECT_NUNCHUK;
        if (warn) {
            const float ww = font::width(warn, 18) + 28;
            const float wx = fminf(cx - ww / 2, W - ww - 10);
            gfx::roundRect(wx, 392, ww, 28, 14, rgba(255, 255, 255, 235));
            font::plain(warn, wx + 14, 395, 18, UI_RED);
        }
    }
}
