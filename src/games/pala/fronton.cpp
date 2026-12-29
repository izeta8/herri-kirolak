#include "games/pala/court.h"
#include "games/pala/fronton.h"
#include <stdio.h>
#include "engine/font.h"
#include "engine/tuning.h"
#include "game/party.h"
#include "game/palette.h"

using namespace tuning;

// El frontón de Urteta (Zarautz), a partir de las fotos del usuario, con colores limpios al estilo Wii Sports:
//  - frontis verde enmarcado con una raya rosa sobre hormigón claro; a su derecha, la pilastra con URTETA, el escudo y
//    1997; pared izquierda verde hasta el suelo con postes blancos numerados (falta y pasa en rosa fuerte);
//  - cubierta de madera a dos aguas con vigas curvas de madera laminada, apoyada en la pared izquierda (con una rendija
//    de luz) y en columnas blancas redondas con farolas al otro lado;
//  - en el lado abierto, contracancha y gradas de hormigón con bancos de madera y barandilla galvanizada; detrás, un
//    camino y árboles; al fondo, una escalinata que sube a la hierba (no hay rebote: es un frontón corto).
// Coordenadas: frontis en z = 0, la cancha hacia +z, pared izquierda en x = XL.

namespace {

const float XL = -COURT_W / 2, XR = COURT_W / 2;
const float BACK = COURT_LEN + 4.0f;          // fin de la cancha (la escalinata empieza aquí; ver ball.cpp)
const float XK = XR + SIDE_W;                  // fin de la contracancha: empiezan las gradas
using court::TIERS, court::TIER_D, court::TIER_H;  // la grada que se pisa y la que se ve son la misma
const float XG = XK + TIERS * TIER_D;          // fin de las gradas (barandilla)
const float GROUND = TIERS * TIER_H;           // altura del terreno de alrededor
const float XC = XG + 0.8f;                    // columnas
const float WALL_TOP = WALL_H + 0.6f;          // remate de las paredes
const float THICK = 0.6f;                      // grueso de los muros
const float PIL_W = 2.6f;                      // pilastra a la derecha del frontis
const float EAVE_Y = 11.6f, RIDGE_Y = 14.4f;   // cubierta
const float ROOF_X0 = XL - 1.0f, ROOF_X1 = XC + 1.0f, ROOF_XM = (XL + XC) / 2;
const float ROOF_Z0 = -1.0f, ROOF_Z1 = BACK + 1.2f;
const float BEAM_STEP = 5.0f;
const int STEPS = 6;
const float STEP_D = 0.45f;                    // escalinata del fondo
const float POST_H = 1.1f, POST_R = 0.2f;     // postes numerados de la pared izquierda

const Color GREEN = rgba(0x3E, 0xAA, 0x62);       // verde de las paredes (más vivo que el de verdad)
const Color GREEN_LOW = rgba(0x34, 0x96, 0x56);
const Color CONCRETE = rgba(0xE8, 0xE0, 0xCC);    // hormigón claro de los muros
const Color CONCRETE_D = rgba(0xD4, 0xCB, 0xB4);
const Color PINK = rgba(0xEC, 0x88, 0x90);        // rayas rosas
const Color PINK_RED = rgba(0xE6, 0x4E, 0x5E);    // falta y pasa
const Color FLOOR = rgba(0xD8, 0xD6, 0xCC);       // cemento de la cancha
const Color WHITE = rgba(0xFA, 0xFA, 0xF6);
const Color WOOD = rgba(0xC8, 0x8A, 0x52);        // madera de la cubierta
const Color WOOD_D = rgba(0xA8, 0x6C, 0x3C);
const Color BEAM = rgba(0xD6, 0x9A, 0x5C);        // vigas laminadas (más claras)
const Color SEAT = rgba(0xB0, 0x58, 0x38);        // bancos de madera rojiza
const Color STEEL = rgba(0xC6, 0xCE, 0xD4);       // barandillas galvanizadas
const Color GRASS = rgba(0x78, 0xC2, 0x4A);
const Color GRASS_D = rgba(0x5E, 0xA8, 0x3C);
const Color PATH = rgba(0xD8, 0xD6, 0xCE);
const Color LAMP = rgba(0x4C, 0x52, 0x5A);

// Cuadrilátero con un color por esquina (degradados: sombra junto a las paredes)
void quadGrad(MeshBuilder& b, Vec3 a, Vec3 c1, Vec3 c2, Vec3 d, Color ca, Color cb, Color cc, Color cd, Vec3 n) {
    Vert va{a, n, ca}, vb{c1, n, cb}, vc{c2, n, cc}, vd{d, n, cd};
    b.triSmooth(va, vb, vc);
    b.triSmooth(va, vc, vd);
}

float rnd(unsigned& seed) {
    seed = seed * 1103515245u + 12345u;
    return ((seed >> 16) & 0x7FFF) / 32767.0f;
}

// Caja de `len` a lo largo de la dirección (dx, dy) en el plano XY, centrada en c, con medio grueso hy (en la
// perpendicular) y medio ancho hz en Z
void slab(MeshBuilder& b, Vec3 c, float dx, float dy, float len, float hy, float hz, Color col) {
    Xf keep = b.xf;
    b.xf = keep * Xf().translate(c).rotateZ(atan2f(dy, dx));
    b.box(Vec3(), Vec3(len / 2, hy, hz), col);
    b.xf = keep;
}

// Barandilla galvanizada recta de a a c (a la misma altura), de alto h, con barrotes
void railing(MeshBuilder& b, Vec3 a, Vec3 c, float h, bool bars) {
    Vec3 d = c - a;
    float len = length(d);
    Vec3 u = d * (1.0f / len);
    int posts = (int)(len / 1.6f) + 1;
    for (int i = 0; i <= posts; i++) {
        Vec3 p = a + u * (len * i / posts);
        b.box(p + Vec3(0, h / 2, 0), Vec3(0.035f, h / 2, 0.035f), STEEL);
    }
    float yaw = -atan2f(u.z, u.x);
    Xf keep = b.xf;
    b.xf = keep * Xf().translate((a + c) * 0.5f).rotateY(yaw);
    b.box(Vec3(0, h, 0), Vec3(len / 2, 0.035f, 0.035f), STEEL);
    b.box(Vec3(0, h * 0.45f, 0), Vec3(len / 2, 0.02f, 0.02f), STEEL);
    b.box(Vec3(0, 0.12f, 0), Vec3(len / 2, 0.02f, 0.02f), STEEL);
    b.xf = keep;
    if (bars)
        for (float s = 0.2f; s < len - 0.1f; s += 0.24f) {
            Vec3 p = a + u * s;
            b.box(p + Vec3(0, (0.12f + h) / 2, 0), Vec3(0.012f, (h - 0.12f) / 2, 0.012f), STEEL);
        }
}

// Árbol al estilo Resort: tronco y copa de bolas en dos verdes
void tree(MeshBuilder& b, Vec3 p, float s, unsigned seed) {
    const Color trunk = rgba(0x8A, 0x60, 0x3E);
    const Color leaves[3] = {rgba(0x66, 0xC8, 0x4C), rgba(0x54, 0xB6, 0x44), rgba(0x7E, 0xD6, 0x54)};
    b.cylinder(p, 0.28f * s, 0.2f * s, 3.2f * s, trunk, trunk, 8, false);
    Vec3 top = p + Vec3(0, 3.6f * s, 0);
    b.mat(TEX_LEAVES, 2.6f * s);
    b.sphere(top, Vec3(1.9f, 1.7f, 1.9f) * s, leaves[seed % 3], 12, 8);
    for (int i = 0; i < 4; i++) {
        float a = i * 1.57f + rnd(seed) * 0.8f;
        Vec3 c = top + Vec3(cosf(a) * 1.3f, rnd(seed) * 1.2f - 0.2f, sinf(a) * 1.3f) * s;
        b.sphere(c, Vec3(1.2f, 1.1f, 1.2f) * s * (0.8f + 0.4f * rnd(seed)), leaves[(seed >> 3) % 3], 10, 7);
    }
    b.mat(TEX_NONE);
}

// Escudo de Urteta simplificado (en el plano z = dz, mirando a +z), centrado en (cx, cy), de alto h
void shield(MeshBuilder& b, float cx, float cy, float h, float dz) {
    const Vec3 n(0, 0, 1);
    float w = h * 0.42f, top = cy + h / 2, mid = cy, bot = cy - h / 2;
    auto shape = [&](float grow, float z, Color c) {
        float W = w + grow, T = top + grow, B = bot - grow * 1.4f;
        b.quad(Vec3(cx - W, mid, z), Vec3(cx + W, mid, z), Vec3(cx + W, T, z), Vec3(cx - W, T, z), c, n);
        // mitad de abajo acabada en punta redondeada
        const int N = 8;
        for (int i = 0; i < N; i++) {
            float a0 = PI * i / N, a1 = PI * (i + 1) / N;
            Vec3 p0(cx - W * cosf(a0), mid - (mid - B) * sinf(a0), z), p1(cx - W * cosf(a1), mid - (mid - B) * sinf(a1), z);
            b.tri(Vec3(cx, mid, z), p0, p1, c, n);
        }
    };
    shape(0.06f, dz, rgba(0x60, 0x50, 0x40));  // borde
    shape(0.0f, dz + 0.004f, WHITE);
    // arriba rojo con una franja amarilla; abajo, mar azul con olas
    b.quad(Vec3(cx - w, mid + 0.02f, dz + 0.008f), Vec3(cx + w, mid + 0.02f, dz + 0.008f), Vec3(cx + w, top, dz + 0.008f),
           Vec3(cx - w, top, dz + 0.008f), rgba(0xD8, 0x3A, 0x34), n);
    b.quad(Vec3(cx - w, mid + h * 0.2f, dz + 0.012f), Vec3(cx + w, mid + h * 0.2f, dz + 0.012f),
           Vec3(cx + w, mid + h * 0.28f, dz + 0.012f), Vec3(cx - w, mid + h * 0.28f, dz + 0.012f), rgba(0xF4, 0xC8, 0x30), n);
    for (int k = 0; k < 2; k++) {
        float y = mid - h * (0.1f + 0.14f * k);
        float ww = w * (0.85f - 0.25f * k);
        b.quad(Vec3(cx - ww, y - h * 0.04f, dz + 0.01f), Vec3(cx + ww, y - h * 0.04f, dz + 0.01f), Vec3(cx + ww, y, dz + 0.01f),
               Vec3(cx - ww, y, dz + 0.01f), rgba(0x2C, 0x78, 0xC8), n);
    }
    // corona de laurel: hojas verdes a los dos lados
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 6; i++) {
            float a = -1.2f + i * 0.42f;
            Vec3 c(cx + side * (w + 0.16f) * cosf(a) * 1.15f, mid + (h * 0.55f) * sinf(a), dz + 0.006f);
            b.sphere(c, Vec3(0.07f, 0.11f, 0.02f), rgba(0x4C, 0x9A, 0x48), 6, 4);
        }
}

