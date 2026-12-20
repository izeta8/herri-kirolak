// Herri Kirolak — punto de entrada
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <fat.h>
#include <stdlib.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/scene.h"
#include "engine/telemetry.h"
#include "engine/updater.h"
#include "engine/font.h"
#include "engine/ui.h"
#include "game/palette.h"
#include "game/mii/body.h"
#include "game/mii/mii.h"
#include "scenes/common.h"
#include "scenes/scenes.h"

// START_SCENE (solo para pruebas): 0 título, 1 menú, 2 preparar partida, 3 jugadores, 4 récords,
// 5 entrenamiento, 6 lehiaketa 4 CPU a la vez, 7 entrenamiento con la CPU, 8 kolpe proba, 9 galería de Miis,
// 10 pala: entrenamiento, 11 pala: CPU contra CPU, 12 pala: jugador contra la CPU, 13 pala: entrenamiento de la CPU,
// 14 pala: kolpe proba (latigazo), 15 pala: CPU Zaila contra CPU Zaila a 2 tantos (final y biparetas),
// 16 pala: animaciones del pelotari de cerca, 17 Aukerak (ajustes), 18 pala: la CPU hace de jugador 1 contra la CPU
// (se ven su mira y su puntero: para grabar cómo se juega)
#ifndef START_SCENE
#define START_SCENE 0
#endif

static volatile bool s_reset = false, s_power = false;
static void onReset(u32, void*) { s_reset = true; }
static void onPower() { s_power = true; }
static void onPadPower(s32) { s_power = true; }

static Scene* firstScene() {
    MatchConfig cfg;
    switch (START_SCENE) {
        case 1: return makeMainMenu();
        case 2: return makeSetupScene();
        case 3: return makeProfilesScene();
        case 4: return makeRecordsScene();
        case 5: return makeAizkoScene(cfg);
        case 6:
            cfg.training = false;
            cfg.numPlayers = 4;
            cfg.rounds = 1;
            cfg.bot[0] = cfg.bot[1] = cfg.bot[2] = cfg.bot[3] = true;
            return makeAizkoScene(cfg);
        case 8: return makeSwingTestScene();
        case 9: return makeMiiGalleryScene();
        case 7:
            cfg.bot[0] = true;
            return makeAizkoScene(cfg);
        case 14: return makeWhipTestScene();
        case 16: return makePelotariShowcase();
        case 17: return makeSettingsScene();
        case 10:
        case 11:
        case 15:
        case 12:
        case 13:
        case 18:
            cfg.sport = 1;
            cfg.training = START_SCENE == 10 || START_SCENE == 13;
            cfg.numPlayers = START_SCENE == 11 || START_SCENE == 15 ? 2 : 1;
            cfg.rounds = 1;
            cfg.bot[0] = START_SCENE == 11 || START_SCENE == 13 || START_SCENE == 15 || START_SCENE == 18;
            cfg.bot[1] = START_SCENE == 11 || START_SCENE == 15;
            if (START_SCENE == 15) cfg.level = 2;  // la difícil: biparetas, dejadas
            return makePalaScene(cfg);
        case 21:
            // Posizioak de la pala con POS_PLAYERS jugadores (2 si no se dice)
            cfg.sport = 1;
            cfg.training = false;
#ifdef POS_PLAYERS
            cfg.numPlayers = POS_PLAYERS;
#else
            cfg.numPlayers = 2;
#endif
            cfg.profile[0] = 0, cfg.profile[1] = 1, cfg.profile[2] = 2, cfg.profile[3] = 3;
            return makePositionsScene(cfg);
        case 19:
        case 20:
            // Pala binaka: 19 = cuatro CPU; 20 = jugador 1 con una CPU contra dos CPU
            cfg.sport = 1;
            cfg.training = false;
            cfg.doubles = true;
            cfg.numPlayers = 1;
            cfg.rounds = 1;
            cfg.bot[0] = START_SCENE == 19;
            return makePalaScene(cfg);
        default: return makeTitleScene();
    }
}

int main(int argc, char** argv) {
    gfx::init();
    input::init();
    input::setPointerArea((int)gfx::screenW(), 480);
    audio::init();
    font::init();
    save::init(argc > 0 ? argv[0] : nullptr);
    save::applySettings();
    telemetry::init();
    SYS_SetResetCallback(onReset);
    SYS_SetPowerCallback(onPower);
    WPAD_SetPowerButtonCallback(onPadPower);
    srand(gettime());

    // Miis de verdad con las piezas de la propia consola (si no las hay, personajes propios)
    telemetry::note(mii::init() ? "miiak: piezak kargatuta" : "miiak: piezarik ez (gure pertsonaiak)");
    telemetry::note(miibody::init() ? "miiak: Resort-eko gorputzak" : "miiak: gorputzik ez (gureak)");
    gfx::setFrameStartCallback(mii::processPending);
    linkProfilesToMiis();  // solo Miis de la consola: cada perfil es uno de ellos

    sharedWorld();
    ui::setBackground(drawMenuBackdrop);
    scenes::start(firstScene());

    u64 last = gettime();
    while (!s_reset && !s_power) {
        u64 now = gettime();
        float dt = clampv(diff_usec(last, now) / 1000000.0f, 1.0f / 120.0f, 1.0f / 20.0f);
        last = now;
        input::update(dt);
        if (updater::ready()) {
            // Versión nueva recibida por WiFi: aviso de un par de frames y salto a ella
            for (int i = 0; i < 3; i++) {
                gfx::beginFrame();
                gfx::begin2D();
                ui::background(0);
                font::draw("Eguneratzen...", gfx::screenW() / 2, 210, 48, UI_WHITE, UI_BLUE_DARK, ALIGN_CENTER);
                gfx::endFrame();
            }
            updater::launch();
        }
        if (!scenes::frame(dt)) break;
    }

    input::stopRumble();
    audio::stopAll();
    fatUnmount("sd:/");
    fatUnmount("usb:/");
    if (s_power) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
    return 0;  // vuelve al Homebrew Channel
}
