#include "engine/ui.h"
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "game/palette.h"
#include "game/text.h"
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include "hand_bin.h"
#include <wiiuse/wpad.h>

namespace ui {

// Nube esponjosa de dibujo (centro de la base, escala)
static void cloud2D(float cx, float cy, float s, Color c) {
    gfx::circle(cx, cy - 14 * s, 30 * s, c, 24);
    gfx::circle(cx + 34 * s, cy - 4 * s, 24 * s, c, 24);
    gfx::circle(cx - 34 * s, cy - 2 * s, 22 * s, c, 24);
    gfx::circle(cx + 12 * s, cy - 30 * s, 22 * s, c, 24);
    gfx::roundRect(cx - 56 * s, cy - 6 * s, 112 * s, 24 * s, 12 * s, c);
}

static void (*s_background)(float) = nullptr;

void setBackground(void (*draw)(float t)) { s_background = draw; }

void background(float t) {
    float w = gfx::screenW();
    if (s_background) {
        // Fondo del juego (el escenario en 3D) con un velo claro para que destaquen los paneles
        s_background(t);
        gfx::begin2D();
        gfx::clearDepth();
        gfx::rectGrad(0, 0, w, 480, rgba(255, 255, 255, 40), rgba(255, 255, 255, 90));
        return;
    }
    // Sin escenario: cielo con nubes
    gfx::rectGrad(0, 0, w, 480, rgba(0x2C, 0x84, 0xE0), rgba(0xC8, 0xE2, 0xF2));
    for (int i = 0; i < 6; i++) {
        float s = 0.7f + (i % 3) * 0.3f;
        float cx = fmodf(i * 211.0f + t * (5 + (i % 3) * 3), w + 320) - 160;
        float cy = 70 + (i * 67) % 300;
        cloud2D(cx, cy, s, rgba(255, 255, 255, 235));
    }
}

static float s_time = 0;  // reloj de la interfaz (halos que respiran, ondas del puntero)

// Pieza de cristal de Herri Kirolak: sombra suave en dos capas, borde blanco grueso, relleno claro en degradado y un
// brillo en la mitad de arriba. `glow` 0..1 = elegida: el borde se vuelve turquesa y un halo respira alrededor.
// `flash` 0..1 = recién pulsada (destello blanco).
static void glassEx(float x, float y, float w, float h, float r, float glow, float flash) {
    gfx::roundRect(x + 1, y + 7, w, h, r, rgba(0x06, 0x30, 0x60, 22));
    gfx::roundRect(x + 1, y + 3, w, h, r, rgba(0x06, 0x30, 0x60, 34));
    if (glow > 0.01f) {
        float breath = 0.75f + 0.25f * sinf(s_time * 4.5f);
        float g = 6 + 3 * breath;
        gfx::roundRect(x - g - 3, y - g - 3, w + 2 * g + 6, h + 2 * g + 6, r + g + 3, withAlpha(UI_TEAL_GLOW, 0.18f * glow * breath));
        gfx::roundRect(x - g, y - g, w + 2 * g, h + 2 * g, r + g, withAlpha(UI_TEAL_GLOW, 0.42f * glow * breath));
    }
    gfx::roundRect(x, y, w, h, r, mixColor(rgba(255, 255, 255, 240), UI_TEAL_GLOW, glow));
    float bt = 3 + 1.5f * glow;
    float ir = fmaxf(r - bt, 2.0f);
    gfx::roundRectGrad(x + bt, y + bt, w - 2 * bt, h - 2 * bt, ir, mixColor(UI_GLASS_TOP, rgba(0xFF, 0xFF, 0xFF, 0xF0), glow),
                       mixColor(UI_GLASS_BOTTOM, rgba(0xB0, 0xEC, 0xFF, 0xE8), glow));
    // brillo: media pastilla blanca arriba
    float gh = (h - 2 * bt) * 0.46f;
    if (gh > 6) gfx::roundRectGrad(x + bt + 3, y + bt + 2, w - 2 * bt - 6, gh, fminf(ir, gh / 2), rgba(255, 255, 255, 150),
                                   rgba(255, 255, 255, 20));
    if (flash > 0.01f) gfx::roundRect(x, y, w, h, r, withAlpha(UI_WHITE, 0.7f * flash));
}
static void glass(float x, float y, float w, float h, float r, float glow) { glassEx(x, y, w, h, r, glow, 0); }

void header(const char* title) {
    // Pestaña arriba a la izquierda con una gota de color que la marca
    float w = font::width(title, 32) + 70;
    glass(-24, 16, w + 24, 56, 18, 0);
    gfx::circle(26, 44, 9, UI_WHITE, 18);
    gfx::circle(26, 44, 6.5f, UI_TEAL_GLOW, 16);
    gfx::circle(24, 42, 2.2f, rgba(255, 255, 255, 200), 8);
    font::draw(title, 44, 24, 32, UI_TEAL, UI_WHITE);
}

void panel(float x, float y, float w, float h, Color c) {
    (void)c;
    glass(x, y, w, h, 18, 0);
}

void row(float x, float y, float w, float h, float anim) { glass(x, y, w, h, h / 2, anim); }

// Botón con entrada (`appear` 0..1: crece con rebote desde un poco más pequeño) y pulsación (`press` 1 → 0: se hunde
// y destella)
static void buttonEx(float cx, float cy, float w, float h, const char* label, float anim, bool enabled, const char* sub,
                     float appear, float press) {
    if (appear <= 0.001f) return;
    float pop = 0.72f + 0.28f * easeOutBack(clampv(appear, 0.0f, 1.0f));
    float s = (1.0f + 0.06f * easeOutBack(anim)) * pop * (1.0f - 0.07f * sinf(PI * clampv(press, 0.0f, 1.0f)));
    float bw = w * s, bh = h * s;
    float x = cx - bw / 2, y = cy - bh / 2 + 4 * press;
    glassEx(x, y, bw, bh, fminf(bh / 2, 18 * s), anim, press);
    Color tc = enabled ? UI_TEAL : UI_TEXT_LIGHT;
    float size = fminf(32.0f, bh * 0.44f);
    float ta = smooth01(appear * 1.6f);
    float ty = cy + 4 * press;
    if (sub) {
        font::draw(label, cx, ty - size * 0.98f, size, tc, UI_WHITE, ALIGN_CENTER, ta);
        font::plain(sub, cx, ty + size * 0.12f, size * 0.62f, UI_TEXT_LIGHT, ALIGN_CENTER, ta);
    } else {
        font::draw(label, cx, ty - size * 0.64f, size, tc, UI_WHITE, ALIGN_CENTER, ta);
    }
}

void button(float cx, float cy, float w, float h, const char* label, float anim, bool enabled, const char* sub,
            Color accent) {
    (void)accent;
    buttonEx(cx, cy, w, h, label, anim, enabled, sub, 1.0f, 0.0f);
}

void buttonIcon(float cx, float cy, const char* letter, float r, Color c) {
    gfx::circle(cx, cy + 2, r, rgba(0, 0, 0, 50), 24);
    gfx::circle(cx, cy, r, UI_WHITE, 24);
    gfx::circle(cx, cy, r - 2.5f, c, 24);
    gfx::circle(cx - r * 0.28f, cy - r * 0.32f, r * 0.38f, rgba(255, 255, 255, 70), 14);  // brillo
    float size = r * 1.35f;
    font::plain(letter, cx, cy - size * 0.62f, size, UI_WHITE, ALIGN_CENTER);
}

// Pastilla de cristal de la barra inferior (como "Back" / "Settings" en Resort); devuelve su ancho
static float hintPill(float right, const char* letter, const char* label, Color iconCol) {
    // Dentro de la zona segura de la tele (las teles recortan los bordes): 22 px por encima del borde de abajo
    float tw = font::width(label, 22);
    float pw = tw + 64, x = right - pw;
    glass(x, 418, pw, 40, 20, 0);
    buttonIcon(x + 24, 438, letter, 14, iconCol);
    font::plain(label, x + 44, 426, 22, UI_TEXT);
    return pw;
}

void hints(const char* aLabel, const char* bLabel, const char* plusLabel) {
    float x = gfx::screenW() - 30;
    if (bLabel) x -= hintPill(x, "B", bLabel, rgba(0x80, 0x88, 0x94)) + 12;
    if (aLabel) x -= hintPill(x, "A", aLabel, UI_BLUE) + 12;
    if (plusLabel) hintPill(x, "+", plusLabel, rgba(0x80, 0x88, 0x94));
}

void Confirm::ask(int what) {
    open = true;
    action = what;
    menu = ListMenu();
    menu.count = 2;
    menu.horizontal = true;
    menu.sel = 1;
}

int Confirm::update(float dt, unsigned down) {
    if (!open) return -1;
    int r = menu.update(dt, down);
    if (r == 0) {
        open = false;
        return 1;
    }
    if (r == 1 || r == -2) {
        open = false;
        return 0;
    }
    return -1;
}

void Confirm::draw(const char* question) {
    if (!open) return;
    float w = gfx::screenW();
    gfx::begin2D();
    fade(0.35f);
    float pw = 500, ph = 200, py = 240 - ph / 2;
    panel(w / 2 - pw / 2, py, pw, ph);
    float size = fminf(30.0f, 30.0f * (pw - 40) / fmaxf(1.0f, font::width(question, 30)));
    font::plain(question, w / 2, py + 34, size, UI_TEXT, ALIGN_CENTER);
    menuButton(menu, 0, w / 2 - 110, py + 130, 180, 64, txt::YES);
    menuButton(menu, 1, w / 2 + 110, py + 130, 180, 64, txt::NO);
}

void fade(float a, Color c) {
    if (a <= 0.001f) return;
    gfx::rect(0, 0, gfx::screenW(), 480, withAlpha(c, clampv(a, 0.0f, 1.0f)));
}

void colorDot(float cx, float cy, float r, Color c) {
    gfx::circle(cx, cy + 1.5f, r + 2, rgba(0, 0, 0, 50), 20);
    gfx::circle(cx, cy, r + 2, UI_WHITE, 20);
    gfx::circle(cx, cy, r, c, 20);
}

void battery(float x, float y, int bars) {
    Color c = bars >= 2 ? UI_GREEN : bars == 1 ? UI_GOLD : UI_RED;
    gfx::roundRect(x, y, 40, 18, 4, rgba(0x30, 0x40, 0x50));
    gfx::rect(x + 40, y + 5, 3, 8, rgba(0x30, 0x40, 0x50));
    gfx::roundRect(x + 2, y + 2, 36, 14, 3, UI_WHITE);
    for (int i = 0; i < 4; i++)
        if (i < bars || (bars == 0 && i == 0)) gfx::rect(x + 4 + i * 8.5f, y + 4, 7, 10, c);
}

void formatTime(unsigned ms, char* out, int size) {
    unsigned cs = ms / 10;
    unsigned s = cs / 100, c = cs % 100;
    if (s >= 60) snprintf(out, size, "%u:%02u.%02u", s / 60, s % 60, c);
    else snprintf(out, size, "%u.%02u", s, c);
}

// ------------------------------------------------------------------ puntero
static Pointer s_ptr;
static bool s_ptrWanted = false;
static float s_lastX[input::MAX_PADS], s_lastY[input::MAX_PADS];
// Mano dibujada: posición suavizada, cuánto "flota" sobre un botón, onda al pulsar A
static float s_handX[input::MAX_PADS], s_handY[input::MAX_PADS], s_handHover[input::MAX_PADS];
static float s_ripple[input::MAX_PADS], s_rippleX[input::MAX_PADS], s_rippleY[input::MAX_PADS];
static bool s_handSeen[input::MAX_PADS], s_hoverNow = false;
static const Color PTR_COLORS[input::MAX_PADS] = {rgba(0x2C, 0x9C, 0xE8), rgba(0xE8, 0x3A, 0x3A), rgba(0x3C, 0xB8, 0x48),
                                                  rgba(0xF0, 0xB0, 0x20)};

void updatePointer() {
    const float dt = 1.0f / 60.0f;
    s_time += dt;
    s_ptrWanted = false;
    for (int i = 0; i < input::MAX_PADS; i++) {
        const input::Pad& p = input::pad(i);
        if (!p.connected || !p.irValid) {
            s_handSeen[i] = false;
            continue;
        }
        if (!s_handSeen[i]) {
            s_handX[i] = p.irX;
            s_handY[i] = p.irY;
            s_handSeen[i] = true;
        }
        // suavizado ligero: quita el temblor del IR sin que se note retraso
        s_handX[i] = approach(s_handX[i], p.irX, 28.0f, dt);
        s_handY[i] = approach(s_handY[i], p.irY, 28.0f, dt);
        bool over = i == s_ptr.pad && s_hoverNow;
        s_handHover[i] = approach(s_handHover[i], over ? 1.0f : 0.0f, 14.0f, dt);
        if (p.down & WPAD_BUTTON_A) {
            s_ripple[i] = 1.0f;
            s_rippleX[i] = p.irX;
            s_rippleY[i] = p.irY;
        }
        s_ripple[i] = fmaxf(0.0f, s_ripple[i] - dt * 2.6f);
    }
    s_hoverNow = false;
    // Manda el último mando que se movió o pulsó algo con el puntero en la pantalla
    for (int i = 0; i < input::MAX_PADS; i++) {
        const input::Pad& p = input::pad(i);
        if (!p.connected || !p.irValid) continue;
        float d = fabsf(p.irX - s_lastX[i]) + fabsf(p.irY - s_lastY[i]);
        if (d > 3.0f || p.down) s_ptr.pad = i;
        s_lastX[i] = p.irX;
        s_lastY[i] = p.irY;
    }
    const input::Pad& a = input::pad(s_ptr.pad);
    s_ptr.valid = a.connected && a.irValid;
    if (!s_ptr.valid) {
        for (int i = 0; i < input::MAX_PADS && !s_ptr.valid; i++)
            if (input::pad(i).connected && input::pad(i).irValid) {
                s_ptr.pad = i;
                s_ptr.valid = true;
            }
    }
    if (s_ptr.valid) {
        s_ptr.x = input::pad(s_ptr.pad).irX;
        s_ptr.y = input::pad(s_ptr.pad).irY;
    }
}

const Pointer& pointer() { return s_ptr; }

bool pointerOver(float x, float y, float w, float h) {
    return s_ptr.valid && s_ptr.x >= x && s_ptr.x <= x + w && s_ptr.y >= y && s_ptr.y <= y + h;
}

void usePointer() { s_ptrWanted = true; }

void hoverFeedback() {
    audio::play(SFX_MOVE, 0.35f, 1.15f);
    input::rumble(s_ptr.pad, 0.025f);
}

// Mano del puntero (imagen del usuario, convertida por tools/gen_hand.py): guante blanco recto con el índice hacia arriba; la
// punta del dedo es el punto exacto. El número del jugador va en la palma, de su color. Sobre un botón crece un poco y
// se separa de su sombra (flota); con A pulsada se encoge.
static const float HAND_SIZE = 58.0f;                     // lado del cuadro de la textura en pantalla
static const float HAND_TIP_U = 0.408f, HAND_TIP_V = 0.02f;  // punta del índice (fracción de la textura)
static const float HAND_NUM_U = 0.579f, HAND_NUM_V = 0.684f;  // centro del número
static GXTexObj s_handTex;
static bool s_handTexOk = false;

static void handTexture() {
    if (s_handTexOk) return;
    void* tex = memalign(32, hand_bin_size);
    memcpy(tex, hand_bin, hand_bin_size);
    DCFlushRange(tex, hand_bin_size);
    GX_InitTexObj(&s_handTex, tex, 128, 128, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InitTexObjLOD(&s_handTex, GX_LINEAR, GX_LINEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
    s_handTexOk = true;
}

static void handEx(float x, float y, Color c, int num, float hover, float pressed) {
    handTexture();
    const float sz = HAND_SIZE * (1.0f + 0.1f * hover) * (1.0f - 0.08f * pressed);
    const float x0 = x - HAND_TIP_U * sz, y0 = y - HAND_TIP_V * sz;
    const float lift = 4 + 5 * hover;
    // color = textura (contorno negro + vértice blanco); la sombra: vértice negro translúcido
    gfx::beginTextured(&s_handTex, rgba(0, 0, 0), true);
    gfx::texQuad(x0 + lift * 0.6f, y0 + lift, sz, sz, 0, 0, 1, 1, rgba(0x06, 0x20, 0x40, 60));
    gfx::texQuad(x0, y0, sz, sz, 0, 0, 1, 1, UI_WHITE);
    gfx::endTextured();
    char n[2] = {(char)('1' + num), 0};
    font::draw(n, x0 + HAND_NUM_U * sz, y0 + HAND_NUM_V * sz - 0.19f * sz, 0.36f * sz, c, UI_WHITE, ALIGN_CENTER);
}
static void hand(float x, float y, Color c, int num) { handEx(x, y, c, num, 0, 0); }
void pointerHand(float x, float y, int pad) { hand(x, y, PTR_COLORS[pad % input::MAX_PADS], pad); }

void drawPointers() {
    if (!s_ptrWanted) return;
    gfx::begin2D();
    for (int i = input::MAX_PADS - 1; i >= 0; i--) {
        const input::Pad& p = input::pad(i);
        if (!p.connected || !p.irValid) continue;
        // onda al pulsar A: anillo del color del jugador que se abre desde la punta del dedo
        if (s_ripple[i] > 0.01f) {
            float k = 1.0f - s_ripple[i], r = 10 + 34 * easeOutCubic(k);
            gfx::ring(s_rippleX[i], s_rippleY[i], r, r + 4, withAlpha(PTR_COLORS[i], 0.8f * s_ripple[i]), 28);
            gfx::ring(s_rippleX[i], s_rippleY[i], r - 3, r, withAlpha(UI_WHITE, 0.7f * s_ripple[i]), 28);
        }
        bool held = (p.held & WPAD_BUTTON_A) != 0;
        handEx(s_handX[i], s_handY[i], PTR_COLORS[i], i, s_handHover[i], held ? 1.0f : 0.0f);
    }
}

void ListMenu::place(int i, float x, float y, float w, float h) {
    if (i < 0 || i >= 16) return;
    rx[i] = x;
    ry[i] = y;
    rw[i] = w;
    rh[i] = h;
    placed[i] = true;
}

int ListMenu::hovered() const {
    if (!s_ptr.valid) return -1;
    for (int i = 0; i < count && i < 16; i++)
        if (placed[i] && enabled[i] && pointerOver(rx[i], ry[i], rw[i], rh[i])) {
            s_hoverNow = true;  // la mano "flota" encima
            return i;
        }
    return -1;
}

void menuButton(ListMenu& m, int i, float cx, float cy, float w, float h, const char* label, const char* sub) {
    m.place(i, cx - w / 2, cy - h / 2, w, h);
    // entrada en cascada: cada botón un poco después del anterior
    float appear = clampv((m.age - 0.04f - 0.055f * i) / 0.32f, 0.0f, 1.0f);
    buttonEx(cx, cy, w, h, label, m.anim[i], m.enabled[i], sub, appear, i < 16 ? m.press[i] : 0);
}

int ListMenu::update(float dt, unsigned down) {
    usePointer();
    age += dt;
    for (int i = 0; i < 16; i++) press[i] = fmaxf(0.0f, press[i] - dt * 3.5f);
    // El puntero elige la opción que tiene debajo
    int hov = hovered();
    if (hov >= 0 && hov != sel) {
        sel = hov;
        hoverFeedback();
    }
    for (int i = 0; i < count && i < 16; i++) anim[i] = approach(anim[i], i == sel ? 1.0f : 0.0f, 14.0f, dt);
    unsigned prev = horizontal ? WPAD_BUTTON_LEFT : WPAD_BUTTON_UP;
    unsigned next = horizontal ? WPAD_BUTTON_RIGHT : WPAD_BUTTON_DOWN;
    // El Wii Remote se suele coger en horizontal en los menús: la cruceta queda girada
    unsigned prevAlt = horizontal ? WPAD_BUTTON_UP : WPAD_BUTTON_LEFT;
    unsigned nextAlt = horizontal ? WPAD_BUTTON_DOWN : WPAD_BUTTON_RIGHT;
    int dir = 0;
    if (down & (prev | prevAlt)) dir = -1;
    if (down & (next | nextAlt)) dir = 1;
    if (dir && count > 0) {
        int s = sel;
        for (int k = 0; k < count; k++) {
            s = (s + dir + count) % count;
            if (enabled[s]) break;
        }
        if (s != sel) {
            sel = s;
            audio::play(SFX_MOVE, 0.6f);
        }
    }
    if (down & WPAD_BUTTON_A) {
        if (enabled[sel]) {
            audio::play(SFX_OK, 0.7f);
            if (sel >= 0 && sel < 16) press[sel] = 1.0f;
            return sel;
        }
        audio::play(SFX_BAD, 0.4f);
    }
    if (down & WPAD_BUTTON_B) {
        audio::play(SFX_BACK, 0.7f);
        return -2;
    }
    return -1;
}

}  // namespace ui