// Muro de hormigón (caja) visto desde la cancha
void wallBlock(MeshBuilder& b, Vec3 lo, Vec3 hi, Color c) {
    b.mat(TEX_CONCRETE, 3.0f);
    b.box((lo + hi) * 0.5f, (hi - lo) * 0.5f, c);
    b.mat(TEX_NONE);
}

}  // namespace

void Fronton::build() {
    if (mesh_.valid()) return;
    MeshBuilder b;
    const Vec3 up(0, 1, 0);

    // ---------------------------------------------------------------- suelo de la cancha y contracancha
    // Cemento claro en tiras, más oscuro junto al frontis, la pared izquierda y bajo las gradas (oclusión suave)
    const int NX = 15, NZ = 18;
    b.mat(TEX_CONCRETE, 4.0f);
    for (int iz = 0; iz < NZ; iz++)
        for (int ix = 0; ix < NX; ix++) {
            float x0 = XL + (XK - XL) * ix / NX, x1 = XL + (XK - XL) * (ix + 1) / NX;
            float z0 = BACK * iz / NZ, z1 = BACK * (iz + 1) / NZ;
            auto col = [&](float x, float z) {
                float ao = fminf(1.0f, fminf((x - XL) / 1.8f, z / 1.8f));
                ao = fminf(ao, 0.55f + 0.45f * clampv((XK - x) / 0.9f, 0.0f, 1.0f));
                return shade(FLOOR, 0.8f + 0.2f * smooth01(ao));
            };
            quadGrad(b, Vec3(x0, 0, z0), Vec3(x0, 0, z1), Vec3(x1, 0, z1), Vec3(x1, 0, z0), col(x0, z0), col(x0, z1),
                     col(x1, z1), col(x1, z0), up);
        }
    b.mat(TEX_NONE);
    b.box(Vec3((XL + XK) / 2, -0.2f, BACK / 2), Vec3((XK - XL) / 2, 0.19f, BACK / 2), shade(FLOOR, 0.8f));
    // Rayas rosas: lado abierto con las marcas de los cuadros; falta y pasa más fuertes
    const float lw = 0.05f, ly = 0.006f;
    b.box(Vec3(XR, ly, BACK / 2), Vec3(lw, ly, BACK / 2), PINK);
    for (float z = CUADRO; z < BACK; z += CUADRO) b.box(Vec3(XR - 0.25f, ly, z), Vec3(0.25f, ly, lw * 0.8f), PINK);
    b.box(Vec3(0, ly + 0.001f, FALTA_Z), Vec3(COURT_W / 2, ly, lw * 1.2f), PINK_RED);
    b.box(Vec3(0, ly + 0.001f, PASA_Z), Vec3(COURT_W / 2, ly, lw * 1.2f), PINK_RED);

    // ---------------------------------------------------------------- frontis
    // Muro de hormigón claro; el verde va de la chapa a la raya de arriba, enmarcado en rosa
    const float FX1 = XR + PIL_W;
    wallBlock(b, Vec3(XL - THICK, 0, -THICK), Vec3(FX1, WALL_TOP, 0), CONCRETE);
    b.box(Vec3((XL - THICK + FX1) / 2, WALL_TOP + 0.05f, -THICK / 2), Vec3((FX1 - XL + THICK) / 2 + 0.05f, 0.05f, THICK / 2 + 0.05f),
          CONCRETE_D);  // albardilla
    {
        const float z = 0.004f;
        const Vec3 n(0, 0, 1);
        // degradado: un poco más oscuro abajo, como el de la foto con la luz que entra por arriba
        b.mat(TEX_PLASTER, 4.0f);
        quadGrad(b, Vec3(XL, CHAPA_H, z), Vec3(XR, CHAPA_H, z), Vec3(XR, TOP_LINE, z), Vec3(XL, TOP_LINE, z), GREEN_LOW,
                 GREEN_LOW, GREEN, GREEN, n);
        b.mat(TEX_NONE);
        b.quad(Vec3(XL, CHAPA_H - 0.05f, z + 0.002f), Vec3(XR + 0.05f, CHAPA_H - 0.05f, z + 0.002f),
               Vec3(XR + 0.05f, CHAPA_H + 0.04f, z + 0.002f), Vec3(XL, CHAPA_H + 0.04f, z + 0.002f), PINK, n);
        b.quad(Vec3(XL, TOP_LINE - 0.04f, z + 0.002f), Vec3(XR + 0.05f, TOP_LINE - 0.04f, z + 0.002f),
               Vec3(XR + 0.05f, TOP_LINE + 0.05f, z + 0.002f), Vec3(XL, TOP_LINE + 0.05f, z + 0.002f), PINK, n);
        b.quad(Vec3(XR - 0.04f, CHAPA_H, z + 0.002f), Vec3(XR + 0.05f, CHAPA_H, z + 0.002f), Vec3(XR + 0.05f, TOP_LINE, z + 0.002f),
               Vec3(XR - 0.04f, TOP_LINE, z + 0.002f), PINK, n);
        // chapa: zócalo de hormigón algo más oscuro
        b.quad(Vec3(XL, 0, z), Vec3(XR, 0, z), Vec3(XR, CHAPA_H - 0.05f, z), Vec3(XL, CHAPA_H - 0.05f, z), CONCRETE_D, n);
        // pilastra: escudo (URTETA y 1997, en 2D: drawLabels)
        shield(b, XR + PIL_W * 0.5f, 6.6f, 1.5f, z);
    }

    // Entre la pilastra y el camino, un murete que cierra la contracancha
    wallBlock(b, Vec3(FX1, 0, -THICK), Vec3(XG, GROUND + 0.3f, 0), CONCRETE);
    b.box(Vec3((FX1 + XG) / 2, GROUND + 0.35f, -THICK / 2), Vec3((XG - FX1) / 2, 0.05f, THICK / 2 + 0.05f), CONCRETE_D);

    // ---------------------------------------------------------------- pared izquierda
    wallBlock(b, Vec3(XL - THICK, 0, 0), Vec3(XL, WALL_TOP, BACK), CONCRETE);
    b.box(Vec3(XL - THICK / 2, WALL_TOP + 0.05f, BACK / 2), Vec3(THICK / 2 + 0.05f, 0.05f, BACK / 2), CONCRETE_D);
    {
        const float x = XL + 0.004f;
        const Vec3 n(1, 0, 0);
        // verde hasta el suelo, más oscuro abajo y junto al frontis
        const int N = 8;
        b.mat(TEX_PLASTER, 4.0f);
        for (int i = 0; i < N; i++) {
            float z0 = BACK * i / N, z1 = BACK * (i + 1) / N;
            auto lo = [&](float z) { return shade(GREEN_LOW, 0.85f + 0.15f * clampv(z / 2.0f, 0.0f, 1.0f)); };
            auto hi = [&](float z) { return shade(GREEN, 0.9f + 0.1f * clampv(z / 2.0f, 0.0f, 1.0f)); };
            quadGrad(b, Vec3(x, 0, z1), Vec3(x, 0, z0), Vec3(x, TOP_LINE, z0), Vec3(x, TOP_LINE, z1), lo(z1), lo(z0), hi(z0),
                     hi(z1), n);
        }
        b.mat(TEX_NONE);
        b.quad(Vec3(x + 0.002f, TOP_LINE - 0.04f, BACK), Vec3(x + 0.002f, TOP_LINE - 0.04f, 0), Vec3(x + 0.002f, TOP_LINE + 0.05f, 0),
               Vec3(x + 0.002f, TOP_LINE + 0.05f, BACK), PINK, n);
        // postes de los cuadros: raya blanca y disco con el número (el número, en 2D: drawLabels)
        for (int k = 1; k * CUADRO < BACK - 0.5f; k++) {
            float z = k * CUADRO;
            bool rule = fabsf(z - FALTA_Z) < 0.01f || fabsf(z - PASA_Z) < 0.01f;
            Color c = rule ? PINK_RED : WHITE, ring = rule ? PINK_RED : rgba(0x8A, 0x96, 0x9E);
            b.box(Vec3(XL + 0.012f, POST_H / 2, z), Vec3(0.008f, POST_H / 2, 0.035f), c);
            Xf keep = b.xf;
            b.xf = Xf().translate(Vec3(XL + 0.006f, POST_H + POST_R * 0.8f, z)).rotateZ(-PI / 2);
            b.cylinder(Vec3(), POST_R + 0.025f, POST_R + 0.025f, 0.012f, ring, ring, 18, true);
            b.cylinder(Vec3(0, 0.012f, 0), POST_R, POST_R, 0.006f, WHITE, WHITE, 18, true);
            b.xf = keep;
        }
    }

    // ---------------------------------------------------------------- gradas del lado abierto
    // Escalones de hormigón con banco de madera en el borde; terminan antes del frontis y en el fondo
    const float GZ0 = court::Z0, GZ1 = BACK, SZ0 = court::STAIR_Z0, SZ1 = court::STAIR_Z1;  // SZ: escalerita en medio (como en la foto)
    for (int part = 0; part < 2; part++) {
        float z0 = part ? SZ1 : GZ0, z1 = part ? GZ1 : SZ0;
        for (int i = 0; i < TIERS; i++) {
            float x0 = XK + i * TIER_D, x1 = i == TIERS - 1 ? XG : x0 + TIER_D, h = (i + 1) * TIER_H;
            wallBlock(b, Vec3(x0, 0, z0), Vec3(x1, h, z1), i & 1 ? CONCRETE_D : CONCRETE);
            b.mat(TEX_PLANKS, 0.6f, true);  // tablas a lo largo del banco
            b.box(Vec3(x0 + 0.2f, h + 0.045f, (z0 + z1) / 2), Vec3(0.22f, 0.045f, (z1 - z0) / 2 - 0.05f), SEAT);
            b.mat(TEX_NONE);
        }
    }
    for (int s = 0; s < TIERS * 2; s++) {
        float h = (s + 1) * TIER_H / 2, x0 = XK + s * TIER_D / 2;
        wallBlock(b, Vec3(x0, 0, SZ0), Vec3(x0 + TIER_D / 2, h, SZ1), s & 1 ? CONCRETE : CONCRETE_D);
    }
    // junto al frontis: rampa/acera de hormigón hasta el camino
    wallBlock(b, Vec3(XK, 0, 0), Vec3(XG, GROUND * 0.5f, GZ0), CONCRETE_D);
    railing(b, Vec3(XG - 0.05f, GROUND, GZ0), Vec3(XG - 0.05f, GROUND, GZ1), 1.0f, true);
    railing(b, Vec3(XK + 0.05f, GROUND * 0.5f, 0.3f), Vec3(XK + 0.05f, GROUND * 0.5f, GZ0 - 0.1f), 0.9f, true);

    // ---------------------------------------------------------------- escalinata del fondo
    const float ZT = BACK + STEPS * STEP_D + 0.5f;  // arriba de la escalinata
    for (int s = 0; s < STEPS; s++) {
        float z0 = BACK + s * STEP_D, z1 = s == STEPS - 1 ? ZT : z0 + STEP_D, h = (s + 1) * GROUND / STEPS;
        wallBlock(b, Vec3(XL - THICK, 0, z0), Vec3(XK, h, z1), s & 1 ? CONCRETE : CONCRETE_D);
    }
    wallBlock(b, Vec3(XK, 0, BACK), Vec3(XG, GROUND, ZT), CONCRETE);
    railing(b, Vec3(XL - 0.3f, GROUND, ZT - 0.2f), Vec3(-1.4f, GROUND, ZT - 0.2f), 1.0f, true);
    railing(b, Vec3(1.4f, GROUND, ZT - 0.2f), Vec3(XG, GROUND, ZT - 0.2f), 1.0f, true);

    // ---------------------------------------------------------------- terreno alrededor
    {
        const float E = 60.0f;
        // camino de cemento detrás de las gradas y hierba
        b.mat(TEX_CONCRETE, 3.0f);
        quadGrad(b, Vec3(XG, GROUND, -E), Vec3(XG, GROUND, BACK + E), Vec3(XC + 1.8f, GROUND, BACK + E), Vec3(XC + 1.8f, GROUND, -E),
                 PATH, PATH, PATH, PATH, up);
        b.mat(TEX_LAWN, 3.5f);
        quadGrad(b, Vec3(XC + 1.8f, GROUND, -E), Vec3(XC + 1.8f, GROUND, BACK + E), Vec3(XC + E, GROUND, BACK + E),
                 Vec3(XC + E, GROUND, -E), GRASS, GRASS, GRASS_D, GRASS_D, up);
        quadGrad(b, Vec3(-E, GROUND, -E), Vec3(-E, GROUND, BACK + E), Vec3(XL - THICK, GROUND, BACK + E),
                 Vec3(XL - THICK, GROUND, -E), GRASS_D, GRASS_D, GRASS, GRASS, up);
        quadGrad(b, Vec3(XL - THICK, GROUND, ZT), Vec3(XL - THICK, GROUND, BACK + E), Vec3(XG, GROUND, BACK + E), Vec3(XG, GROUND, ZT),
                 GRASS, GRASS_D, GRASS_D, GRASS, up);
        quadGrad(b, Vec3(XL - THICK, GROUND, -E), Vec3(XL - THICK, GROUND, -THICK), Vec3(XG, GROUND, -THICK), Vec3(XG, GROUND, -E),
                 GRASS_D, GRASS, GRASS, GRASS_D, up);
        b.mat(TEX_NONE);
        // valla verde de malla en el borde del camino (postes y un larguero)
        for (float z = -6.0f; z < BACK + 8; z += 3.0f)
            b.box(Vec3(XC + 1.9f, GROUND + 1.1f, z), Vec3(0.03f, 1.1f, 0.03f), rgba(0x2E, 0x6A, 0x3E));
        b.box(Vec3(XC + 1.9f, GROUND + 2.15f, BACK / 2 + 1), Vec3(0.02f, 0.02f, BACK / 2 + 7), rgba(0x2E, 0x6A, 0x3E));
    }
    b.build(mesh_);

    // ---------------------------------------------------------------- cubierta (aparte: tiene mucha geometría)
    MeshBuilder r;
    auto roofY = [](float x) {  // superficie de abajo de la cubierta
        return x < ROOF_XM ? lerpf(EAVE_Y, RIDGE_Y, (x - ROOF_X0) / (ROOF_XM - ROOF_X0))
                           : lerpf(RIDGE_Y, EAVE_Y, (x - ROOF_XM) / (ROOF_X1 - ROOF_XM));
    };
    {
        // Tablas de madera por debajo (a lo largo de la pendiente) y teja por encima
        const float T = 0.35f;  // grueso
        r.mat(TEX_PLANKS, 2.0f);
        r.quad(Vec3(ROOF_X0, EAVE_Y, ROOF_Z0), Vec3(ROOF_XM, RIDGE_Y, ROOF_Z0), Vec3(ROOF_XM, RIDGE_Y, ROOF_Z1), Vec3(ROOF_X0, EAVE_Y, ROOF_Z1),
               WOOD, Vec3(0.3f, -1, 0));
        r.quad(Vec3(ROOF_XM, RIDGE_Y, ROOF_Z0), Vec3(ROOF_X1, EAVE_Y, ROOF_Z0), Vec3(ROOF_X1, EAVE_Y, ROOF_Z1), Vec3(ROOF_XM, RIDGE_Y, ROOF_Z1),
               WOOD, Vec3(-0.3f, -1, 0));
        r.mat(TEX_ROOF, 2.6f);
        r.quad(Vec3(ROOF_X0, EAVE_Y + T, ROOF_Z0), Vec3(ROOF_XM, RIDGE_Y + T, ROOF_Z0), Vec3(ROOF_XM, RIDGE_Y + T, ROOF_Z1),
               Vec3(ROOF_X0, EAVE_Y + T, ROOF_Z1), WHITE, Vec3(-0.3f, 1, 0));
        r.quad(Vec3(ROOF_XM, RIDGE_Y + T, ROOF_Z0), Vec3(ROOF_X1, EAVE_Y + T, ROOF_Z0), Vec3(ROOF_X1, EAVE_Y + T, ROOF_Z1),
               Vec3(ROOF_XM, RIDGE_Y + T, ROOF_Z1), shade(WHITE, 0.92f), Vec3(0.3f, 1, 0));
        r.mat(TEX_NONE);
        // cantos (tablas de remate) en los cuatro lados
        for (int e = 0; e < 2; e++) {
            float z = e ? ROOF_Z1 : ROOF_Z0;
            Vec3 n(0, 0, e ? 1.0f : -1.0f);
            r.quad(Vec3(ROOF_X0, EAVE_Y - 0.1f, z), Vec3(ROOF_XM, RIDGE_Y - 0.1f, z), Vec3(ROOF_XM, RIDGE_Y + T, z),
                   Vec3(ROOF_X0, EAVE_Y + T, z), WOOD_D, n);
            r.quad(Vec3(ROOF_XM, RIDGE_Y - 0.1f, z), Vec3(ROOF_X1, EAVE_Y - 0.1f, z), Vec3(ROOF_X1, EAVE_Y + T, z),
                   Vec3(ROOF_XM, RIDGE_Y + T, z), WOOD_D, n);
        }
        r.box(Vec3(ROOF_X0, EAVE_Y + T / 2 - 0.05f, (ROOF_Z0 + ROOF_Z1) / 2), Vec3(0.06f, T / 2 + 0.05f, (ROOF_Z1 - ROOF_Z0) / 2), WOOD_D);
        r.box(Vec3(ROOF_X1, EAVE_Y + T / 2 - 0.05f, (ROOF_Z0 + ROOF_Z1) / 2), Vec3(0.06f, T / 2 + 0.05f, (ROOF_Z1 - ROOF_Z0) / 2), WOOD_D);
        // correas a lo largo
        for (int k = 1; k < 8; k++) {
            float x = ROOF_X0 + (ROOF_X1 - ROOF_X0) * k / 8;
            r.box(Vec3(x, roofY(x) - 0.12f, (ROOF_Z0 + ROOF_Z1) / 2), Vec3(0.08f, 0.12f, (ROOF_Z1 - ROOF_Z0) / 2), WOOD_D);
        }
    }
    // Vigas curvas de madera laminada, apoyadas en la pared izquierda (con un pie de madera: rendija de luz) y en las
    // columnas blancas
    for (float z = ROOF_Z0 + 0.6f; z < ROOF_Z1; z += BEAM_STEP) {
        const int N = 14;
        const float A = XL - THICK / 2, B = XC;
        auto beamY = [&](float x) {  // arco: sube rápido desde los apoyos y se pega a la cubierta
            float t = (x - A) / (B - A);
            float foot = t < 0.5f ? roofY(A) - 0.5f : roofY(B) - 0.5f;
            return fminf(lerpf(foot, RIDGE_Y - 0.45f, sinf(PI * t)), roofY(x) - 0.36f);
        };
        for (int i = 0; i < N; i++) {
            float x0 = A + (B - A) * i / N, x1 = A + (B - A) * (i + 1) / N;
            Vec3 p0(x0, beamY(x0), z), p1(x1, beamY(x1), z);
            Vec3 d = p1 - p0;
            slab(r, (p0 + p1) * 0.5f, d.x, d.y, length(d) + 0.08f, 0.3f, 0.13f, BEAM);
        }
        // de la viga a la cubierta: montantes cortos
        for (int i = 1; i < 6; i++) {
            float x = A + (B - A) * i / 6, y0 = beamY(x) + 0.3f, y1 = roofY(x) - 0.2f;
            if (y1 > y0) r.box(Vec3(x, (y0 + y1) / 2, z), Vec3(0.07f, (y1 - y0) / 2, 0.08f), WOOD_D);
        }
        // pie sobre la pared izquierda (la rendija entre la pared y la cubierta)
        if (z < BACK) r.box(Vec3(A, (WALL_TOP + beamY(A)) / 2, z), Vec3(0.14f, (beamY(A) - WALL_TOP) / 2 + 0.1f, 0.14f), BEAM);
        // columna blanca redonda con su basa: malla aparte (en z = 0), una vez por viga, para poder desvanecerla
        if (!column_.valid()) {
            MeshBuilder c;
            c.cylinder(Vec3(XC, GROUND, 0), 0.3f, 0.3f, 0.35f, CONCRETE_D, CONCRETE_D, 14, true);
            c.cylinder(Vec3(XC, GROUND + 0.35f, 0), 0.22f, 0.21f, beamY(XC) - GROUND - 0.2f, WHITE, WHITE, 14, false);
            c.build(column_);
        }
    }
    // Farolas colgadas de las columnas, mirando a la cancha
    {
        MeshBuilder r;
        Vec3 arm(XC - 0.2f, 7.4f, 0);
        r.box(arm + Vec3(-0.45f, 0, 0), Vec3(0.45f, 0.03f, 0.03f), LAMP);
        Vec3 l = arm + Vec3(-0.85f, -0.5f, 0);
        r.box(l + Vec3(0, 0.35f, 0), Vec3(0.02f, 0.15f, 0.02f), LAMP);
        r.cylinder(l, 0.26f, 0.06f, 0.3f, LAMP, LAMP, 12, true);              // sombrerete
        r.sphere(l + Vec3(0, -0.12f, 0), Vec3(0.17f, 0.2f, 0.17f), rgba(0xFF, 0xF8, 0xE4), 10, 6);  // globo
        r.build(lamp_);
    }
    r.build(roof_);

    // ---------------------------------------------------------------- lejos: árboles, baserris y montes
    MeshBuilder f;
    unsigned ts = 17;
    // detrás de la pared izquierda (en alto: la cuesta de hierba de la foto)
    for (int i = 0; i < 9; i++) tree(f, Vec3(XL - 4.5f - rnd(ts) * 7, GROUND + 0.5f * rnd(ts), -4 + i * 5.0f + rnd(ts) * 2), 1.1f + rnd(ts) * 0.5f, ts);
    // detrás del camino de la derecha
    for (int i = 0; i < 10; i++) tree(f, Vec3(XC + 5.0f + rnd(ts) * 8, GROUND, -6 + i * 5.0f + rnd(ts) * 2), 1.0f + rnd(ts) * 0.6f, ts);
    // detrás del frontis
    for (int i = 0; i < 6; i++) tree(f, Vec3(XL + i * 3.6f + rnd(ts), GROUND, -5.5f - rnd(ts) * 5), 1.2f + rnd(ts) * 0.4f, ts);
    // al fondo (fuera de la línea de la cámara, que llega a z ≈ 42)
    for (int i = 0; i < 7; i++) tree(f, Vec3(XL - 2 + i * 3.4f, GROUND, BACK + 12 + rnd(ts) * 6), 1.2f + rnd(ts) * 0.5f, ts);
    // un par de baserris blancos a lo lejos
    for (int i = 0; i < 3; i++) {
        Vec3 c(XC + 26 + i * 7, GROUND, -10 + i * 16);
        f.box(c + Vec3(0, 3, 0), Vec3(4, 3, 3.5f), rgba(0xF6, 0xF2, 0xE8));
        slab(f, c + Vec3(-2, 6.8f, 0), 1, 0.45f, 4.8f, 0.15f, 4.0f, rgba(0xC8, 0x52, 0x38));
        slab(f, c + Vec3(2, 6.8f, 0), 1, -0.45f, 4.8f, 0.15f, 4.0f, rgba(0xB8, 0x48, 0x32));
        f.box(c + Vec3(-4.02f, 3.4f, 0), Vec3(0.02f, 0.6f, 1.6f), rgba(0x2E, 0x7A, 0x4A));
    }
    const Color hill = rgba(0x84, 0xD2, 0x58), hill2 = rgba(0x6C, 0xC0, 0x50);
    f.mat(TEX_LEAVES, 16.0f);
    for (int i = 0; i < 10; i++) {
        float a = -1.3f + i * 0.33f, rr = 120 + (i % 3) * 25;
        Vec3 c(sinf(a) * rr * 0.9f - 10, -2, -cosf(a) * rr * 0.6f + 10);
        f.cylinder(c, 40 + (i % 4) * 9, 6, 22 + (i % 3) * 10, i & 1 ? hill : hill2, hill, 10, false);
    }
    f.build(far_);

    // ---------------------------------------------------------------- público en las gradas
    numFans_ = 0;
    party_ = false;
    const int PER_TIER = MAX_CROWD / TIERS;
    for (int k = 0; k < MAX_CROWD; k++) {
        Fan& s = fans_[numFans_++];
        const int row = k % TIERS;
        const float step = (GZ1 - 4.0f) / PER_TIER;
        float z = 3.2f + (k / TIERS + (row & 1) * 0.5f) * step + frand(-0.3f, 0.3f) * step;
        if (z > court::STAIR_Z0 - 0.3f && z < court::STAIR_Z1 + 0.3f) z += z < (court::STAIR_Z0 + court::STAIR_Z1) / 2 ? -0.9f : 0.9f;  // la escalerita
        s.pos = Vec3(XK + row * TIER_D + 0.3f, (row + 1) * TIER_H + 0.06f, fminf(z, GZ1 - 0.5f));
        s.phase = frand(0, 6.28f);
        s.jump = s.jumpV = s.away = s.awayTo = 0;
        s.look = party::crowdLook(k / TIERS + row * 7);  // (cada grada, descolocada: los que se repiten no quedan en columna)
    }
}

