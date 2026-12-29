#pragma once
// El frontón de Urteta (Zarautz) para la pala, al estilo Wii Sports (ver fronton.cpp). Medidas de juego en
// engine/tuning.h (sección Palas).
#include "engine/mesh.h"
#include "game/character.h"

class Fronton {
public:
    // Las mallas no tienen destructor: sin esto, cada partida nueva dejaría la anterior en memoria. La escena se borra
    // antes de dibujar el fotograma siguiente, así que liberar aquí es seguro. (No copiar un Fronton.)
    Fronton() = default;
    Fronton(const Fronton&) = delete;
    Fronton& operator=(const Fronton&) = delete;
    ~Fronton() {
        mesh_.release();
        roof_.release();
        far_.release();
        column_.release();
        lamp_.release();
    }
    void build();
    void update(float dt);
    void draw();
    void warm();                     // construye ya los modelos del público (si no, al dibujarlos por primera vez: un parón)
    void drawColumns(const Vec3& eye);  // al final de lo opaco: las que tapan la vista se desvanecen
    // 2D, después de la escena: números de los postes de la pared izquierda y URTETA / 1997 en la pilastra
    void drawLabels();
    void cheer(float seconds) { cheerT_ = fmaxf(cheerT_, seconds); }
    void dodge(const Vec3& p);  // un pelotari en la grada: los que tiene al lado se apartan
    void clap(float seconds) { clapT_ = fmaxf(clapT_, seconds); }

    // La fiesta del final: la grada se junta alrededor de z y baila (hasta el final de la partida)
    void party(float z);

    static constexpr int MAX_CROWD = 64;

private:
    struct Fan {
        Vec3 pos;
        float phase, jump, jumpV, away, awayTo;
        Appearance look;
    };
    Mesh mesh_, roof_, far_, column_, lamp_;
    Fan fans_[MAX_CROWD];
    int numFans_ = 0;
    float time_ = 0, cheerT_ = 0, clapT_ = 0;
    bool party_ = false;
};
