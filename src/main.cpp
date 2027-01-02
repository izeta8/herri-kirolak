// Herri Kirolak — punto de entrada
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <fat.h>
#include <stdlib.h>
#include <stdio.h>
#include "engine/audio.h"
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/music.h"
#include "engine/save.h"
#include "engine/scene.h"
#include "engine/telemetry.h"
#include "engine/texture.h"
#include "engine/updater.h"
#include "engine/font.h"
#include "engine/ui.h"
#include "game/online.h"
#include "game/palette.h"
#include "game/mii/body.h"
#include "game/mii/mii.h"
#include "scenes/common.h"
#include "scenes/dev.h"
#include "scenes/scenes.h"

static volatile bool s_reset = false, s_power = false;
static void onReset(u32, void*) { s_reset = true; }
static void onPower() { s_power = true; }
static void onPadPower(s32) { s_power = true; }

int main(int argc, char** argv) {
    gfx::init();
    texture::init();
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
    srand(dev::touring() ? 1 : gettime());  // recorrido de pruebas: siempre igual

    // Miis de verdad con las piezas de la propia consola (si no las hay, personajes propios)
    telemetry::note(mii::init() ? "miiak: piezak kargatuta" : "miiak: piezarik ez (gure pertsonaiak)");
    telemetry::note(miibody::init() ? "miiak: Resort-eko gorputzak" : "miiak: gorputzik ez (gureak)");
    char where[96];
    snprintf(where, sizeof(where), "gordetzeko tokia: %s", save::available() ? save::location() : "ez dago");
    telemetry::note(where);
    gfx::setFrameStartCallback(mii::processPending);
    linkProfilesToMiis();  // solo Miis de la consola: cada perfil es uno de ellos

    sharedWorld();
    ui::setBackground(drawMenuBackdrop);
    scenes::start(dev::firstScene());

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
        if (dev::touring()) dt = 1.0f / 60.0f;  // paso fijo: el recorrido sale igual cada vez
        online::frame();
        music::menu(scenes::menuMusic(), scenes::musicVolume());
        music::update(dt);
        dev::update(dt);
        if (!scenes::frame(dt)) break;
    }

    input::stopRumble();
    music::shutdown();
    audio::stopAll();
    fatUnmount("sd:/");
    fatUnmount("usb:/");
    if (s_power) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
    return 0;  // vuelve al Homebrew Channel
}
