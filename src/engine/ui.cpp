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

static float s_time = 0;  // reloj de la interfaz (halos que respiran, ondas, destellos)

// Rectángulo del botón "Atzera" dibujado en hints() el último frame (clickable con puntero IR)
static bool s_backValid = false;
static float s_backX = 0, s_backY = 0, s_backW = 0, s_backH = 0;
static float s_backHover = 0;
static bool s_backWasHov = false;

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
        // Escenario 3D luminoso con un velo celeste-blanco muy suave estilo Wii Sports Resort / Wii Party
        s_background(t);
        gfx::begin2D();
        gfx::clearDepth();
        gfx::rectGrad(0, 0, w, 480, rgba(0xE8, 0xF6, 0xFF, 28), rgba(0xF0, 0xF9, 0xFF, 82));
        // Haces diagonales de luz muy sutiles deslizándose (toque Frutiger Aero / Wii Party)
        float sx = fmodf(t * 28.0f, w + 420.0f) - 210.0f;
        for (int k = 0; k < 2; k++) {
            float x0 = sx + k * 240.0f;
            Color beam = rgba(255, 255, 255, k == 0 ? 18 : 12);
            gfx::triangle(x0, 0, x0 + 90, 0, x0 - 150, 480, beam);
            gfx::triangle(x0 + 90, 0, x0 - 60, 480, x0 - 150, 480, beam);
        }
        return;
    }
    // Sin escenario: cielo Nintendo azul vivo con nubes
    gfx::rectGrad(0, 0, w, 260, rgba(0x1C, 0x86, 0xEC), rgba(0x6C, 0xC6, 0xFA));
    gfx::rectGrad(0, 260, w, 220, rgba(0x6C, 0xC6, 0xFA), rgba(0xD8, 0xF2, 0xFF));
    for (int i = 0; i < 6; i++) {
        float s = 0.7f + (i % 3) * 0.3f;
        float cx = fmodf(i * 211.0f + t * (5 + (i % 3) * 3), w + 320) - 160;
        float cy = 70 + (i * 67) % 300;
        cloud2D(cx, cy, s, rgba(255, 255, 255, 238));
    }
}

// Rayado fino horizontal característico del menú de Wii / Wii Party (muy sutil, dentro de un panel)
static void wiiStripes(float x, float y, float w, float h, u8 alpha = 26) {
    Color c = rgba(0x70, 0x9C, 0xC4, alpha);
    for (float sy = y + 4; sy < y + h - 4; sy += 5.0f)
        gfx::rect(x, sy, w, 1.5f, c);
}

// Cápsula/botón abombado estilo Nintendo Wii / Wii Sports / Wii Party:
// sombra doble suave, halo celeste que respira al elegir, borde plateado→cian, degradado perla en dos tramos
// (efecto curvatura 3D con rebote de luz abajo), reflejo especular superior y barrido brillante al seleccionarlo.
void glassPill(float x, float y, float w, float h, float r, float glow, float flash) {
    r = fminf(r, fminf(w, h) * 0.5f);
    // Sombra doble suave azulada
    gfx::roundRect(x + 1, y + 6, w, h, r, rgba(0x06, 0x28, 0x52, 24));
    gfx::roundRect(x + 1, y + 3, w, h, r, rgba(0x06, 0x28, 0x52, 42));
    // Halo exterior celeste brillante al seleccionar
    if (glow > 0.01f) {
        float breath = 0.78f + 0.22f * sinf(s_time * 4.8f);
        float g1 = 5.0f + 2.5f * breath;
        gfx::roundRect(x - g1 - 3, y - g1 - 3, w + 2 * (g1 + 3), h + 2 * (g1 + 3), r + g1 + 3,
                       withAlpha(UI_CYAN, 0.20f * glow * breath));
        gfx::roundRect(x - g1, y - g1, w + 2 * g1, h + 2 * g1, r + g1,
                       withAlpha(UI_CYAN, 0.48f * glow * breath));
    }
    // Borde exterior: plateado suave en reposo → cian Wii vibrante al elegir
    Color border = mixColor(UI_BORDER_IDLE, UI_CYAN, glow);
    gfx::roundRect(x, y, w, h, r, border);
    float bt = 2.6f + 1.4f * glow;
    float ix = x + bt, iy = y + bt, iw = w - 2 * bt, ih = h - 2 * bt;
    float ir = fmaxf(r - bt, 2.0f);
    // Cuerpo perla abombado: base blanca→celeste hielo
    Color topC = mixColor(UI_PEARL_TOP, rgba(0xFF, 0xFF, 0xFF, 0xFC), glow);
    Color botC = mixColor(UI_PEARL_BOT, rgba(0xBC, 0xE8, 0xFF, 0xF8), glow);
    gfx::roundRectGrad(ix, iy, iw, ih, ir, topC, botC);
    // Rebote luminoso inferior muy fino (efecto lente/burbuja de Wii)
    if (ih > 16) {
        float rh = fminf(7.0f, ih * 0.16f);
        gfx::roundRectGrad(ix + 5, iy + ih - rh - 1.5f, iw - 10, rh, rh * 0.5f,
                           rgba(255, 255, 255, 0), rgba(255, 255, 255, 115));
    }
    // Brillo especular en la mitad superior (gota de cristal)
    float gh = ih * 0.45f;
    if (gh > 5) {
        gfx::roundRectGrad(ix + 3, iy + 1.5f, iw - 6, gh, fminf(ir, gh * 0.5f),
                           rgba(255, 255, 255, 195), rgba(255, 255, 255, 22));
    }
    // Barrido de luz suave cuando está seleccionado
    if (glow > 0.35f && iw > 40) {
        float phase = fmodf(s_time * 0.85f, 2.6f);
        if (phase < 1.0f) {
            float bx = ix + phase * (iw - 28);
            float sw = fminf(46.0f, iw * 0.25f);
            float sx0 = fmaxf(ix + 4, bx - sw * 0.5f);
            float sx1 = fminf(ix + iw - 4, bx + sw * 0.5f);
            if (sx1 > sx0 + 4) {
                float sa = sinf(phase * PI) * 0.28f * glow;
                gfx::roundRect(sx0, iy + 2, sx1 - sx0, ih - 4, fminf(ir, (sx1 - sx0) * 0.5f),
                               withAlpha(UI_WHITE, sa));
            }
        }
    }
    if (flash > 0.01f) gfx::roundRect(x, y, w, h, r, withAlpha(UI_WHITE, 0.72f * flash));
}

