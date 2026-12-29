// Prueba (START_SCENE 28): los bailes de los ganadores (delante, por orden) y los lamentos (detrás), todos a la vez.
#include "engine/gfx.h"
#include "engine/tuning.h"
#include "game/party.h"
#include "game/world.h"
#include "scenes/scenes.h"

namespace {

class DancesScene : public Scene {
public:
    void update(float dt) override { t_ += dt; }
    void draw() override {
        World& w = sharedWorld();
        gfx::begin2D();
        w.drawSky();
        Camera cam;
        cam.eye = Vec3(0, 1.9f, 8.4f);
        cam.target = Vec3(0, 0.75f, 0);
        cam.fov = 34;
        gfx::begin3D(cam);
        w.draw();
        const int N = party::NUM_DANCES + party::NUM_SADS;
        for (int i = 0; i < N; i++) {
            const bool sad = i >= party::NUM_DANCES;
            Appearance a = party::crowdLook(i);
            a.casual = 0;
            a.txapela = 0;
            a.mood = sad ? 2 : 1;
            CharacterModel* m = characterCache(a);
            CharacterPose p;
            const Vec3 at = sad ? Vec3((i - 9.5f) * 2.1f, 0, -2.2f) : Vec3((i - 3.5f) * 1.08f, 0, 0.6f);
            if (sad) party::lament(i - party::NUM_DANCES, t_, at, 0, p);
            else party::dance(i, t_, at, 0, p);
            w.drawShadow(at, 0.36f, 0.36f);
            drawCharacter(*m, p);
        }
    }

private:
    float t_ = 0;
};

}  // namespace

Scene* makeDancesScene() { return new DancesScene(); }
