#include "scenes/dev.h"
#include <stdio.h>
#include <stdlib.h>
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/telemetry.h"
#include "scenes/scenes.h"

// START_SCENE: 0 título, 1 menú, 2 preparar partida, 3 elegir Mii (MII_PLAYERS), 4 récords,
// 5 entrenamiento, 6 lehiaketa 4 CPU a la vez, 7 entrenamiento con la CPU, 8 kolpe proba, 9 galería de Miis,
// 10 pala: entrenamiento, 11 pala: CPU contra CPU, 12 pala: jugador contra la CPU, 13 pala: entrenamiento de la CPU,
// 14 pala: kolpe proba (latigazo), 15 pala: CPU Zaila contra CPU Zaila a 2 tantos (final y biparetas),
// 16 pala: animaciones del pelotari de cerca, 17 Aukerak (ajustes), 18 pala: la CPU hace de jugador 1 contra la CPU,
// 19 pala binaka: cuatro CPU a 2 tantos, 20 pala binaka: jugador 1 con una CPU contra dos CPU, 21 Posizioak,
// 22 panorama de la plaza y 23 del frontón (sin interfaz, una vista cada 2 s),
// 24 pala: la CPU imita a una persona (echa la pala atrás, da fuerte y no es exacta) y se cuentan los golpes, a cámara rápida,
// 29 online sin servidor (ONLINE_PAGE: 1 menú, 2 código, 3 sala), 30 online de verdad y solo (ONLINE_AUTO, scripts/online-test.ps1),
// 25 pantalla de victoria de la pala, 26 de la pala binaka y 27 de aizkolaritza (VICTORY_PLAYERS), 28 todos los bailes
#ifndef START_SCENE
#define START_SCENE 0
#endif
#ifndef MII_PLAYERS
#define MII_PLAYERS 4
#endif
#ifndef VICTORY_PLAYERS
#define VICTORY_PLAYERS 4
#endif
#ifndef POS_PLAYERS
#define POS_PLAYERS 2
#endif

