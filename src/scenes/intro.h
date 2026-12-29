#pragma once
// La intro con música: un plano por cada vuelta de la guitarra (2 compases), cuatro rápidos en el redoble y, en el "drop", la portada
// (title.cpp). Los tiempos van en pulsos de la canción (tuning.h, INTRO_*). La lleva TitleScene, que es quien sabe el segundo que suena.
#include "games/aizkolaritza/aizkolari.h"
#include "games/aizkolaritza/log.h"
#include "games/pala/fronton.h"
#include "games/pala/pelotari.h"

class Intro {
public:
    Intro();
    void update(float t, float dt);  // t = segundo de la canción
    void draw();

private:
    struct Ball { Vec3 pos; bool live; };
    Ball ball() const;
    void drawPlaza(const Vec3& eye, const Vec3& target, float fov, bool players);
    void drawFronton(const Vec3& eye, const Vec3& target, float fov);

    Fronton fronton_;
    Log log_;
    Chips chips_;
    Aizkolari aizk_;
    Pelotari plaza_[2], court_[2];
    Mesh ballMesh_;
    float beat_ = -1, prev_ = -1, time_ = 0;

public:
    ~Intro() { ballMesh_.release(); }
};
