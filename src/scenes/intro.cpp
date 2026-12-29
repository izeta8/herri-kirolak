#include "scenes/intro.h"
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/save.h"
#include "engine/tuning.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/text.h"
#include "game/world.h"
#include "scenes/scenes.h"

using namespace tuning;

namespace {
// Pulsos en los que empieza cada plano
const float SHOT[] = {-99, 8, 16, 24, 32, 33, 34, 35};
const int SHOTS = sizeof(SHOT) / sizeof(SHOT[0]);
const float CHOPS[] = {8, 10, 12, 14, 32, 35.5f};   // el hacha llega a la madera
const float CHOP_LEAD = 0.13f + 1.0f / 60;           // s que tarda en bajar (SWING_TIME de aizkolari.cpp)
struct Stroke { float beat; int who; };
const Stroke STROKES[] = {{16.5f, 0}, {20.5f, 1}, {33.3f, 0}};  // golpes de pala
const float STROKE_LEAD = 0.3f, STROKE_Y = 1.0f;     // s de preparación; altura de la pelota
const Vec3 PALA_AT[2] = {Vec3(1.6f, 0, 13.5f), Vec3(-1.6f, 0, 15.0f)};
const float BAR_H = 46;                              // bandas negras de cine

int shotAt(float beat) {
    int s = 0;
    while (s + 1 < SHOTS && beat >= SHOT[s + 1]) s++;
    return s;
}
Vec3 mix(const Vec3& a, const Vec3& b, float k) { return a + (b - a) * k; }
Vec3 strokeBall(int who) { return PALA_AT[who] + Vec3(SWEET_DIST, STROKE_Y, -0.15f); }
}  // namespace

Intro::Intro() {
    fronton_.build();
    chips_.init();
    log_.reset();
    const Profile* pr = save::data().profiles;
    aizk_.setup(Appearance::from(pr[0]), &log_);
    aizk_.setReady();
    for (int i = 0; i < 2; i++) {
        Appearance look = Appearance::from(pr[1 + i]);
        look.txapela = 1;
        plaza_[i].setup(look);
        plaza_[i].pos = Vec3(i ? 1.7f : -1.7f, 0, 1.15f);
        plaza_[i].face(i ? -0.22f : 0.22f);
        court_[i].setup(look);
        court_[i].pos = PALA_AT[i];
    }
    MeshBuilder b;
    b.sphere(Vec3(), Vec3(1, 1, 1), rgba(0xF6, 0xF4, 0xEC), 14, 10);
    b.build(ballMesh_);
    // Todo hecho antes de que suene la canción: un parón a mitad se notaría en el corte
    sharedWorld().warm();
    fronton_.warm();
}

void Intro::update(float t, float dt) {
    time_ += dt;
    prev_ = beat_;
    beat_ = (t - INTRO_BEAT0) / INTRO_BEAT;
    auto crossed = [&](float beat, float lead) { const float b = beat - lead / INTRO_BEAT; return prev_ < b && beat_ >= b; };
    for (int k = 0; k < (int)(sizeof(CHOPS) / sizeof(CHOPS[0])); k++)
        if (crossed(CHOPS[k], CHOP_LEAD)) aizk_.chop(0.9f, k & 1 ? -1.0f : 1.0f);
    for (const Stroke& s : STROKES)
        if (crossed(s.beat, STROKE_LEAD)) court_[s.who].swing(1, STROKE_Y, STROKE_LEAD, 1.0f);
    aizk_.update(dt);
    if (aizk_.impact()) {
        log_.addDepth(0, LOG_RADIUS * 0.13f);
        chips_.spawn(log_.impactPoint(0, 0), Vec3(0, 0, 1), 9, 1.0f);
        audio::play(SFX_CHOP, 0.35f);
    }
    for (const Stroke& s : STROKES)
        if (crossed(s.beat, 0)) audio::play(SFX_PALA, 0.4f);
    if (crossed(18.5f, 0) || crossed(22.5f, 0)) audio::play(SFX_FRONTIS, 0.3f);
    if (crossed(33.0f, 0)) fronton_.cheer(3.0f);
    log_.update(dt);
    chips_.update(dt);
    for (Pelotari& p : plaza_) p.prepare(1, 1.0f, 0.6f), p.update(dt);
    for (int i = 0; i < 2; i++) {
        // Con la pala atrás desde un pulso antes de darle
        float ready = 0;
        for (const Stroke& s : STROKES)
            if (s.who == i && beat_ < s.beat && beat_ > s.beat - 2) ready = 1;
        court_[i].prepare(1, STROKE_Y, ready);
        court_[i].update(dt);
    }
    sharedWorld().update(dt);
    fronton_.update(dt);
}

