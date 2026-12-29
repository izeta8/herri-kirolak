#include "game/party.h"
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/tuning.h"
#include "engine/ui.h"
#include "game/mii/mii.h"
#include "game/palette.h"
#include "game/world.h"

using namespace tuning;

namespace {

// Muslo y espinilla del cuerpo de Resort (m): cuánto baja la cadera al doblar las piernas
const float THIGH = 2.13f * MII_BODY_UNIT, SHIN = 1.75f * MII_BODY_UNIT;

float legDrop(float leg, float knee) { return THIGH * (1 - cosf(leg)) + SHIN * (1 - cosf(knee - leg)); }

// Paso de `a` a `b` rápido al empezar el tiempo y luego quieto (para que se marque el ritmo)
float snap(float a, float b, float phase) { return lerpf(a, b, smooth01(phase * 3.5f)); }

// Termina la postura: manos (en el espacio del personaje: +X su izquierda, +Z delante) y pies en el suelo
void finish(CharacterPose& p, const Vec3& feet, float hop, const Vec3& handL, const Vec3& handR) {
    const float drop = hop > 0.02f ? 0.0f : fminf(legDrop(p.legL, p.kneeL), legDrop(p.legR, p.kneeR));
    p.pos = feet + Vec3(0, hop - drop, 0);
    const Xf root = Xf().translate(p.pos).rotateY(p.yaw);
    p.handL = root.apply(handL);
    p.handR = root.apply(handR);
}

}  // namespace