void Fronton::party(float z) {
    party_ = true;
    for (int i = 0; i < numFans_; i++) fans_[i].pos.z = clampv(z + (fans_[i].pos.z - z) * tuning::PARTY_GATHER, 2.8f, BACK);
}

void Fronton::dodge(const Vec3& p) {
    for (int i = 0; i < numFans_; i++) {
        Fan& s = fans_[i];
        const float dz = s.pos.z - p.z;
        if (fabsf(s.pos.x - p.x) > 0.7f || fabsf(dz) > tuning::FAN_DODGE_R) continue;
        s.awayTo = (dz < 0 ? -tuning::FAN_DODGE_R : tuning::FAN_DODGE_R) - dz;
        if (s.jump <= 0 && fabsf(s.away) < 0.1f) s.jumpV = 2.0f;  // el susto
    }
}

void Fronton::update(float dt) {
    time_ += dt;
    cheerT_ = fmaxf(0.0f, cheerT_ - dt);
    clapT_ = fmaxf(0.0f, clapT_ - dt);
    for (int i = 0; i < numFans_; i++) {
        Fan& s = fans_[i];
        if (cheerT_ > 0 && s.jump <= 0 && frand() < dt * 2.5f) s.jumpV = frand(1.4f, 2.2f);
        s.away = approach(s.away, s.awayTo, 9, dt);
        s.awayTo = 0;  // (dodge lo repite mientras siga cerca)
        s.jumpV -= 9.0f * dt;
        s.jump = fmaxf(0.0f, s.jump + s.jumpV * dt);
        if (s.jump <= 0 && s.jumpV < 0) s.jumpV = 0;
    }
}

