#pragma once
// Mallas con color por vértice y, si se quiere, textura (material), compiladas a display lists de GX (una por textura).
#include <vector>
#include "engine/gfx.h"
#include "engine/texture.h"

struct Vert {
    Vec3 p;
    Vec3 n;
    Color c;
    float u = 0, v = 0;
    Tex tex = TEX_NONE;
};

class Mesh {
public:
    // Sin destructor a propósito: las mallas viven toda la partida o se liberan con release().
    void build(const std::vector<Vert>& tris);
    void release();
    bool valid() const { return numParts_ > 0; }
    void call() const;
    int vertexCount() const { return count_; }

private:
    struct Part {
        void* dl;
        unsigned size;
        Tex tex;
    };
    Part parts_[TEX_COUNT];
    int numParts_ = 0;
    int count_ = 0;
};

// Construye triángulos (sin índices). Todas las primitivas usan la transformación actual `xf`
// y quedan orientadas hacia fuera (orden antihorario).
class MeshBuilder {
public:
    std::vector<Vert> v;
    Xf xf;

    void clear() { v.clear(); xf = Xf(); mat(TEX_NONE); }
    // Material de lo que se construya a partir de ahora: `repeat` = metros que ocupa la textura una vez; `turn` la gira 90°.
    // Las coordenadas salen solas de la posición (cara plana) o del contorno (esferas y cilindros)
    void mat(Tex t, float repeat = 1.0f, bool turn = false) { tex_ = t; repeat_ = repeat; turn_ = turn; }
    // Triángulo plano; si su normal no apunta hacia `outward` se le da la vuelta
    void tri(Vec3 a, Vec3 b, Vec3 c, Color col, const Vec3& outward);
    void triFlat(Vec3 a, Vec3 b, Vec3 c, Color col);  // orden tal cual
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color col, const Vec3& outward);
    void triSmooth(const Vert& a, const Vert& b, const Vert& c, bool ownUv = false);  // ownUv: u, v ya puestas

    void box(const Vec3& center, const Vec3& half, Color col);
    // Elipsoide; `cut` > -1 recorta la parte inferior (y normalizada < cut) para hacer semiesferas
    void sphere(const Vec3& center, const Vec3& radii, Color col, int segs = 16, int rings = 10, float cut = -1.0f,
                bool capCut = false);
    // Cilindro/cono a lo largo de +Y desde `base`
    void cylinder(const Vec3& base, float r0, float r1, float h, Color side, Color cap, int segs = 16, bool caps = true);
    void capsule(const Vec3& center, float r, float halfLen, Color col, int segs = 14);
    void disc(const Vec3& center, float r, Color col, int segs = 24);  // horizontal, mirando a +Y

    void build(Mesh& out) const { out.build(v); }

private:
    Vert tv(const Vec3& p, const Vec3& n, Color c) const;
    void planarUv(Vert* t, const Vec3& a, const Vec3& b, const Vec3& c) const;
    Tex tex_ = TEX_NONE;
    float repeat_ = 1.0f;
    bool turn_ = false;
};