namespace party {

void dance(int style, float t, const Vec3& feet, float yaw, CharacterPose& p) {
    const float b = t * PARTY_BEAT;       // tiempos
    const int n = (int)b;                 // en cuál estamos
    const float f = b - n;                // y por dónde va
    const float s = sinf(PI * b);         // de lado a lado, cada dos tiempos
    const float up = fabsf(s);            // un bote por tiempo
    const bool odd = n & 1;
    Vec3 l(0.3f, 0.7f, 0.12f), r(-0.3f, 0.7f, 0.12f);
    float hop = 0, step = 0;  // step: pasito de lado (m)
    p.yaw = yaw;
    p.headPitch = -0.12f;
    p.blink = fmodf(t + style * 0.7f, 3.4f) < 0.12f;
    p.legL = p.legR = 0.1f;
    p.kneeL = p.kneeR = 0.2f;
    switch (style % NUM_DANCES) {
        case 0: {  // aurresku: brazos en alto, patadas altas y, cada ocho tiempos, una vuelta en el aire
            const bool spin = n % 8 == 7;
            if (spin) {
                p.yaw += 2 * PI * smooth01(f);
                p.kneeL = p.kneeR = 0.9f;
                p.legL = p.legR = 0.5f;
                hop = up * 0.42f;
            } else {
                (odd ? p.legR : p.legL) = 0.1f + 1.55f * up;
                (odd ? p.kneeR : p.kneeL) = 0.15f;
                hop = up * 0.07f;
            }
            p.lean = -0.12f;
            l = Vec3(0.4f, 1.12f + 0.05f * up, 0.05f);
            r = Vec3(-0.4f, 1.12f + 0.05f * up, 0.05f);
            break;
        }
        case 1:  // fandangoa: manos arriba chascando los dedos, girándose a cada lado con saltitos
            p.yaw += 0.6f * s;
            p.side = -0.16f * s;
            hop = up * 0.12f;
            (odd ? p.kneeL : p.kneeR) = 0.2f + 1.0f * up;
            (odd ? p.legL : p.legR) = 0.1f + 0.5f * up;
            l = Vec3(0.34f - 0.06f * s, 1.3f + 0.07f * sinf(2 * PI * b), 0.12f);
            r = Vec3(-0.34f - 0.06f * s, 1.3f - 0.07f * sinf(2 * PI * b), 0.12f);
            break;
        case 2: {  // disko: el dedo al cielo y a la cadera contraria; a los ocho tiempos cambia de mano
            const bool left = (n / 8) & 1;
            const float k = odd ? snap(1, 0, f) : snap(0, 1, f), m = left ? 1.0f : -1.0f;
            const Vec3 point = lerpv(Vec3(-m * 0.2f, 0.5f, 0.3f), Vec3(m * 0.45f, 1.42f, 0.12f), k);
            const Vec3 hip(-m * 0.27f, 0.52f, 0.06f);
            l = left ? point : hip;
            r = left ? hip : point;
            step = m * lerpf(-0.16f, 0.16f, k);
            p.yaw += m * lerpf(-0.7f, 0.45f, k);
            p.side = m * lerpf(-0.24f, 0.22f, k);
            hop = 0.05f * sinf(2 * PI * f) * (f < 0.5f);
            p.headPitch = lerpf(0.1f, -0.35f, k);
            p.kneeL = 0.15f + 0.8f * (left ? 1 - k : k);
            p.kneeR = 0.15f + 0.8f * (left ? k : 1 - k);
            p.legL = p.kneeL * 0.5f;
            p.legR = p.kneeR * 0.5f;
            break;
        }
        case 3: {  // twist: agachándose y subiendo mientras gira la cintura
            const float low = 0.5f - 0.5f * cosf(PI * b / 4), w = sinf(2 * PI * b);
            p.yaw += 0.55f * w;
            p.lean = 0.05f + 0.15f * low;
            p.legL = p.legR = 0.25f + 0.55f * low;
            p.kneeL = p.kneeR = 0.5f + 1.1f * low;
            l = Vec3(0.34f, 0.72f - 0.1f * w, 0.2f + 0.16f * w);
            r = Vec3(-0.34f, 0.72f + 0.1f * w, 0.2f - 0.16f * w);
            break;
        }
        case 4: {  // robota: posturas cuadradas, una por tiempo, a golpes
            static const float Y[4][2] = {{1.2f, 0.5f}, {0.8f, 0.8f}, {0.5f, 1.2f}, {1.2f, 1.2f}};
            static const float TURN[4] = {-0.45f, 0.0f, 0.45f, 0.0f};
            const int a = (n + 3) % 4, c = n % 4;
            const float k = clampv(f * 6.0f, 0.0f, 1.0f);
            l = Vec3(0.42f, lerpf(Y[a][0], Y[c][0], k), c == 1 ? 0.3f * k : 0.1f);
            r = Vec3(-0.42f, lerpf(Y[a][1], Y[c][1], k), c == 1 ? 0.3f * k : 0.1f);
            p.yaw += lerpf(TURN[a], TURN[c], k);
            p.side = lerpf(TURN[a], TURN[c], k) * 0.3f;
            p.kneeL = p.kneeR = 0.1f + 0.35f * (1 - k);
            break;
        }
        case 5:  // rock: la guitarra en el aire y cabezazos
            p.lean = -0.35f + 0.55f * up;
            p.yaw += 0.25f + 0.35f * s;
            p.side = 0.14f * s;
            p.headPitch = -0.25f + 0.7f * up;
            step = 0.12f * s;
            l = Vec3(0.44f, 0.84f + 0.04f * s, 0.24f);
            r = Vec3(-0.1f, 0.56f + 0.14f * sinf(2 * PI * b), 0.3f);
            (odd ? p.legR : p.legL) = 0.1f + 0.8f * up;
            (odd ? p.kneeR : p.kneeL) = 0.2f + 0.6f * up;
            hop = up * (n % 8 == 7 ? 0.38f : 0.06f);
            break;
        case 6: {  // jauziak: saltos con los puños arriba, y una vuelta entera cada cuatro
            hop = up * 0.32f;
            if (n % 4 == 3) p.yaw += 2 * PI * smooth01(f);
            p.legL = p.legR = 0.15f + 0.55f * up;
            p.kneeL = p.kneeR = 0.3f + 1.0f * up;
            p.squash = up > 0.2f ? -0.05f : 0.08f;
            l = Vec3(0.32f, 1.05f + 0.4f * up, 0.1f);
            r = Vec3(-0.32f, 1.05f + 0.4f * up, 0.1f);
            break;
        }
        default: {  // indartsua: saca músculo a un lado y al otro, como un harrijasotzaile
            const float k = odd ? snap(-1, 1, f) : snap(1, -1, f);
            p.side = 0.2f * k;
            p.yaw += 0.35f * k;
            p.kneeL = k > 0 ? 0.55f : 0.12f;
            p.kneeR = k > 0 ? 0.12f : 0.55f;
            p.legL = p.kneeL * 0.6f;
            p.legR = p.kneeR * 0.6f;
            l = Vec3(0.42f, 0.88f + 0.34f * k, 0.1f);
            r = Vec3(-0.42f, 0.88f - 0.34f * k, 0.1f);
            break;
        }
    }
    finish(p, feet + Vec3(cosf(yaw), 0, -sinf(yaw)) * step, hop, l, r);
}

void lament(int style, float t, const Vec3& feet, float yaw, CharacterPose& p) {
    const float sigh = 0.5f + 0.5f * sinf(t * 1.6f + style);
    Vec3 l(0.22f, 0.45f, 0.08f), r(-0.22f, 0.45f, 0.08f);
    p.yaw = yaw;
    p.lean = 0.2f + 0.05f * sigh;
    p.headPitch = 0.3f;
    p.squash = 0.03f * sigh;
    p.legL = p.legR = 0.08f;
    p.kneeL = p.kneeR = 0.18f;
    p.blink = fmodf(t + style * 0.9f, 2.6f) < 0.5f;  // parpadeos largos, de pena
    switch (style % NUM_SADS) {
        case 0:  // llora con las manos en la cara
            p.squash += 0.02f * sinf(t * 17.0f);
            p.lean += 0.05f;
            l = Vec3(0.12f, 0.98f + 0.015f * sinf(t * 17.0f), 0.36f);
            r = Vec3(-0.12f, 0.98f + 0.015f * sinf(t * 17.0f), 0.36f);
            break;
        case 1:  // que no, que no: niega despacio con los brazos caídos
            p.yaw += 0.35f * sinf(t * 2.6f);
            break;
        case 2: {  // da pataditas al suelo
            const float k = fmaxf(0.0f, sinf(t * 2.4f));
            p.legR = 0.08f + 0.6f * k * k;
            p.yaw += 0.35f;
            l = Vec3(0.16f, 0.5f, -0.2f);
            r = Vec3(-0.16f, 0.5f, -0.2f);
            break;
        }
        default:  // las manos en las rodillas, sin aire
            p.lean = 0.5f + 0.08f * sigh;
            p.headPitch = 0.05f;
            p.legL = p.legR = 0.4f;
            p.kneeL = p.kneeR = 0.8f;
            l = Vec3(0.17f, 0.42f, 0.32f);
            r = Vec3(-0.17f, 0.42f, 0.32f);
            break;
    }
    finish(p, feet, 0, l, r);
}

void fan(int style, float t, float phase, const Vec3& feet, float yaw, CharacterPose& p) {
    const float b = t * PARTY_BEAT + phase * 0.03f;  // casi a la vez: el poco desfase evita que parezcan clones
    const float s = sinf(PI * b), up = fabsf(s);
    float hop = up * 0.1f;
    Vec3 l(0.3f, 1.25f, 0.05f), r(-0.3f, 1.25f, 0.05f);
    p.yaw = yaw;
    p.blink = fmodf(t + phase, 4.0f) < 0.12f;
    switch (style % NUM_FAN_DANCES) {
        case 0:  // a saltos con las manos arriba
            hop = up * 0.3f;
            l.y = r.y = 1.1f + 0.25f * up;
            break;
        case 1:  // olas: los brazos de un lado a otro
            p.side = 0.3f * s;
            l = Vec3(0.26f + 0.2f * s, 1.28f, 0.05f);
            r = Vec3(-0.26f + 0.2f * s, 1.28f, 0.05f);
            break;
        case 2: {  // palmas por encima de la cabeza
            const float c = 0.05f + 0.2f * up;
            hop = up * 0.16f;
            l = Vec3(c, 1.4f, 0.12f);
            r = Vec3(-c, 1.4f, 0.12f);
            break;
        }
        default:  // meneo: gira el cuerpo con los puños a los lados
            p.yaw += 0.5f * s;
            p.side = -0.15f * s;
            l = Vec3(0.32f, 0.8f + 0.15f * s, 0.2f);
            r = Vec3(-0.32f, 0.8f - 0.15f * s, 0.2f);
            break;
    }
    p.squash = hop > 0.05f ? -0.06f : 0.05f;
    p.pos = feet + Vec3(0, hop, 0);
    const Xf root = Xf().translate(p.pos).rotateY(p.yaw);
    p.handL = root.apply(r);  // el público lleva las manos al revés que los jugadores (ver body.cpp)
    p.handR = root.apply(l);
}

Appearance crowdLook(int k) {
    k %= CROWD_LOOKS;
    Appearance a;
    a.color = (u8)((k * 5 + 1) % NUM_COLORS);
    a.skin = (u8)(k % 3);
    a.hair = (u8)((k * 3) % NUM_HAIRS);
    a.style = (u8)((k * 7) % NUM_HAIR_STYLES);
    a.txapela = (k % 4) == 0;
    a.casual = 1;
    // Con Miis en la consola, el público son esos Miis (repetidos si hay pocos)
    if (mii::userCount() > 0) a.user = (s8)((k * 7 + 3) % mii::userCount());
    return a;
}

bool onScreen(const Vec3& feet) {
    float x0, y0, x1, y1;
    const bool a = gfx::project(feet, x0, y0), b = gfx::project(feet + Vec3(0, 1.8f, 0), x1, y1);
    if (!a && !b) return false;
    if (!a || !b) return true;  // a caballo del plano de la cámara: por si acaso, se dibuja
    const float m = fabsf(y0 - y1) * 0.5f + 8;  // medio cuerpo de margen
    return fmaxf(x0, x1) > -m && fminf(x0, x1) < gfx::screenW() + m && y0 > -m && y1 < gfx::SCREEN_H + m;
}

}  // namespace party