// ------------------------------------------------------------------ iconos vectoriales
void drawIcon(Icon icon, float cx, float cy, float s, Color c) {
    switch (icon) {
        case ICON_NONE: break;
        case ICON_SPORTS: {
            // Triángulo Play redondeado + destello deportivo
            gfx::triangle(cx - s * 0.32f, cy - s * 0.42f, cx - s * 0.32f, cy + s * 0.42f, cx + s * 0.44f, cy, c);
            gfx::circle(cx - s * 0.32f, cy - s * 0.36f, s * 0.09f, c, 10);
            gfx::circle(cx - s * 0.32f, cy + s * 0.36f, s * 0.09f, c, 10);
            gfx::circle(cx + s * 0.36f, cy, s * 0.09f, c, 10);
            break;
        }
        case ICON_PLAYERS: {
            // Silueta Mii (cabeza + cuerpo en pera + dos manitas de bola)
            gfx::circle(cx, cy - s * 0.26f, s * 0.24f, c, 18);
            gfx::roundRect(cx - s * 0.28f, cy + s * 0.02f, s * 0.56f, s * 0.42f, s * 0.22f, c);
            gfx::circle(cx - s * 0.38f, cy + s * 0.22f, s * 0.10f, c, 12);
            gfx::circle(cx + s * 0.38f, cy + s * 0.22f, s * 0.10f, c, 12);
            break;
        }
        case ICON_RECORDS: {
            // Copa / trofeo Wii
            gfx::roundRect(cx - s * 0.28f, cy - s * 0.40f, s * 0.56f, s * 0.44f, s * 0.16f, c);
            gfx::rect(cx - s * 0.28f, cy - s * 0.40f, s * 0.56f, s * 0.18f, c);
            gfx::ring(cx - s * 0.30f, cy - s * 0.18f, s * 0.09f, s * 0.17f, c, 14);
            gfx::ring(cx + s * 0.30f, cy - s * 0.18f, s * 0.09f, s * 0.17f, c, 14);
            gfx::rect(cx - s * 0.08f, cy + s * 0.02f, s * 0.16f, s * 0.24f, c);
            gfx::roundRect(cx - s * 0.26f, cy + s * 0.24f, s * 0.52f, s * 0.15f, s * 0.06f, c);
            break;
        }
        case ICON_SETTINGS: {
            // Llave inglesa estilo Settings de Wii Sports Resort (diagonal)
            gfx::line(cx - s * 0.28f, cy + s * 0.28f, cx + s * 0.18f, cy - s * 0.18f, s * 0.20f, c);
            gfx::circle(cx - s * 0.28f, cy + s * 0.28f, s * 0.11f, c, 14);
            gfx::circle(cx + s * 0.20f, cy - s * 0.20f, s * 0.25f, c, 18);
            // Muesca de la llave (blanca)
            gfx::line(cx + s * 0.16f, cy - s * 0.16f, cx + s * 0.42f, cy - s * 0.42f, s * 0.16f, UI_WHITE);
            break;
        }
        case ICON_HOME:
        case ICON_EXIT: {
            // Casita HOME de Wii
            gfx::triangle(cx, cy - s * 0.44f, cx - s * 0.44f, cy - s * 0.02f, cx + s * 0.44f, cy - s * 0.02f, c);
            gfx::roundRect(cx - s * 0.30f, cy - s * 0.06f, s * 0.60f, s * 0.46f, s * 0.08f, c);
            gfx::roundRect(cx - s * 0.10f, cy + s * 0.12f, s * 0.20f, s * 0.28f, s * 0.05f, UI_WHITE);
            break;
        }
        case ICON_POSITION: {
            // Dos pares de puntos (equipos) con línea divisoria
            gfx::circle(cx - s * 0.26f, cy - s * 0.16f, s * 0.14f, UI_RED, 14);
            gfx::circle(cx - s * 0.26f, cy + s * 0.20f, s * 0.14f, UI_RED, 14);
            gfx::circle(cx + s * 0.26f, cy - s * 0.16f, s * 0.14f, UI_BLUE, 14);
            gfx::circle(cx + s * 0.26f, cy + s * 0.20f, s * 0.14f, UI_BLUE, 14);
            gfx::rect(cx - s * 0.03f, cy - s * 0.36f, s * 0.06f, s * 0.72f, rgba(0x90, 0xA4, 0xB8));
            break;
        }
        case ICON_AIZKO: {
            // Tronco + hacha cruzada
            gfx::roundRect(cx - s * 0.38f, cy + s * 0.10f, s * 0.76f, s * 0.26f, s * 0.12f, BARK);
            gfx::circle(cx + s * 0.28f, cy + s * 0.23f, s * 0.11f, WOOD_LIGHT, 14);
            gfx::line(cx - s * 0.24f, cy - s * 0.34f, cx + s * 0.18f, cy + s * 0.14f, s * 0.10f, rgba(0xA8, 0x76, 0x42));
            gfx::triangle(cx - s * 0.32f, cy - s * 0.38f, cx + s * 0.02f, cy - s * 0.26f, cx - s * 0.26f, cy - s * 0.04f, c);
            break;
        }
        case ICON_PALA: {
            // Pala de madera inclinada + pelota blanca
            gfx::line(cx - s * 0.28f, cy + s * 0.34f, cx + s * 0.12f, cy - s * 0.08f, s * 0.11f, WOOD_MID);
            gfx::circle(cx + s * 0.14f, cy - s * 0.12f, s * 0.24f, c, 18);
            gfx::circle(cx - s * 0.22f, cy - s * 0.22f, s * 0.13f, UI_WHITE, 14);
            gfx::ring(cx - s * 0.22f, cy - s * 0.22f, s * 0.11f, s * 0.15f, c, 14);
            break;
        }
        case ICON_LOCK: {
            gfx::ring(cx, cy - s * 0.16f, s * 0.12f, s * 0.20f, c, 16);
            gfx::roundRect(cx - s * 0.28f, cy - s * 0.06f, s * 0.56f, s * 0.44f, s * 0.10f, c);
            gfx::circle(cx, cy + s * 0.14f, s * 0.07f, UI_WHITE, 10);
            break;
        }
        case ICON_STAR: {
            // Estrella de 5 puntas
            for (int k = 0; k < 5; k++) {
                float a0 = -PI * 0.5f + k * 2 * PI / 5;
                float a1 = a0 + PI / 5;
                float a2 = a0 - PI / 5;
                float rO = s * 0.48f, rI = s * 0.21f;
                gfx::triangle(cx, cy, cx + cosf(a0) * rO, cy + sinf(a0) * rO, cx + cosf(a1) * rI, cy + sinf(a1) * rI, c);
                gfx::triangle(cx, cy, cx + cosf(a2) * rI, cy + sinf(a2) * rI, cx + cosf(a0) * rO, cy + sinf(a0) * rO, c);
            }
            break;
        }
    }
}