// Columnas y farolas. Con la cámara al otro lado de la fila (pelotas al lado abierto), las cercanas taparían la cancha:
// se desvanecen según lo cerca que estén
void Fronton::drawColumns(const Vec3& eye) {
    const float outside = smooth01((eye.x - (XC - tuning::COLUMN_FADE_IN)) / tuning::COLUMN_FADE_IN);
    int k = 0;
    for (float z = ROOF_Z0 + 0.6f; z < ROOF_Z1; z += BEAM_STEP, k++) {
        const float dx = eye.x - XC, dz = eye.z - z;
        const float nearK = 1.0f - smooth01((sqrtf(dx * dx + dz * dz) - tuning::COLUMN_HIDE_DIST) / tuning::COLUMN_FADE_DIST);
        const float a = 1.0f - outside * nearK;
        if (a < 0.02f) continue;
        if (a < 0.99f) {
            gfx::setBlend(true);
            gfx::setTint(withAlpha(0xFFFFFFFF, a));
        }
        gfx::drawMesh(column_, Xf().translate(Vec3(0, 0, z)));
        if (a < 0.99f) {
            gfx::setTint(0xFFFFFFFF);
            gfx::setBlend(false);
        }
        const float la = a * smooth01((sqrtf(dx * dx + dz * dz) - tuning::LAMP_HIDE_DIST) / tuning::LAMP_FADE_DIST);
        if (k % 2 == 0 || z >= BACK || la < 0.02f) continue;
        if (la < 0.99f) {
            gfx::setBlend(true);
            gfx::setTint(withAlpha(0xFFFFFFFF, la));
        }
        gfx::drawMesh(lamp_, Xf().translate(Vec3(0, 0, z)));
        if (la < 0.99f) {
            gfx::setTint(0xFFFFFFFF);
            gfx::setBlend(false);
        }
    }
}