// La pelota va y viene con la música: pala, frontis dos pulsos después, y a la pala del otro otros dos después
Intro::Ball Intro::ball() const {
    if (beat_ >= 33.0f) {  // el golpe suelto del redoble
        const float k = beat_ - 33.3f;
        return {strokeBall(0) + (k < 0 ? Vec3(-1.0f, 1.0f, -9.0f) * -k : Vec3(-1.0f, 2.2f, -13.0f) * k), true};
    }
    const Vec3 wall[2] = {Vec3(0.6f, 3.4f, BALL_DRAW_R), Vec3(-0.6f, 3.6f, BALL_DRAW_R)};
    const float b = beat_ - 16.5f;
    if (b >= 0 && b < 2) return {mix(strokeBall(0), wall[0], b / 2) + Vec3(0, 1.2f * b * (2 - b), 0), true};
    if (b >= 4 && b < 6) return {mix(strokeBall(1), wall[1], (b - 4) / 2) + Vec3(0, 1.2f * (b - 4) * (6 - b), 0), true};
    // De vuelta: bota a dos tercios del camino y sube hasta la pala. Antes del primer golpe ya viene
    const float r = b < 0 ? b + 2 + 2 : b;
    const int leg = b < 0 ? 0 : b < 4 ? 1 : 0;
    const float k = (b < 4 ? r - 2 : b - 6) / 2;
    if (k < 0 || k > 1) return {Vec3(), false};
    const Vec3 from = wall[1 - leg], to = strokeBall(leg);
    Vec3 p = mix(from, to, k);
    const float K = 0.66f;
    p.y = k < K ? lerpf(from.y, BALL_DRAW_R, (k / K) * (k / K)) : BALL_DRAW_R + (to.y - BALL_DRAW_R) * sinf((k - K) / (1 - K) * PI * 0.5f);
    return {p, true};
}

void Intro::drawPlaza(const Vec3& eye, const Vec3& target, float fov, bool players) {
    World& w = sharedWorld();
    Camera cam;
    cam.eye = eye;
    cam.target = target;
    cam.fov = fov;
    gfx::begin2D();
    w.drawSky();
    gfx::begin3D(cam);
    w.setCameraHide(cam.eye, false);
    w.draw();
    w.drawShadow(log_.pos, LOG_LENGTH * 0.55f, LOG_RADIUS * 1.6f);
    if (players)
        for (Pelotari& p : plaza_) w.drawShadow(p.pos, 0.38f, 0.38f);
    log_.draw();
    aizk_.draw();
    if (players)
        for (Pelotari& p : plaza_) p.draw();
    chips_.draw();
}

void Intro::drawFronton(const Vec3& eye, const Vec3& target, float fov) {
    World& w = sharedWorld();
    Camera cam;
    cam.eye = eye;
    cam.target = target;
    cam.fov = fov;
    gfx::begin2D();
    w.drawSky();
    gfx::begin3D(cam);
    gfx::setFog(true, 70.0f, 260.0f, World::HORIZON);
    fronton_.draw();
    fronton_.drawColumns(cam.eye);
    gfx::setFog(false);
    w.drawClouds();
    const Ball b = ball();
    for (Pelotari& p : court_) w.drawShadow(p.pos, 0.36f, 0.36f);
    if (b.live) w.drawShadow(Vec3(b.pos.x, 0, b.pos.z), 0.12f, 0.12f);
    for (Pelotari& p : court_) p.draw();
    if (b.live) gfx::drawMesh(ballMesh_, Xf().translate(b.pos).scale(BALL_DRAW_R));
    fronton_.drawLabels();
}