// ------------------------------------------------------------------ cabecera y pasos
void header(const char* title, Icon icon) {
    const float W = gfx::screenW();
    // Cinta superior estilo Wii Sports Resort: degradado azul celeste vivo con rayas luminosas horizontales
    gfx::rect(0, 56, W, 6, rgba(0x06, 0x30, 0x64, 34));  // sombra inferior suave
    gfx::rectGradH(0, 8, W, 48, UI_SKY_L, UI_SKY_R);
    // Franjas de brillo sutiles tipo Wii Sports Resort
    gfx::rectGradH(0, 10, W, 18, rgba(255, 255, 255, 95), rgba(255, 255, 255, 25));
    gfx::rect(0, 32, W, 2, rgba(255, 255, 255, 42));
    gfx::rect(0, 38, W, 1.5f, rgba(255, 255, 255, 28));
    // Filete blanco brillante arriba y abajo
    gfx::rect(0, 8, W, 2.5f, rgba(255, 255, 255, 225));
    gfx::rect(0, 54, W, 2.5f, rgba(255, 255, 255, 225));

    // Emblema circular blanco a la izquierda (sobresale ligeramente de la cinta)
    float tx = 28;
    if (icon != ICON_NONE) {
        float ex = 44, ey = 32, er = 23;
        gfx::circle(ex + 1, ey + 3, er + 1, rgba(0x06, 0x2E, 0x62, 55), 26);
        gfx::circle(ex, ey, er + 1, UI_WHITE, 26);
        gfx::circle(ex, ey, er - 2.5f, rgba(0xE8, 0xF7, 0xFF), 24);
        drawIcon(icon, ex, ey, 28, UI_BLUE);
        // Brillo superior sobre el emblema
        gfx::arc(ex, ey, er - 11, er - 3, PI * 1.15f, PI * 1.85f, rgba(255, 255, 255, 110), 12);
        tx = 80;
    } else {
        // Sin icono: gota azul luminosa discreta
        gfx::circle(28, 32, 9, UI_WHITE, 18);
        gfx::circle(28, 32, 6, UI_CYAN, 16);
        tx = 48;
    }
    font::draw(title, tx, 15, 31, UI_WHITE, UI_BLUE_DARK);
}

void stepIndicator(int cur, int total, const char* stepName) {
    const float W = gfx::screenW();
    float tw = font::width(stepName, 20);
    float pw = total * 18 + tw + 34;
    float px = W - pw - 18, py = 15, ph = 34;
    gfx::roundRect(px, py, pw, ph, ph / 2, rgba(255, 255, 255, 230));
    gfx::roundRectGrad(px + 2, py + 2, pw - 4, ph - 4, ph / 2 - 2, UI_PEARL_TOP, rgba(0xDC, 0xF0, 0xFC, 0xF2));
    for (int i = 0; i < total; i++) {
        float cx = px + 18 + i * 18;
        if (i < cur) {
            gfx::circle(cx, py + ph / 2, 5.5f, UI_BLUE, 14);
        } else if (i == cur) {
            gfx::circle(cx, py + ph / 2, 8.0f, withAlpha(UI_CYAN, 0.35f), 14);
            gfx::circle(cx, py + ph / 2, 6.2f, UI_CYAN, 14);
            gfx::circle(cx - 1.5f, py + ph / 2 - 1.5f, 2.0f, UI_WHITE, 8);
        } else {
            gfx::circle(cx, py + ph / 2, 4.5f, rgba(0xB8, 0xCC, 0xDC), 12);
        }
    }
    font::plain(stepName, px + total * 18 + 18, py + 5, 20, UI_BLUE_DARK);
}

// ------------------------------------------------------------------ paneles, filas, botones
void panel(float x, float y, float w, float h, Color c) {
    (void)c;
    const float r = 20;
    gfx::roundRect(x + 2, y + 7, w, h, r, rgba(0x06, 0x26, 0x4E, 28));
    gfx::roundRect(x + 1, y + 3, w, h, r, rgba(0x06, 0x26, 0x4E, 46));
    gfx::roundRect(x, y, w, h, r, rgba(0xAA, 0xC2, 0xD8, 245));
    gfx::roundRectGrad(x + 3, y + 3, w - 6, h - 6, r - 3, rgba(0xFA, 0xFD, 0xFF, 245), rgba(0xE2, 0xF0, 0xFA, 242));
    wiiStripes(x + 10, y + 10, w - 20, h - 20, 20);
    // Reflejo blanco nítido en el borde superior
    gfx::roundRectGrad(x + 8, y + 5, w - 16, fminf(28.0f, h * 0.25f), 12,
                       rgba(255, 255, 255, 165), rgba(255, 255, 255, 0));
}

void row(float x, float y, float w, float h, float anim) { glassPill(x, y, w, h, h / 2, anim); }