void Fronton::warm() {
    for (int i = 0; i < numFans_; i++) characterCache(fans_[i].look);
}

void Fronton::draw() {
    gfx::drawMesh(far_, Xf());
    gfx::drawMesh(mesh_, Xf());
    gfx::drawMesh(roof_, Xf());
    const float yaw = -PI / 2;  // mirando a la cancha (-X)
    for (int i = 0; i < numFans_; i++) {
        Fan& s = fans_[i];
        if (!party::onScreen(s.pos + Vec3(0, 0, s.away))) continue;
        CharacterModel* m = characterCache(s.look);  // en cada frame (ver characterCache)
        if (!m) continue;
        CharacterPose p;
        if (party_) {
            party::fan(i * 7 / 3, time_, s.phase, s.pos, yaw, p);
            drawCharacter(*m, p);
            continue;
        }
        p.pos = s.pos + Vec3(0, s.jump, s.away);
        p.yaw = yaw + sinf(time_ * 0.9f + s.phase) * 0.14f;
        p.lean = sinf(time_ * 1.7f + s.phase) * 0.05f;
        p.side = sinf(time_ * 1.1f + s.phase * 1.7f) * 0.04f;
        p.squash = s.jump > 0.02f ? -0.08f : sinf(time_ * 2.2f + s.phase) * 0.015f;
        p.blink = fmodf(time_ + s.phase, 4.0f) < 0.12f;
        Xf root = Xf().translate(p.pos).rotateY(yaw);
        if (cheerT_ > 0 && s.jump > 0.02f) {
            p.handL = root.apply(Vec3(-0.3f, 1.3f, 0.05f));
            p.handR = root.apply(Vec3(0.3f, 1.3f, 0.05f));
        } else if (clapT_ > 0 || cheerT_ > 0) {
            float c = fabsf(sinf(time_ * 14.0f + s.phase)) * 0.1f;
            p.handL = root.apply(Vec3(-0.045f - c, 0.72f, 0.26f));
            p.handR = root.apply(Vec3(0.045f + c, 0.72f, 0.26f));
        } else {
            float sway = sinf(time_ * 1.3f + s.phase) * 0.02f;
            p.handL = root.apply(Vec3(-0.21f, 0.47f + sway, 0.04f));
            p.handR = root.apply(Vec3(0.21f, 0.47f - sway, 0.04f));
        }
        drawCharacter(*m, p);
    }
}