void Intro::draw() {
    if (time_ == 0) {
        // Aún no suena: se pinta todo una vez, debajo del primer plano, para que lo que se crea al dibujarse ya esté hecho
        drawFronton(Vec3(3.3f, 0.9f, 17.6f), Vec3(0, 1.5f, 8), 44);
        gfx::clearDepth();
        drawPlaza(Vec3(0, 1, 6), Vec3(0, 1.2f, 0), 44, true);
        gfx::clearDepth();
    }
    const int s = shotAt(beat_);
    const float from = s ? SHOT[s] : 0, to = s + 1 < SHOTS ? SHOT[s + 1] : INTRO_DROP_BEAT;
    const float k = clampv((beat_ - from) / (to - from), 0.0f, 1.0f), e = smooth01(k);
    switch (s) {
        case 0:  // la plaza: de la torre de la iglesia baja hasta el tronco, con el aizkolari esperando
            drawPlaza(mix(Vec3(4.5f, 7.5f, 13.0f), Vec3(1.6f, 1.6f, 7.0f), e), mix(Vec3(-2, 9.5f, -20), Vec3(0, 1.3f, 0), e), 46, false);
            break;
        case 1:  // el hacha de cerca, dando la vuelta: cae cada dos pulsos
            drawPlaza(mix(Vec3(2.5f, 0.7f, 2.6f), Vec3(-1.5f, 1.0f, 3.2f), k), Vec3(0, 1.12f, 0), 44, false);
            break;
        case 2:  // el frontón: la pelota va y viene
            drawFronton(mix(Vec3(3.3f, 0.9f, 17.6f), Vec3(1.0f, 1.5f, 18.6f), k), mix(Vec3(0.3f, 1.5f, 8), Vec3(0.0f, 1.6f, 8), k), 44);
            break;
        case 3: {  // los tres, cara a cara
            const float x = lerpf(-2.1f, 2.1f, k);
            drawPlaza(Vec3(x * 1.15f, 0.95f, 3.3f), Vec3(x * 0.85f, 1.05f + 0.45f * (1 - fabsf(x) / 2.1f), 0.6f), 36, true);
            break;
        }
        case 4: drawPlaza(Vec3(0.75f - 0.1f * k, 0.55f, 1.35f), Vec3(0, 0.42f, 0), 40, false); break;
        case 5: drawFronton(Vec3(3.6f, 0.9f, 11.6f - 0.2f * k), Vec3(1.7f, 1.0f, 13.4f), 42); break;
        case 6: drawFronton(Vec3(5.6f, 2.0f, 8.4f + 0.4f * k), Vec3(12.0f, 1.9f, 11.5f), 46); break;
        default: drawPlaza(Vec3(0.5f, 0.35f, 2.9f - 0.4f * k), Vec3(0, 1.35f, 0), 50, false); break;
    }
    gfx::begin2D();
    const float W = gfx::screenW();
    if (s > 0) {  // un destello corto en cada corte
        const float since = (beat_ - from) * INTRO_BEAT;
        if (since < 0.14f) ui::fade(0.5f * (1 - since / 0.14f), UI_WHITE);
    }
    gfx::rect(0, 0, W, BAR_H, rgba(0, 0, 0));
    gfx::rect(0, 480 - BAR_H, W, BAR_H, rgba(0, 0, 0));
    const float tw = font::width(txt::SKIP, 20);
    ui::buttonIcon(W - 40 - tw - 20, 480 - BAR_H / 2, "A", 12);
    font::plain(txt::SKIP, W - 40 - tw, 480 - BAR_H / 2 - 11, 20, UI_WHITE);
}