void Victory::begin(const Vec3& center, float yaw) {
    center_ = center;
    yaw_ = yaw;
    n_ = 0;
}

void Victory::add(const Appearance& look, bool winner) {
    if (n_ >= MAXD) return;
    Dancer& d = d_[n_++];
    d.look = look;
    d.look.mood = winner ? 1 : 2;
    d.winner = winner;
}

Vec3 Victory::local(float right, float up, float front) const {
    // Vistos desde la cámara, que los mira de frente: su derecha en pantalla es la izquierda de ellos
    const Vec3 f(sinf(yaw_), 0, cosf(yaw_)), rt(cosf(yaw_), 0, -sinf(yaw_));
    return center_ + rt * right + f * front + Vec3(0, up, 0);
}

void Victory::start() {
    // Los ganadores delante y en medio; los demás detrás, asomando por los lados
    static const float BACK[4][3] = {{0, 0, 0}, {1.15f, 0, 0}, {-1.25f, 1.25f, 0}, {-1.15f, 1.25f, -2.15f}};
    int wins = 0, w = 0, l = 0;
    for (int i = 0; i < n_; i++) wins += d_[i].winner;
    const int losers = n_ - wins;
    for (int i = 0; i < n_; i++) {
        Dancer& d = d_[i];
        if (d.winner) {
            d.pos = local((w++ - (wins - 1) * 0.5f) * PARTY_WIN_GAP, 0, 0);
        } else {
            const float x = BACK[clampv(losers, 0, 3)][l > 2 ? 2 : l];
            d.pos = local(wins > 1 ? x * 1.35f : x, 0, -PARTY_BACK);
            l++;
        }
        // Cada uno tiene su baile (siempre el mismo); si dos ganadores coinciden, el segundo coge el siguiente
        const Appearance& a = d.look;
        const int styles = d.winner ? party::NUM_DANCES : party::NUM_SADS;
        d.style = (a.user >= 0 ? a.user * 3 + 2 : a.color + a.hair * 3 + a.style * 5) % styles;
        for (int tries = 0; tries < styles; tries++) {
            bool taken = false;
            for (int j = 0; j < i; j++) taken |= d_[j].winner == d.winner && d_[j].style == d.style;
            if (!taken) break;
            d.style = (d.style + 1) % styles;
        }
        characterCache(d.look);  // ya, con la pantalla en negro: al construirlo hay un parón
    }
    t_ = side_ = clapT_ = 0;
    on_ = true;
    resultsOn_ = false;
    audio::play(SFX_CHEER, 0.7f);
}