// Texto pegado a la pared: proyecta el punto y otro `h` metros más arriba para sacar el tamaño en pantalla
static void wallText(const char* t, const Vec3& p, float h, Color c, Color outline) {
    float sx, sy, tx, ty;
    if (!gfx::project(p, sx, sy) || !gfx::project(p + Vec3(0, h, 0), tx, ty)) return;
    float size = sy - ty;
    if (size < 5) return;
    font::draw(t, sx, sy - size * 0.55f, size, c, outline, ALIGN_CENTER);
}

void Fronton::drawLabels() {
    // Número en el disco de cada poste de la pared izquierda (raya k = cuadro k)
    char buf[8];
    for (int k = 1; k * CUADRO < BACK - 0.5f; k++) {
        snprintf(buf, sizeof(buf), "%d", k);
        wallText(buf, Vec3(XL + 0.03f, POST_H + POST_R * 0.8f, k * CUADRO), POST_R * 1.7f, rgba(0x30, 0x38, 0x40), WHITE);
    }
    // Pilastra del frontis: URTETA, el escudo (en 3D) y 1997
    wallText("URTETA", Vec3(XR + PIL_W * 0.5f, 7.85f, 0.02f), 0.55f, rgba(0xC8, 0x34, 0x44), CONCRETE);
    wallText("1997", Vec3(XR + PIL_W * 0.5f, 5.3f, 0.02f), 0.5f, rgba(0x50, 0x46, 0x3C), CONCRETE);
}