namespace dev {

static Scene* make(int id) {
    if (touring()) srand(1);  // mismo recorrido = mismas jugadas
    MatchConfig cfg;
    switch (id) {
        case 1: return makeMainMenu();
        case 2: return makeSetupScene();
        case 3: return makeMiiSelectTest(MII_PLAYERS);
        case 4: return makeRecordsScene();
        case 5: return makeAizkoScene(cfg);
        case 6:
            cfg.training = false;
            cfg.numPlayers = 4;
            cfg.bot[0] = cfg.bot[1] = cfg.bot[2] = cfg.bot[3] = true;
            return makeAizkoScene(cfg);
        case 7:
            cfg.bot[0] = true;
            return makeAizkoScene(cfg);
        case 8: return makeSwingTestScene();
        case 9: return makeMiiGalleryScene();
        case 14: return makeWhipTestScene();
        case 16: return makePelotariShowcase();
        case 17: return makeSettingsScene();
        case 10:
        case 11:
        case 12:
        case 13:
        case 15:
        case 18:
        case 24:
            cfg.sport = 1;
            cfg.training = id == 10 || id == 13 || id == 24;
            cfg.numPlayers = id == 11 || id == 15 ? 2 : 1;
            cfg.bot[0] = id == 11 || id == 13 || id == 15 || id == 18 || id == 24;
            cfg.bot[1] = id == 11 || id == 15;
            if (id == 15) cfg.level = 2;  // la difícil: biparetas, dejadas
            return makePalaScene(cfg);
        case 19:
        case 20:
            cfg.sport = 1;
            cfg.training = false;
            cfg.doubles = true;
            cfg.bot[0] = id == 19;
#ifdef DEV_LEVEL
            cfg.level = DEV_LEVEL;
#endif
#ifdef DEMO_VIDEO
            cfg.level = 2;
#endif
#ifdef ALL_HUMAN
            // prueba: ALL_HUMAN personas (2 = uno contra uno, 3-4 = binaka), sin mandos
            cfg.numPlayers = ALL_HUMAN;
            cfg.doubles = ALL_HUMAN > 2;
#endif
            return makePalaScene(cfg);
        case 25:
        case 26:
            cfg.sport = 1;
            cfg.training = false;
            cfg.numPlayers = id == 25 ? 2 : 4;
            cfg.doubles = id == 26;
            for (bool& b : cfg.bot) b = true;
            cfg.toVictory = true;
            return makePalaScene(cfg);
        case 27:
            cfg.training = false;
            cfg.numPlayers = VICTORY_PLAYERS;
            for (bool& b : cfg.bot) b = true;
            cfg.toVictory = true;
            return makeAizkoScene(cfg);
        case 21:
            cfg.sport = 1;
            cfg.training = false;
            cfg.numPlayers = POS_PLAYERS;
            return makePositionsScene(cfg);
        case 28: return makeDancesScene();
#ifndef ONLINE_PAGE
#define ONLINE_PAGE 3
#endif
        case 29: return makeOnlinePreview(ONLINE_PAGE);
        case 30: return makeOnlineScene();
        case 22:
        case 23: return makePanoramaScene(id == 23);
        default: return makeTitleScene();
    }
}

#ifdef SCENE_TOUR
// SCENE_TOUR = pares escena,segundos: -DSCENE_TOUR=6,20,11,25 (lo pone scripts/review.ps1). Al acabar se queda en la última.
static const int TOUR[] = {SCENE_TOUR};
static const int TOUR_LEN = sizeof(TOUR) / sizeof(TOUR[0]) / 2;
static int s_step = 0;
static float s_t = 0;
static bool s_done = false;

bool touring() { return true; }
int scene() { return TOUR[s_step * 2]; }

static Scene* makeCurrent(const MatchConfig&) {
    s_t = 0;
    return make(scene());
}

void update(float dt) {
    if (s_done) return;
    s_t += dt;
    if (s_t < TOUR[s_step * 2 + 1] || scenes::transitioning()) return;
    if (s_step + 1 >= TOUR_LEN) {
        s_done = true;
        return;
    }
    s_step++;
    s_t = 0;
    // Se construye al acabar el fundido: si no, la escena vieja seguiría gastando números al azar y no saldría igual
    scenes::goMatch(makeCurrent, MatchConfig());
}

// Fila de cuadros blancos/negros arriba a la izquierda: 1 0 1 | acabado | escena (5 bits) | medios segundos (8) |
// miles de vértices (10) | paridad. tools/review_sheet.py la lee en cada fotograma del vídeo.
static void drawMark() {
    int half = (int)(s_t * 2);
    int kv = (int)(gfx::stats().vertices / 1000);
    u32 bits = 5;
    auto push = [&](int v, int n) {
        int top = (1 << n) - 1;
        bits = (bits << n) | (u32)(v > top ? top : v);
    };
    push(s_done ? 1 : 0, 1);
    push(scene(), 5);
    push(half, 8);
    push(kv, 10);
    push(__builtin_popcount(bits) & 1, 1);
    gfx::begin2D();
    for (int i = 0; i < 28; i++)
        gfx::rect(i * 10.0f, 0, 10, 10, (bits >> (27 - i)) & 1 ? 0xFFFFFFFF : 0x000000FF);
}
#else
bool touring() { return false; }
int scene() { return START_SCENE; }
void update(float) {}
#endif

Scene* firstScene() { return make(scene()); }

void drawOverlay() {
    // Una línea cada 2 s a la telemetría (la enseña tools/telemetry.py): los tiempos buenos son los de la Wii, no los de Dolphin
    const gfx::Stats& s = gfx::stats();
    static int frames = 0;
    if (++frames >= 120) {
        frames = 0;
        if (telemetry::status() == 2) {
            char buf[80];
            snprintf(buf, sizeof(buf), "perf cpu %.1f gpu %.1f max %.1f perdidos %d vert %d", s.cpuMs, s.gpuMs, s.worstMs,
                     s.dropped, s.vertices);
            telemetry::note(buf);
        }
        gfx::resetWorst();
    }
#ifdef SHOW_PERF
    char line[96];
    snprintf(line, sizeof(line), "CPU %4.1f  GPU+ %4.1f  max %4.1f ms  -%d  %dk vert", s.cpuMs, s.gpuMs, s.worstMs,
             s.dropped, s.vertices / 1000);
    gfx::begin2D();
    gfx::rect(30, 446, 360, 22, 0x000000B0);
    font::plain(line, 38, 448, 17, s.cpuMs + s.gpuMs > 16.0f ? 0xFF6060FF : 0xA0FFA0FF);
#endif
#ifdef SCENE_TOUR
    drawMark();
#endif
}

}  // namespace dev
