#include "scenes/common.h"
#include <ogc/lwp_watchdog.h>
#include <string.h>
#include "engine/font.h"
#include "engine/gfx.h"
#include "engine/input.h"
#include "engine/save.h"
#include "engine/ui.h"
#include "game/mii/mii.h"
#include "game/palette.h"
#include "game/world.h"
#include "scenes/scenes.h"

World& sharedWorld() {
    static World w;
    static bool built = false;
    if (!built) {
        w.build();
        built = true;
    }
    return w;
}

void setProfileMii(Profile& p, int index) {
    const MiiInfo& m = mii::user(index);
    p.mii = (u8)(index + 1);
    // Nombre del Mii recortado sin partir una letra UTF-8
    int n = 0;
    while (m.name[n] && n < NAME_LEN) {
        int len = ((unsigned char)m.name[n] & 0xE0) == 0xC0 ? 2 : 1;
        if (n + len > NAME_LEN) break;
        n += len;
    }
    memcpy(p.name, m.name, n);
    p.name[n] = 0;
    if (!p.name[0]) strcpy(p.name, "Mii");
    // Color y piel parecidos para los puntos de color de los menús
    static const u8 FACE_TO_SKIN[6] = {0, 1, 2, 1, 3, 3};
    p.color = m.favColor % NUM_COLORS;
    p.skin = FACE_TO_SKIN[m.faceColor % 6];
}

void linkProfilesToMiis() {
    int count = mii::userCount();
    if (count == 0) return;
    bool taken[100] = {false};
    SaveData& d = save::data();
    for (int i = 0; i < MAX_PROFILES; i++)
        if (d.profiles[i].used && d.profiles[i].mii && d.profiles[i].mii <= count) taken[d.profiles[i].mii - 1] = true;
    bool changed = false;
    int next = 0;
    for (int i = 0; i < MAX_PROFILES; i++) {
        Profile& p = d.profiles[i];
        if (!p.used) continue;
        if (p.mii && p.mii <= count) {
            setProfileMii(p, p.mii - 1);  // el nombre o el color pueden haber cambiado en el Canal Mii
            continue;
        }
        while (next < count && taken[next]) next++;
        setProfileMii(p, next < count ? next : i % count);
        if (next < count) taken[next] = true;
        changed = true;
    }
    if (changed) save::write();
}

int missingRemote(const bool* human, int n) {
    int humans = 0;
    for (int i = 0; i < n; i++) humans += human[i];
    if (humans == 0) return 0;
    if (humans == 1) return input::connectedCount() > 0 ? 0 : 1;
    for (int i = 0; i < n; i++)
        if (human[i] && !input::pad(i).connected) return i + 1;
    return 0;
}

void drawConnectOverlay(const char* title, const char* sub) {
    const float W = gfx::screenW();
    gfx::begin2D();
    ui::fade(0.45f);
    ui::panel(W / 2 - 290, 154, 580, 162);
    float pulse = 0.5f + 0.5f * sinf(gettime() / (float)TB_TIMER_CLOCK / 1000.0f * 6.0f);
    ui::wiimote2D(W / 2 - 262, 176, 1.02f, -1, pulse);
    font::plain(title, W / 2 + 24, 188, 32, UI_TEXT, ALIGN_CENTER);
    font::plain(sub, W / 2 + 24, 246, 19, UI_TEXT_LIGHT, ALIGN_CENTER);
}

void drawMenuBackdrop(float t) {
    // Fondo de los menús: el probaleku visto desde el norte, con la cámara balanceándose despacio
    World& w = sharedWorld();
    gfx::begin2D();
    w.drawSky();
    Camera cam;
    float s = sinf(t * 0.05f);
    cam.eye = Vec3(s * 5.0f, 3.0f, 13.0f);
    cam.target = Vec3(s * 2.0f, 3.2f, -12.0f);
    gfx::begin3D(cam);
    w.setCameraHide(cam.eye, false);
    w.draw();
}

void drawCharacterPreview(const Appearance& look, float offsetX, float yaw, float time, float wave) {
    Camera cam;
    cam.eye = Vec3(-offsetX, 0.95f, 3.4f);
    cam.target = Vec3(-offsetX, 0.72f, 0);
    cam.fov = 40;
    gfx::begin3D(cam);
    CharacterModel* m = characterCache(look);
    CharacterPose p;
    float hop = wave > 0.01f ? fabsf(sinf(time * 5.0f)) * 0.045f * clampv(wave, 0.0f, 1.0f) : 0.0f;
    p.pos = Vec3(0, hop, 0);
    p.yaw = yaw;
    p.lean = sinf(time * 1.8f) * 0.035f;
    p.side = wave > 0.01f ? sinf(time * 5.0f) * 0.05f * clampv(wave, 0.0f, 1.0f) : sinf(time * 1.1f) * 0.02f;
    p.squash = sinf(time * 2.4f) * 0.016f - hop * 0.4f;
    p.blink = fmodf(time, 3.4f) < 0.12f;
    p.headPitch = -0.04f + sinf(time * 1.4f) * 0.03f;
    Xf root = Xf().translate(p.pos).rotateY(yaw);
    float sway = sinf(time * 1.8f) * 0.024f;
    p.handL = root.apply(Vec3(-0.22f, 0.47f + sway, 0.06f));
    if (wave > 0.01f) {
        float w = sinf(time * 11.0f) * 0.10f;
        float k = clampv(wave, 0.0f, 1.0f);
        Vec3 restR = Vec3(0.22f, 0.47f - sway, 0.06f);
        Vec3 waveR = Vec3(0.32f + w, 1.06f + 0.05f * cosf(time * 11.0f), 0.14f);
        p.handR = root.apply(restR * (1 - k) + waveR * k);
    } else {
        p.handR = root.apply(Vec3(0.22f, 0.47f - sway, 0.06f));
    }
    // Peana luminosa estilo Canal Mii / Wii Party (borde celeste brillante, cubierta perla blanca y sombra suave)
    static Mesh base;
    if (!base.valid()) {
        MeshBuilder b;
        b.cylinder(Vec3(0, -0.075f, 0), 0.56f, 0.58f, 0.035f, rgba(0x28, 0xB8, 0xF8), rgba(0x64, 0xDC, 0xFF), 36, true);
        b.cylinder(Vec3(0, -0.045f, 0), 0.52f, 0.52f, 0.045f, rgba(0xEC, 0xF6, 0xFF), rgba(0xFF, 0xFF, 0xFF), 36, true);
        b.disc(Vec3(0, 0.002f, 0), 0.43f, rgba(0xD8, 0xEE, 0xFC), 32);
        b.disc(Vec3(0, 0.004f, 0), 0.24f, rgba(0xB8, 0xD2, 0xE6), 24);
        b.build(base);
    }
    gfx::drawMesh(base, Xf());
    drawCharacter(*m, p);
}
