#pragma once
// El suelo de la pala: la cancha está a 0 y, en el lado abierto, la grada sube a escalones. Lo usan la pelota (bota en ellos),
// los pelotaris (suben) y fronton.cpp (los dibuja), así que lo que se ve y lo que se pisa es lo mismo.
#include "engine/math.h"
#include "engine/tuning.h"

namespace court {
constexpr int TIERS = 4;
constexpr float TIER_D = 0.85f, TIER_H = 0.42f;             // fondo y alto de cada grada
constexpr float X0 = tuning::COURT_W / 2 + tuning::SIDE_W;  // empieza la grada
constexpr float X1 = X0 + TIERS * TIER_D;                   // acaba (barandilla)
constexpr float Z0 = 2.2f;                                  // antes, junto al frontis, un bloque de hormigón
constexpr float STAIR_Z0 = 15.6f, STAIR_Z1 = 16.8f;         // escalerita en medio, con peldaños de media altura
constexpr float BENCH_W = 0.42f, BENCH_H = 0.09f;           // banco en el borde de cada grada

inline float floorY(float x, float z) {
    if (x < X0) return 0;
    if (x >= X1) return TIERS * TIER_H;
    if (z < Z0) return TIERS * TIER_H * 0.5f;
    const float d = x - X0;
    if (z > STAIR_Z0 && z < STAIR_Z1) return ((int)(d / (TIER_D / 2)) + 1) * TIER_H / 2;
    const int i = (int)(d / TIER_D);
    return (i + 1) * TIER_H + (d - i * TIER_D < BENCH_W ? BENCH_H : 0);
}
}  // namespace court
