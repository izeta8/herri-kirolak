#include "games/pala/ball.h"
#include "engine/tuning.h"
#include "games/pala/court.h"

using namespace tuning;

static const float SUBSTEP = 1.0f / 240;

int Ball::step(float dt, BallEvent* ev, int maxEv) {
    acc += dt;
    const int steps = (int)floorf(acc / SUBSTEP + 0.5f);
    acc -= steps * SUBSTEP;
    return stepN(steps, ev, maxEv);
}

int Ball::stepN(int steps, BallEvent* ev, int maxEv) {
    int n = 0;
    auto add = [&](BallEventType t, bool first) {
        if (n < maxEv) ev[n++] = {t, pos, first, bounces, needFrontis};
    };
    const float XL = -COURT_W / 2, BACK = COURT_LEN + 4.0f;
    const float h = SUBSTEP;
    for (int s = 0; s < steps; s++) {
        vel.y -= BALL_G * h;
        const Vec3 was = pos;
        pos += vel * h;
        float ground = court::floorY(pos.x, pos.z);
        if (ground > 0) {
            // La grada: por debajo del borde de un escalón, rebota en el canto; por encima, bota en él
            const float from = court::floorY(was.x, was.z);
            if (ground > from && pos.y < ground - 0.12f) {
                if (court::floorY(pos.x, was.z) > from) pos.x = was.x, vel.x = -vel.x * WALL_E;
                else pos.z = was.z, vel.z = -vel.z * WALL_E;
                ground = from;
                add(BE_WALL, false);
            }
        }
        if (rolling && pos.y > ground + BALL_R + 0.03f) rolling = false;  // rodando, cae de un escalón
        if (pos.y < ground + BALL_R && vel.y <= 0) {
            pos.y = ground + BALL_R;
            if (!rolling) {
                vel.y = -vel.y * FLOOR_E;
                vel.x *= FLOOR_F;
                vel.z *= FLOOR_F;
                if (vel.y < 0.4f) {  // ya no bota: rueda (y cuenta como bote, si no el tanto no acabaría)
                    vel.y = 0;
                    rolling = true;
                }
                if (!needFrontis) bounces++;
                add(BE_FLOOR, false);
                // Si ya rueda en el primer bote, está muerta: es como el segundo bote
                if (rolling && !needFrontis && bounces == 1) {
                    bounces = 2;
                    add(BE_FLOOR, false);
                }
            } else {
                vel.y = 0;
                float k = fmaxf(0.0f, 1.0f - 1.5f * h);  // rozamiento al rodar
                vel.x *= k;
                vel.z *= k;
            }
        }
        if (pos.z < BALL_R && vel.z < 0) {
            pos.z = BALL_R;
            vel.z = -vel.z * FRONTIS_E;
            vel.x *= FRONTIS_F;
            vel.y *= FRONTIS_F;
            add(BE_FRONTIS, needFrontis);
            if (needFrontis) {
                needFrontis = false;
                bounces = 0;
            }
        }
        if (pos.x < XL + BALL_R && vel.x < 0) {
            pos.x = XL + BALL_R;
            vel.x = -vel.x * WALL_E;
            add(BE_WALL, false);
        }
        if (pos.z > BACK - BALL_R && vel.z > 0) {
            pos.z = BACK - BALL_R;
            vel.z = -vel.z * WALL_E;
            add(BE_BACK, false);
        }
    }
    return n;
}

void BallPath::predict(const Ball& b, float seconds, float sinceBounce) {
    Ball c = b;
    n = 0;
    landing = -1;
    int steps = clampv((int)(seconds / DT), 1, MAX);
    BallEvent ev[4];
    float since = sinceBounce;
    for (int i = 0; i < steps; i++) {
        int k = c.step(DT, ev, 4);
        since += DT;
        for (int e = 0; e < k; e++) {
            if (ev[e].type == BE_FLOOR || ev[e].type == BE_FRONTIS) since = 0;
            if (ev[e].type == BE_FLOOR && landing < 0 && !c.needFrontis && !c.drop && ev[e].bounces == 1) landing = i, land = ev[e].at;
        }
        p[n] = c.pos;
        ok[n] = c.hittable();
        bnc[n] = (unsigned char)clampv(c.bounces, 0, 9);
        sinceB[n] = since;
        n++;
    }
}
