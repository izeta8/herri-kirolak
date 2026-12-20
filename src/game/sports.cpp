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
void teamSlots(const MatchConfig& cfg, int order[MAX_PLAYERS]) {
    int n = cfg.doubles ? 4 : 2;
    bool used[MAX_PLAYERS] = {false, false, false, false};
    for (int i = 0; i < MAX_PLAYERS; i++) order[i] = -1;
    for (int k = 0; k < MAX_PLAYERS; k++) {
        int s = cfg.slot[k];
        if (!isHuman(cfg, k) || s < 0 || s > 3) continue;
        if (!cfg.doubles) s /= 2;  // banaka: el hueco es el equipo
        if (s < n && order[s] < 0) {
            order[s] = k;
            used[k] = true;
        }
    }
    // Humanos sin hueco (o en uno repetido) y luego la CPU: en los libres, en orden
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < MAX_PLAYERS; k++) {
            if (used[k] || isHuman(cfg, k) != (pass == 0)) continue;
            for (int s = 0; s < n; s++)
                if (order[s] < 0) {
                    order[s] = k;
                    used[k] = true;
                    break;
                }
        }
}
const Sport& sport(int index) { return SPORTS[index < 0 || index >= sportCount() ? 0 : index]; }
