#pragma once
// Elegir Mii antes de la partida: la lista completa de la consola en una cuadrícula con páginas. Los jugadores eligen
// uno por uno, cada uno con su mando, y el que ya está cogido no se puede repetir. El Mii elegido por el jugador i se
// guarda en el perfil i (nombre, color, txapela), que es lo que leen las partidas y los récords.
#include "engine/save.h"
#include "game/mii/mii.h"
#include "game/sports.h"

class MiiSelect {
public:
    enum Result { NONE, BACK, DONE };
    ~MiiSelect();
    // Empieza en el jugador `player` (0, o el último al volver de Posizioak)
    void start(MatchConfig& cfg, int player);
    Result update(MatchConfig& cfg, float dt);
    void draw(const MatchConfig& cfg);

private:
    static constexpr int ROWS = 3, MAX_COLS = 6, MAX_CELLS = ROWS * MAX_COLS;
    int cols() const;
    int perPage() const { return cols() * ROWS; }
    int pages() const { return (count_ + perPage() - 1) / perPage(); }
    int page() const { return sel_ / perPage(); }
    int cellAt(float x, float y) const;             // índice de Mii bajo ese punto, o −1
    int takenBy(int item) const;                    // jugador que ya lo ha elegido, o −1
    int freeItem(int from, int player) const;       // el primero sin coger por los jugadores anteriores
    int item(int slot) const { return slots_[slot]; }
    Profile profileFor(int player, int index) const;
    void enter(const MatchConfig& cfg, int player);
    void select(int index);
    void flip(int dir);
    void finish(MatchConfig& cfg);
    void releaseHeads();

    bool console_ = false;                 // Miis de la consola; si no hay, los cuatro personajes de reserva
    int count_ = 0, player_ = 0, sel_ = 0, shown_ = 0;
    int slots_[MAX_PLAYERS] = {-1, -1, -1, -1};  // lo elegido por cada jugador
    float t_ = 0, restT_ = 0, waveT_ = 0, arrowT_[2] = {0, 0};
    float anim_[MAX_CELLS] = {};
    float pop_[MAX_CELLS] = {};
    MiiHead heads_[MAX_CELLS];
    int headPage_ = -1, built_ = 0;
    int hover_ = -1;
};