static void buttonEx(float cx, float cy, float w, float h, const char* label, float anim, bool enabled, const char* sub,
                     float appear, float press) {
    if (appear <= 0.001f) return;
    float pop = 0.74f + 0.26f * easeOutBack(clampv(appear, 0.0f, 1.0f));
    float s = (1.0f + 0.055f * easeOutBack(anim)) * pop * (1.0f - 0.07f * sinf(PI * clampv(press, 0.0f, 1.0f)));
    float bw = w * s, bh = h * s;
    float x = cx - bw / 2, y = cy - bh / 2 + 4 * press;
    // Cápsula estilo Wii: muy redondeada (hasta bh/2 en botones pill)
    float rad = fminf(bh * 0.48f, 26.0f * s);
    glassPill(x, y, bw, bh, rad, enabled ? anim : 0.0f, press);
    // Texto estilo Wii: gris grafito elegante en reposo, azul Nintendo brillante al elegir
    Color tc = !enabled ? UI_TEXT_LIGHT : mixColor(UI_TEXT, UI_BLUE_DARK, anim);
    float size = font::fit(label, fminf(30.0f, bh * 0.45f), bw - 28 * s);
    float ta = smooth01(appear * 1.6f);
    float ty = cy + 4 * press;
    if (sub) {
        font::draw(label, cx, ty - size * 0.96f, size, tc, UI_WHITE, ALIGN_CENTER, ta);
        font::plain(sub, cx, ty + size * 0.14f, font::fit(sub, fminf(18.0f, size * 0.62f), bw - 24 * s), UI_TEXT_LIGHT, ALIGN_CENTER, ta);
    } else {
        font::draw(label, cx, ty - size * 0.62f, size, tc, UI_WHITE, ALIGN_CENTER, ta);
    }
}

void button(float cx, float cy, float w, float h, const char* label, float anim, bool enabled, const char* sub,
            Color accent) {
    (void)accent;
    buttonEx(cx, cy, w, h, label, anim, enabled, sub, 1.0f, 0.0f);
}

void buttonIcon(float cx, float cy, const char* letter, float r, Color c) {
    gfx::circle(cx, cy + 2, r, rgba(0, 0, 0, 55), 24);
    gfx::circle(cx, cy, r, UI_WHITE, 24);
    gfx::circle(cx, cy, r - 2.2f, c, 24);
    gfx::circle(cx - r * 0.26f, cy - r * 0.30f, r * 0.36f, rgba(255, 255, 255, 95), 14);
    float size = r * 1.32f;
    font::plain(letter, cx, cy - size * 0.62f, size, UI_WHITE, ALIGN_CENTER);
}

void dpadIcon(float cx, float cy, bool up, float r, Color c) {
    buttonIcon(cx, cy, "", r, c);
    const float d = up ? -1.0f : 1.0f, y = cy + d * r * 0.08f;
    gfx::triangle(cx, y + d * r * 0.5f, cx - r * 0.52f, y - d * r * 0.38f, cx + r * 0.52f, y - d * r * 0.38f, UI_WHITE);
}

void circleArrow(float cx, float cy, float r, bool right, float hover) {
    float s = 1.0f + 0.10f * hover;
    float R = r * s;
    gfx::circle(cx + 1, cy + 3, R + 1, rgba(0x06, 0x2C, 0x56, 55), 24);
    if (hover > 0.05f) gfx::circle(cx, cy, R + 5, withAlpha(UI_CYAN, 0.4f * hover), 24);
    gfx::circle(cx, cy, R, UI_WHITE, 24);
    gfx::circle(cx, cy, R - 3, mixColor(UI_TEAL, UI_CYAN, hover), 24);
    gfx::arc(cx, cy, R - 11, R - 4, PI * 1.15f, PI * 1.85f, rgba(255, 255, 255, 95), 12);
    float d = right ? 1.0f : -1.0f;
    gfx::triangle(cx + d * R * 0.42f, cy, cx - d * R * 0.26f, cy - R * 0.40f, cx - d * R * 0.26f, cy + R * 0.40f, UI_WHITE);
}

void remoteLeds(float cx, float cy, int playerIdx, bool compact) {
    float box = compact ? 6.0f : 9.0f;
    float gap = compact ? 2.5f : 4.0f;
    float w = 4 * box + 3 * gap + (compact ? 6.0f : 10.0f);
    float h = box + (compact ? 4.5f : 7.0f);
    float x = cx - w / 2, y = cy - h / 2;
    gfx::roundRect(x - 1, y - 1, w + 2, h + 2, 4, rgba(255, 255, 255, 230));
    gfx::roundRect(x, y, w, h, 3, rgba(0x1E, 0x26, 0x32, 235));
    float x0 = cx - (4 * box + 3 * gap) * 0.5f;
    Color onCol = WII_P_COLORS[clampv(playerIdx, 0, 3)];
    for (int k = 0; k < 4; k++) {
        float lx = x0 + k * (box + gap), ly = cy - box * 0.5f;
        bool on = k == playerIdx;
        gfx::rect(lx, ly, box, box, on ? onCol : rgba(0x52, 0x5C, 0x6A));
        if (on) gfx::rect(lx + 1, ly + 1, box - 2, box * 0.45f, rgba(255, 255, 255, 130));
    }
}

void wiimote2D(float x, float y, float s, int activeLed, float pulse) {
    float w = 36 * s, h = 114 * s;
    gfx::roundRect(x + 2 * s, y + 4 * s, w, h, 10 * s, rgba(0, 0, 0, 65));
    gfx::roundRect(x, y, w, h, 10 * s, rgba(0xC8, 0xD2, 0xDC));
    gfx::roundRectGrad(x + 2 * s, y + 2 * s, w - 4 * s, h - 4 * s, 8 * s, UI_WHITE, rgba(0xE8, 0xEE, 0xF6));
    // Botón Power (rojo pequeño arriba a la izquierda)
    gfx::circle(x + 9 * s, y + 10 * s, 3.2f * s, UI_RED, 12);
    // Cruceta
    float dcx = x + w * 0.5f, dcy = y + 28 * s;
    gfx::roundRect(dcx - 8 * s, dcy - 2.6f * s, 16 * s, 5.2f * s, 1.5f * s, rgba(0xB8, 0xC0, 0xCA));
    gfx::roundRect(dcx - 2.6f * s, dcy - 8 * s, 5.2f * s, 16 * s, 1.5f * s, rgba(0xB8, 0xC0, 0xCA));
    // Botón A grande y limpio
    gfx::circle(dcx, y + 49 * s, 7.2f * s, rgba(0xC0, 0xCA, 0xD6), 16);
    gfx::circle(dcx, y + 49 * s, 5.6f * s, UI_WHITE, 16);
    // -, HOME, +
    gfx::circle(dcx - 9 * s, y + 66 * s, 2.5f * s, rgba(0xA0, 0xA8, 0xB4), 10);
    gfx::circle(dcx, y + 66 * s, 3.0f * s, UI_BLUE, 12);
    gfx::circle(dcx + 9 * s, y + 66 * s, 2.5f * s, rgba(0xA0, 0xA8, 0xB4), 10);
    // Altavoz (rejilla de puntos)
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            gfx::circle(dcx + (c - 1) * 4 * s, y + (77 + r * 4) * s, 1.0f * s, rgba(0x9A, 0xA4, 0xB0), 6);
    // 4 LEDs abajo
    for (int k = 0; k < 4; k++) {
        float lx = dcx + (k - 1.5f) * 6.5f * s;
        bool on = activeLed == k || (activeLed < 0 && pulse > 0.01f);
        Color lc = on ? withAlpha(UI_CYAN, activeLed < 0 ? pulse : 1.0f) : rgba(0x88, 0x94, 0xA4);
        gfx::rect(lx - 2 * s, y + 100 * s, 4 * s, 4 * s, lc);
    }
}

