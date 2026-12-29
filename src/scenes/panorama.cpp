// Prueba (START_SCENE 22 y 23): un escenario sin interfaz ni jugadores desde varias vistas fijas, para revisar texturas,
// luz y cielo. 22 = plaza de Usurbil; 23 = frontón de Urteta.
#include "engine/gfx.h"
#include "game/world.h"
#include "games/pala/fronton.h"
#include "scenes/scenes.h"

namespace {

struct View { Vec3 eye, target; };
const float VIEW_T = 2.0f;
const View PLAZA[] = {
    {Vec3(5, 4, 15), Vec3(-2, 5, -20)},    // iglesia y gradas
    {Vec3(-6, 3, -13), Vec3(12, 4, 4)},    // Etxebeste
    {Vec3(6, 3, -14), Vec3(-5, 4, 20)},    // frontón cubierto e Irazu
    {Vec3(0, 11, 19), Vec3(0, 1, -8)},     // desde arriba
    {Vec3(2, 1.2f, 3.2f), Vec3(-1, 0.3f, -2)},  // suelo de cerca
    {Vec3(13, 1.2f, -14), Vec3(5, 0.5f, 6)},     // desde la calle: muro de cantos
};
const View FRONTON[] = {
    {Vec3(0, 3, 26), Vec3(0, 5, 0)},  {Vec3(2, 7, 4), Vec3(1, 3, 24)}, {Vec3(-3, 2, 14), Vec3(14, 3, 6)},
    {Vec3(3, 4, 33), Vec3(-1, 6, 0)}, {Vec3(0, 1.5f, 8), Vec3(-3, 1, 1)}, {Vec3(17.4f, 3, 20), Vec3(33, 5, -30)},
};

class PanoramaScene : public Scene {
public:
    explicit PanoramaScene(bool fronton) : isFronton_(fronton) {
        if (fronton) fronton_.build();
    }
    void update(float dt) override {
        t_ += dt;
        if (isFronton_) fronton_.update(dt);
        else sharedWorld().update(dt);
    }
    void draw() override {
        World& w = sharedWorld();
        gfx::begin2D();
        w.drawSky();
        const View& v = (isFronton_ ? FRONTON : PLAZA)[(int)(t_ / VIEW_T) % 6];
        Camera cam;
        cam.eye = v.eye;
        cam.target = v.target;
        cam.zfar = 400;
        gfx::begin3D(cam);
        if (isFronton_) {
            gfx::setFog(true, 70.0f, 260.0f, World::HORIZON);
            fronton_.draw();
            fronton_.drawColumns(cam.eye);
            gfx::setFog(false);
            w.drawClouds();
        } else {
            w.setCameraHide(cam.eye, false);
            w.draw();
        }
        gfx::begin2D();
    }

private:
    bool isFronton_;
    Fronton fronton_;
    float t_ = 0;
};

}  // namespace

Scene* makePanoramaScene(bool fronton) { return new PanoramaScene(fronton); }
