#pragma once
// La fiesta al ganar una lehiaketa, común a todos los deportes: los ganadores bailan delante, cada uno a su estilo, los
// que han perdido se lamentan detrás y la grada baila y salta. Todos llevan el mismo compás (tuning::PARTY_BEAT).
#include "engine/gfx.h"
#include "game/character.h"

namespace party {

constexpr int NUM_DANCES = 8, NUM_SADS = 4, NUM_FAN_DANCES = 4;

// Posturas (solo función del tiempo). `feet` = dónde pisa; `yaw` = hacia dónde mira
void dance(int style, float t, const Vec3& feet, float yaw, CharacterPose& p);
void lament(int style, float t, const Vec3& feet, float yaw, CharacterPose& p);
void fan(int style, float t, float phase, const Vec3& feet, float yaw, CharacterPose& p);

// Aspecto del espectador k: CROWD_LOOKS distintos que se repiten, los mismos en los dos escenarios (comparten caché)
Appearance crowdLook(int k);

// ¿Se ve (con margen) alguien de pie en este punto? Para no dibujar al público que queda fuera de la pantalla
bool onScreen(const Vec3& feet);

}  // namespace party

// La ceremonia entera. El deporte le dice quién gana y dónde ponerlos (delante del público, mirando a `yaw`); mientras
// active(), la escena usa su cámara y no dibuja ni a sus jugadores ni su marcador.
class Victory {
public:
    void begin(const Vec3& center, float yaw);
    void add(const Appearance& look, bool winner);
    void start();  // después de añadirlos a todos
    bool active() const { return on_; }
    float time() const { return t_; }
    void showResults() { resultsOn_ = true; }  // hace sitio a la derecha para el panel
    void update(float dt);
    void camera(Camera& cam) const;
    void draw(class World& world);  // 3D
    void drawConfetti();            // 2D, debajo de los carteles
    void drawTitle(const char* text) const;  // cartel de arriba: "Irabazlea: …!"
    float cut() const;              // negro del corte (1 → 0)

private:
    struct Dancer {
        Appearance look;
        int style = 0;
        bool winner = false;
        Vec3 pos;
    };
    static constexpr int MAXD = 4;
    Dancer d_[MAXD];
    int n_ = 0;
    Vec3 center_;
    float yaw_ = 0, t_ = 0, side_ = 0, clapT_ = 0;
    bool on_ = false, resultsOn_ = false;
    Vec3 local(float right, float up, float front) const;  // en metros, desde el sitio de los ganadores
};