void Victory::update(float dt) {
    if (!on_) return;
    t_ += dt;
    side_ = approach(side_, resultsOn_ ? 1.0f : 0.0f, 7, dt);
    clapT_ += dt;
    if (clapT_ > PARTY_CLAP_EVERY) {  // el público no se calla mientras dure la fiesta
        clapT_ = 0;
        audio::play(frand() < 0.35f ? SFX_CHEER : SFX_CLAP, resultsOn_ ? 0.12f : 0.25f);
    }
}

float Victory::cut() const { return on_ ? 1.0f - smooth01((t_ - 0.08f) / 0.35f) : 0; }

void Victory::camera(Camera& cam) const {
    // Empieza de cerca, a la altura de los ganadores, y se abre hasta que se ve a todos y la grada; luego, un vaivén suave
    const float k = smooth01(t_ / PARTY_OPEN_T);
    const float dist = lerpf(PARTY_CAM_NEAR, PARTY_CAM_FAR, k) + PARTY_PANEL_BACK * side_;
    const float sway = sinf(t_ * 0.35f) * 0.5f * k;
    const float right = PARTY_PANEL_SHIFT * side_;
    cam.eye = local(right + sway + (1 - k) * 0.9f, lerpf(0.75f, 1.7f, k), dist);
    cam.target = local(right, lerpf(0.95f, 1.2f, k), 0);
    cam.fov = PARTY_FOV;
}

