#include "game/sports.h"
#include "engine/math.h"
#include "game/text.h"
#include "scenes/scenes.h"

static const int PALA_POINTS[3] = {10, 15, 22};

// Orden = orden en el menú. Los que tienen makeMatch = nullptr salen como "Laster!" (próximamente).
static const Sport SPORTS[] = {
    {txt::AIZKOLARITZA, txt::AIZKO_DESC, txt::HOW_MANY_LOGS, 3, makeAizkoScene, makeSwingTestScene},
    {txt::PALA, txt::PALA_DESC, txt::HOW_MANY_POINTS, 3, makePalaScene, makeWhipTestScene, 4, PALA_POINTS, txt::CHOOSE_PELOTARI, true, true, true,
     txt::PALA_TRAINING_DESC, txt::PALA_COMPETITION_DESC},
    {txt::HARRI, txt::SOON, nullptr, 3, nullptr, nullptr},
    {txt::SOKATIRA, txt::SOON, nullptr, 3, nullptr, nullptr},
    {txt::TRONTZA, txt::SOON, nullptr, 3, nullptr, nullptr},
};

int sportCount() { return (int)(sizeof(SPORTS) / sizeof(SPORTS[0])); }
int palaPoints(int rounds) { return PALA_POINTS[clampv(rounds, 1, 3) - 1]; }
int teamOfPlayer(const MatchConfig& cfg, int k) {
    if (!cfg.doubles) return k;
    if (cfg.numPlayers == 2 && !cfg.together) return k;  // cada uno con su CPU
    return k / 2;                                        // 1-2 en el primer equipo, 3-4 en el segundo
}
const Sport& sport(int index) { return SPORTS[index < 0 || index >= sportCount() ? 0 : index]; }