void medal(float cx, float cy, float r, int rank) {
    Color base = rank == 1 ? UI_GOLD : rank == 2 ? UI_SILVER : rank == 3 ? UI_BRONZE : rgba(0x90, 0xA2, 0xB4);
    Color dark = shade(base, 0.72f);
    Color light = mixColor(base, UI_WHITE, 0.45f);
    gfx::circle(cx + 1, cy + 2.5f, r + 1.5f, rgba(0x06, 0x20, 0x40, 50), 22);
    gfx::circle(cx, cy, r + 1.5f, UI_WHITE, 22);
    gfx::circle(cx, cy, r, dark, 22);
    gfx::circle(cx, cy, r - 2.5f, base, 22);
    gfx::arc(cx, cy, r - 8, r - 3, PI * 1.15f, PI * 1.85f, light, 10);
    char b[8];
    snprintf(b, sizeof(b), "%d", rank);
    font::draw(b, cx, cy - r * 0.62f, r * 1.15f, UI_WHITE, dark, ALIGN_CENTER);
}

void banner(const char* title, const char* sub, float cy, float alpha, float scale, Color accent) {
    if (alpha <= 0.01f) return;
    const float W = gfx::screenW();
    float h = sub ? 96.0f : 68.0f;
    float bh = h * scale;
    float y = cy - bh * 0.5f;
    // Cinta translúcida de lado a lado con bordes brillantes estilo Wii Sports
    gfx::rectGradH(0, y, W * 0.5f, bh, withAlpha(accent, 0.0f), withAlpha(accent, 0.55f * alpha));
    gfx::rectGradH(W * 0.5f, y, W * 0.5f, bh, withAlpha(accent, 0.55f * alpha), withAlpha(accent, 0.0f));
    gfx::rect(0, y, W, 3, withAlpha(UI_WHITE, 0.85f * alpha));
    gfx::rect(0, y + bh - 3, W, 3, withAlpha(UI_WHITE, 0.85f * alpha));
    Color dark = shade(accent, 0.45f);
    if (sub) {
        font::draw(title, W / 2, y + 8 * scale, 48 * scale, UI_WHITE, dark, ALIGN_CENTER, alpha);
        font::draw(sub, W / 2, y + 60 * scale, 24 * scale, UI_WHITE, dark, ALIGN_CENTER, alpha);
    } else {
        font::draw(title, W / 2, y + 8 * scale, 52 * scale, UI_WHITE, dark, ALIGN_CENTER, alpha);
    }
}

// ------------------------------------------------------------------ barra inferior estilo Wii
// Botón izquierdo "Atzera" estilo Wii Sports Resort (flecha curva en círculo + cápsula blanca clickable)
static void drawBackPill(const char* label) {
    float tw = font::width(label, 21);
    float pw = tw + 86, ph = 42, x = 24, y = 418;
    s_backValid = true;
    s_backX = x;
    s_backY = y;
    s_backW = pw;
    s_backH = ph;
    bool hov = pointerOver(x, y, pw, ph);
    if (hov && !s_backWasHov) hoverFeedback();
    s_backWasHov = hov;
    s_backHover = approach(s_backHover, hov ? 1.0f : 0.0f, 16.0f, 1.0f / 60.0f);
    float s = 1.0f + 0.05f * s_backHover;
    float bw = pw * s, bh = ph * s;
    float bx = x + (pw - bw) * 0.5f, by = y + (ph - bh) * 0.5f;
    glassPill(bx, by, bw, bh, bh / 2, s_backHover);
    // Círculo azul con flecha de volver a la izquierda
    float cx = bx + 22, cy = by + bh * 0.5f;
    gfx::circle(cx, cy, 15, mixColor(UI_BLUE, UI_CYAN, s_backHover), 20);
    gfx::triangle(cx - 8, cy, cx + 1, cy - 7, cx + 1, cy + 7, UI_WHITE);
    gfx::rect(cx, cy - 2.5f, 7, 5, UI_WHITE);
    buttonIcon(bx + 50, cy, "B", 11, rgba(0x76, 0x82, 0x90));
    font::plain(label, bx + 68, by + 9, 21, mixColor(UI_TEXT, UI_BLUE_DARK, s_backHover));
}

static float hintPillRight(float right, const char* letter, const char* label, Color iconCol) {
    float tw = font::width(label, 21);
    float pw = tw + 60, x = right - pw;
    glassPill(x, 418, pw, 42, 21, 0);
    buttonIcon(x + 23, 439, letter, 13, iconCol);
    font::plain(label, x + 43, 427, 21, UI_TEXT);
    return pw;
}

void hints(const char* aLabel, const char* bLabel, const char* plusLabel) {
    const float W = gfx::screenW();
    // Banda inferior translúcida muy limpia (como el pie de Wii Sports Resort)
    gfx::rectGrad(0, 408, W, 72, rgba(0xE8, 0xF6, 0xFF, 0), rgba(0xC4, 0xE6, 0xFA, 110));
    if (bLabel) {
        drawBackPill(bLabel);
    } else {
        s_backValid = false;
        s_backHover = 0;
        s_backWasHov = false;
    }
    float x = W - 24;
    if (aLabel) x -= hintPillRight(x, "A", aLabel, UI_BLUE) + 10;
    if (plusLabel) hintPillRight(x, "+", plusLabel, rgba(0x76, 0x82, 0x90));
}