void Victory::draw(World& world) {
    for (int i = 0; i < n_; i++) world.drawShadow(d_[i].pos, 0.36f, 0.36f);
    for (int i = 0; i < n_; i++) {
        CharacterModel* m = characterCache(d_[i].look);
        if (!m) continue;
        CharacterPose p;
        if (d_[i].winner) party::dance(d_[i].style, t_, d_[i].pos, yaw_, p);
        else party::lament(d_[i].style, t_, d_[i].pos, yaw_, p);
        drawCharacter(*m, p);
    }
}

void Victory::drawTitle(const char* text) const {
    const float k = clampv((t_ - 0.5f) / 0.35f, 0.0f, 1.0f);
    ui::banner(text, nullptr, 62, smooth01(k * 2), font::fit(text, 48, gfx::screenW() - 90) / 48 * easeOutBack(k), UI_GOLD);
}

void Victory::drawConfetti() {
    static const Color C[5] = {rgba(0xE8, 0x2A, 0x2A), rgba(0x2C, 0xB0, 0x48), UI_WHITE, rgba(0xFF, 0xC8, 0x20), rgba(0x2C, 0x8C, 0xF0)};
    const float W = gfx::screenW(), a = 1.0f - smooth01((t_ - PARTY_CONFETTI_T + 2.0f) / 2.0f);
    if (a <= 0) return;
    for (int i = 0; i < PARTY_CONFETTI; i++) {
        // Cada papelito, su sitio y su velocidad (de su número): caen, se mecen y se dan la vuelta
        const float u = fmodf(i * 0.6180340f, 1.0f), v = fmodf(i * 0.7548777f, 1.0f), q = fmodf(i * 0.5698403f, 1.0f);
        const float y = fmodf(v * 520.0f + t_ * (70 + 70 * q), 520.0f) - 20;
        if (y > t_ * 400 - 20) continue;  // al principio entran desde arriba
        const float x = u * W + sinf(t_ * (1.2f + q) + i) * 18;
        const float w = (5 + 4 * q) * fabsf(cosf(t_ * (3 + 3 * u) + i)) + 1, h = 6 + 4 * u;
        gfx::rect(x - w / 2, y, w, h, withAlpha(C[i % 5], a));
    }
}