bool backClicked(unsigned down) {
    if (!s_backValid || !(down & WPAD_BUTTON_A)) return false;
    if (pointerOver(s_backX, s_backY, s_backW, s_backH)) {
        audio::play(SFX_BACK, 0.7f);
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ Confirm estilo Wii (wsr-rs1)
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
    fade(0.42f);
    float pw = 520, ph = 220, py = 240 - ph / 2;
    panel(w / 2 - pw / 2, py, pw, ph);
    float size = fminf(28.0f, 28.0f * (pw - 56) / fmaxf(1.0f, font::width(question, 28)));
    font::plain(question, w / 2, py + 44, size, UI_TEXT, ALIGN_CENTER);
    menuButton(menu, 0, w / 2 - 116, py + 148, 196, 60, txt::YES);
    menuButton(menu, 1, w / 2 + 116, py + 148, 196, 60, txt::NO);
}

void fade(float a, Color c) {
    if (a <= 0.001f) return;
    gfx::rect(0, 0, gfx::screenW(), 480, withAlpha(c, clampv(a, 0.0f, 1.0f)));
}

void colorDot(float cx, float cy, float r, Color c) {
    gfx::circle(cx, cy + 1.5f, r + 2, rgba(0, 0, 0, 50), 20);
    gfx::circle(cx, cy, r + 2, UI_WHITE, 20);
    gfx::circle(cx, cy, r, c, 20);
    gfx::circle(cx - r * 0.28f, cy - r * 0.28f, r * 0.28f, rgba(255, 255, 255, 110), 10);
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

// ------------------------------------------------------------------ puntero IR estilo Wii
static Pointer s_ptr;
static bool s_ptrWanted = false;
static float s_lastX[input::MAX_PADS], s_lastY[input::MAX_PADS];
static float s_handX[input::MAX_PADS], s_handY[input::MAX_PADS], s_handAng[input::MAX_PADS], s_handHover[input::MAX_PADS];
static float s_ripple[input::MAX_PADS], s_rippleX[input::MAX_PADS], s_rippleY[input::MAX_PADS];
static constexpr int TRAIL_N = 5;
static float s_trailX[input::MAX_PADS][TRAIL_N], s_trailY[input::MAX_PADS][TRAIL_N];
static int s_trailN[input::MAX_PADS];
static bool s_handSeen[input::MAX_PADS], s_hoverNow = false;

void updatePointer() {
    const float dt = 1.0f / 60.0f;
    s_time += dt;
    s_ptrWanted = false;
    for (int i = 0; i < input::MAX_PADS; i++) {
        const input::Pad& p = input::pad(i);
        if (!p.connected || !p.irValid) {
            s_handSeen[i] = false;
            s_trailN[i] = 0;
            continue;
        }
        if (!s_handSeen[i]) {
            s_handX[i] = p.irX;
            s_handY[i] = p.irY;
            s_handAng[i] = p.irAngle;
            s_handSeen[i] = true;
            s_trailN[i] = 0;
        }
        float prevX = s_handX[i], prevY = s_handY[i];
        s_handX[i] = approach(s_handX[i], p.irX, 28.0f, dt);
        s_handY[i] = approach(s_handY[i], p.irY, 28.0f, dt);
        // Giro de la mano: ángulo real del Wii Remote + ligera inercia al moverse de lado (como Wii Menu)
        float vx = (s_handX[i] - prevX) / dt;
        float targetAng = clampv(p.irAngle + clampv(vx * 0.00035f, -0.22f, 0.22f), -0.65f, 0.65f);
        s_handAng[i] = approach(s_handAng[i], targetAng, 14.0f, dt);

        // Estela sutil al moverse
        float speed = sqrtf((s_handX[i] - prevX) * (s_handX[i] - prevX) + (s_handY[i] - prevY) * (s_handY[i] - prevY));
        if (speed > 2.5f) {
            for (int k = TRAIL_N - 1; k > 0; k--) {
                s_trailX[i][k] = s_trailX[i][k - 1];
                s_trailY[i][k] = s_trailY[i][k - 1];
            }
            s_trailX[i][0] = s_handX[i];
            s_trailY[i][0] = s_handY[i];
            if (s_trailN[i] < TRAIL_N) s_trailN[i]++;
        } else if (s_trailN[i] > 0) {
            s_trailN[i]--;
        }

        bool over = i == s_ptr.pad && (s_hoverNow || (s_backValid && pointerOver(s_backX, s_backY, s_backW, s_backH)));
        s_handHover[i] = approach(s_handHover[i], over ? 1.0f : 0.0f, 14.0f, dt);
        if (p.down & WPAD_BUTTON_A) {
            s_ripple[i] = 1.0f;
            s_rippleX[i] = s_handX[i];
            s_rippleY[i] = s_handY[i];
        }
        s_ripple[i] = fmaxf(0.0f, s_ripple[i] - dt * 2.8f);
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
    audio::play(SFX_MOVE, 0.35f, 1.18f);
    input::rumble(s_ptr.pad, 0.025f);
}

// Mano del puntero (silueta recta del usuario, data/hand.bin) + giro real del Wii Remote + halo del jugador +
// barra mini de 4 LEDs estilo Wii Sports Resort bajo la muñeca + número limpio en la palma.
static const float HAND_SIZE = 56.0f;
static const float HAND_TIP_U = 0.408f, HAND_TIP_V = 0.02f;
static const float HAND_NUM_U = 0.579f, HAND_NUM_V = 0.684f;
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

static void handEx(float x, float y, Color c, int num, float angle, float hover, float pressed) {
    handTexture();
    const float sz = HAND_SIZE * (1.0f + 0.10f * hover) * (1.0f - 0.08f * pressed);
    const float lift = 4.0f + 5.0f * hover;
    const float cs = cosf(angle), sn = sinf(angle);
    // Posición de la palma rotada (para el halo y el número)
    float plx = (HAND_NUM_U - HAND_TIP_U) * sz, ply = (HAND_NUM_V - HAND_TIP_V) * sz;
    float px = x + plx * cs - ply * sn, py = y + plx * sn + ply * cs;
    // Halo suave del color del jugador (más intenso al apuntar a un botón)
    gfx::circle(px, py, sz * (0.44f + 0.10f * hover), withAlpha(c, 0.16f + 0.20f * hover), 22);
    // Mano texturizada rotada alrededor de la punta del índice: primero sombra, luego la mano blanca con borde
    gfx::beginTextured(&s_handTex, rgba(0, 0, 0), true);
    gfx::texQuadRot(x + lift * 0.65f, y + lift, sz, sz, HAND_TIP_U, HAND_TIP_V, angle, 0, 0, 1, 1,
                    rgba(0x06, 0x20, 0x44, 68));
    // Sutil borde de color del jugador detrás de la mano
    gfx::texQuadRot(x, y, sz * 1.04f, sz * 1.04f, HAND_TIP_U, HAND_TIP_V, angle, 0, 0, 1, 1,
                    withAlpha(c, 0.45f + 0.35f * hover));
    gfx::texQuadRot(x, y, sz, sz, HAND_TIP_U, HAND_TIP_V, angle, 0, 0, 1, 1, UI_WHITE);
    gfx::endTextured();
    // Número del jugador nítido en la palma
    char n[2] = {(char)('1' + num), 0};
    font::draw(n, px, py - 0.18f * sz, 0.34f * sz, c, UI_WHITE, ALIGN_CENTER);
    // Mini barra de 4 LEDs estilo Wii Sports Resort bajo la muñeca
    float wx = x + (0.55f - HAND_TIP_U) * sz * cs - (1.06f - HAND_TIP_V) * sz * sn;
    float wy = y + (0.55f - HAND_TIP_U) * sz * sn + (1.06f - HAND_TIP_V) * sz * cs;
    remoteLeds(wx, wy, num, true);
}

void pointerHand(float x, float y, int pad) {
    handEx(x, y, WII_P_COLORS[pad % input::MAX_PADS], pad, 0, 0, 0);
}

void drawPointers() {
    if (!s_ptrWanted) return;
    gfx::begin2D();
    for (int i = input::MAX_PADS - 1; i >= 0; i--) {
        const input::Pad& p = input::pad(i);
        if (!p.connected || !p.irValid) continue;
        Color pc = WII_P_COLORS[i % 4];
        // Estela suave de movimiento
        for (int k = s_trailN[i] - 1; k >= 0; k--) {
            float f = 1.0f - (float)(k + 1) / (TRAIL_N + 1);
            gfx::circle(s_trailX[i][k], s_trailY[i][k], 2.5f + 4.5f * f, withAlpha(pc, 0.25f * f), 12);
            gfx::circle(s_trailX[i][k], s_trailY[i][k], 1.5f + 2.5f * f, withAlpha(UI_WHITE, 0.40f * f), 10);
        }
        // Onda + chispas al pulsar A
        if (s_ripple[i] > 0.01f) {
            float k = 1.0f - s_ripple[i], r = 10 + 36 * easeOutCubic(k);
            gfx::ring(s_rippleX[i], s_rippleY[i], r, r + 4.5f, withAlpha(pc, 0.85f * s_ripple[i]), 28);
            gfx::ring(s_rippleX[i], s_rippleY[i], r - 3, r, withAlpha(UI_WHITE, 0.80f * s_ripple[i]), 28);
            for (int s = 0; s < 4; s++) {
                float a = s * PI * 0.5f + k * 0.9f;
                float sx = s_rippleX[i] + cosf(a) * (r + 5), sy = s_rippleY[i] + sinf(a) * (r + 5);
                gfx::circle(sx, sy, 4.0f * s_ripple[i], withAlpha(UI_WHITE, s_ripple[i]), 8);
            }
        }
        bool held = (p.held & WPAD_BUTTON_A) != 0;
        handEx(s_handX[i], s_handY[i], pc, i, s_handAng[i], s_handHover[i], held ? 1.0f : 0.0f);
    }
}

// ------------------------------------------------------------------ ListMenu y tarjetas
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
            s_hoverNow = true;
            return i;
        }
    return -1;
}

void menuButton(ListMenu& m, int i, float cx, float cy, float w, float h, const char* label, const char* sub) {
    m.place(i, cx - w / 2, cy - h / 2, w, h);
    float appear = clampv((m.age - 0.03f - 0.05f * i) / 0.30f, 0.0f, 1.0f);
    buttonEx(cx, cy, w, h, label, m.anim[i], m.enabled[i], sub, appear, i < 16 ? m.press[i] : 0);
}

void menuCard(ListMenu& m, int i, float cx, float cy, float w, float h, const char* title, const char* sub,
              Color accent, Icon icon, void (*drawArt)(float x, float y, float w, float h, float anim, bool enabled)) {
    m.place(i, cx - w / 2, cy - h / 2, w, h);
    float appear = clampv((m.age - 0.03f - 0.055f * i) / 0.32f, 0.0f, 1.0f);
    if (appear <= 0.001f) return;
    float anim = m.enabled[i] ? m.anim[i] : 0.0f;
    float press = i < 16 ? m.press[i] : 0.0f;
    float pop = 0.72f + 0.28f * easeOutBack(appear);
    float s = (1.0f + 0.055f * easeOutBack(anim)) * pop * (1.0f - 0.06f * sinf(PI * clampv(press, 0.0f, 1.0f)));
    float bw = w * s, bh = h * s;
    float x = cx - bw / 2, y = cy - bh / 2 + 4 * press;
    float rad = 18.0f * s;

    // Base de cristal estilo tarjeta/canal de Wii Sports Resort
    glassPill(x, y, bw, bh, rad, anim, press);

    float ta = smooth01(appear * 1.6f);
    if (drawArt) {
        // Ventana de ilustración dentro de la tarjeta (como los deportes de wsr-r2.png)
        float pad = 7 * s;
        float artY = y + (sub ? 30 * s : 26 * s);
        float artH = bh - (artY - y) - (sub ? 26 * s : 10 * s);
        float titleSz = fminf(24.0f, 22.0f * s);
        Color tc = m.enabled[i] ? mixColor(accent, UI_BLUE_DARK, 0.25f) : UI_TEXT_LIGHT;
        font::draw(title, cx, y + 4 * s, titleSz, tc, UI_WHITE, ALIGN_CENTER, ta);
        if (artH > 20) {
            drawArt(x + pad, artY, bw - 2 * pad, artH, anim, m.enabled[i]);
            // Brillo diagonal fino sobre la ventana
            gfx::roundRectGrad(x + pad + 2, artY + 2, bw - 2 * pad - 4, artH * 0.42f, 8 * s,
                               rgba(255, 255, 255, 110), rgba(255, 255, 255, 0));
        }
        if (sub) font::plain(sub, cx, y + bh - 22 * s, fminf(15.0f, 14.5f * s), UI_TEXT_LIGHT, ALIGN_CENTER, ta);
    } else {
        // Tarjeta con banda de acento e icono vectorial (Menú Principal estilo Wii Party)
        float ix = x + 36 * s, iy = y + bh * 0.5f;
        bool tall = bh >= 90 * s && bw < bh * 1.8f;
        if (tall) {
            // Icono centrado arriba, texto abajo
            float ir = fminf(24.0f * s, bh * 0.23f);
            gfx::circle(cx, y + bh * 0.34f + 2, ir + 2, rgba(0x06, 0x26, 0x50, 35), 22);
            gfx::circle(cx, y + bh * 0.34f, ir + 2, UI_WHITE, 22);
            gfx::circle(cx, y + bh * 0.34f, ir, m.enabled[i] ? accent : rgba(0xB4, 0xBE, 0xCA), 22);
            gfx::arc(cx, y + bh * 0.34f, ir - 8, ir - 2, PI * 1.15f, PI * 1.85f, rgba(255, 255, 255, 110), 10);
            if (icon != ICON_NONE) drawIcon(icon, cx, y + bh * 0.34f, ir * 1.35f, UI_WHITE);
            Color tc = m.enabled[i] ? mixColor(UI_TEXT, UI_BLUE_DARK, anim) : UI_TEXT_LIGHT;
            font::draw(title, cx, y + bh * 0.64f, fminf(24.0f, bh * 0.22f), tc, UI_WHITE, ALIGN_CENTER, ta);
            if (sub) font::plain(sub, cx, y + bh * 0.84f, 14.0f * s, UI_TEXT_LIGHT, ALIGN_CENTER, ta);
        } else {
            // Horizontal: insignia circular a la izquierda, texto al centro-derecha
            float ir = fminf(24.0f * s, bh * 0.36f);
            gfx::circle(ix, iy + 2, ir + 2, rgba(0x06, 0x26, 0x50, 35), 22);
            gfx::circle(ix, iy, ir + 2, UI_WHITE, 22);
            gfx::circle(ix, iy, ir, m.enabled[i] ? accent : rgba(0xB4, 0xBE, 0xCA), 22);
            gfx::arc(ix, iy, ir - 8, ir - 2, PI * 1.15f, PI * 1.85f, rgba(255, 255, 255, 110), 10);
            if (icon != ICON_NONE) drawIcon(icon, ix, iy, ir * 1.35f, UI_WHITE);
            Color tc = m.enabled[i] ? mixColor(UI_TEXT, UI_BLUE_DARK, anim) : UI_TEXT_LIGHT;
            float tx = ix + ir + 16 * s;
            const float room = x + bw - 14 * s - tx;  // lo que queda hasta el borde de la tarjeta
            float sz = font::fit(title, fminf(30.0f, bh * 0.42f), room);
            if (sub) {
                font::draw(title, tx, iy - sz * 0.92f, sz, tc, UI_WHITE, ALIGN_LEFT, ta);
                font::plain(sub, tx, iy + sz * 0.15f, font::fit(sub, fminf(17.0f, sz * 0.58f), room), UI_TEXT_LIGHT, ALIGN_LEFT, ta);
            } else {
                font::draw(title, tx, iy - sz * 0.62f, sz, tc, UI_WHITE, ALIGN_LEFT, ta);
            }
        }
    }
}

int ListMenu::update(float dt, unsigned down) {
    usePointer();
    age += dt;
    for (int i = 0; i < 16; i++) press[i] = fmaxf(0.0f, press[i] - dt * 3.5f);
    // Clic con puntero en el botón Atzera de abajo a la izquierda
    if (s_backValid && (down & WPAD_BUTTON_A) && pointerOver(s_backX, s_backY, s_backW, s_backH)) {
        audio::play(SFX_BACK, 0.7f);
        return -2;
    }
    int hov = hovered();
    if (hov >= 0 && hov != sel) {
        sel = hov;
        hoverFeedback();
    }
    for (int i = 0; i < count && i < 16; i++) anim[i] = approach(anim[i], i == sel ? 1.0f : 0.0f, 14.0f, dt);

    int nextSel = sel;
    if (cols > 1 && count > 0) {
        int step = 0;
        if (down & WPAD_BUTTON_LEFT) step = -1;
        else if (down & WPAD_BUTTON_RIGHT) step = 1;
        else if (down & WPAD_BUTTON_UP) step = -cols;
        else if (down & WPAD_BUTTON_DOWN) step = cols;
        if (step != 0) {
            int s = sel;
            for (int k = 0; k < count; k++) {
                s = (s + step + count * 4) % count;
                if (enabled[s]) break;
            }
            nextSel = s;
        }
    } else if (count > 0) {
        unsigned prev = horizontal ? WPAD_BUTTON_LEFT : WPAD_BUTTON_UP;
        unsigned next = horizontal ? WPAD_BUTTON_RIGHT : WPAD_BUTTON_DOWN;
        unsigned prevAlt = horizontal ? WPAD_BUTTON_UP : WPAD_BUTTON_LEFT;
        unsigned nextAlt = horizontal ? WPAD_BUTTON_DOWN : WPAD_BUTTON_RIGHT;
        int dir = 0;
        if (down & (prev | prevAlt)) dir = -1;
        if (down & (next | nextAlt)) dir = 1;
        if (dir) {
            int s = sel;
            for (int k = 0; k < count; k++) {
                s = (s + dir + count) % count;
                if (enabled[s]) break;
            }
            nextSel = s;
        }
    }
    if (nextSel != sel) {
        sel = nextSel;
        audio::play(SFX_MOVE, 0.6f);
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
