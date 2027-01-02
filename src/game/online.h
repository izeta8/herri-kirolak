#pragma once
// Partida online: sesión con el servidor (server/server.py), reloj común y jugadas. Diseño: docs/ONLINE.md.
// La red va en el hilo de red de telemetry; aquí se habla con él por colas. Nada de esto sabe de gráficos.
#include <gctypes.h>
#include "engine/save.h"
#include "game/sports.h"

namespace online {

constexpr int TICKS = 240;      // pasos de la pelota por segundo: la misma unidad en el reloj del partido y en ball.cpp
constexpr u8 NOBODY = 255;

enum Phase {
    OFF,         // sin conexión y sin quererla
    CONNECTING,
    IDLE,        // conectado, sin sala
    QUEUED,      // buscando rival
    ROOM,        // en una sala
    MATCH,       // partido en marcha (o a punto de empezar)
};
enum Error { ERR_NONE, ERR_VERSION, ERR_NO_ROOM, ERR_FULL, ERR_BUSY, ERR_TRIES, ERR_NO_HOST, ERR_CONNECT, ERR_LOST };

// --- Jugadas: lo único que decide el partido. Las manda la consola dueña del jugador al que le toca (el turno) ---
enum EventKind : u8 {
    EV_SERVE = 1,  // ha pulsado A: empieza la carrerilla del saque
    EV_BALL,       // la pelota sale de `pos` con `vel` en el paso `tick` (bote del saque o golpe)
    EV_POINT,      // tanto: lleva el marcador entero
    EV_CLAIM,      // "nirea!": la pelota pasa a ser de `next`
    EV_OWNER,      // (servidor) el jugador `player` vuelve a su consola
};
enum { F_DROP = 1, F_SERVE = 2, F_DOOMED = 4, F_GREAT = 8, F_BIPARETA = 16 };
// Va tal cual por la red (la Wii es big-endian): si cambia, cambiar EVENT en server.py y PROTO
struct Event {
    u8 kind = 0, rev = 0;
    u16 n = 0;       // número de jugada, de una en una; la misma pelota corregida repite número con otra `rev`
    u32 tick = 0;    // instante del partido
    u8 player = 0;
    u8 next = 0;     // a quién le toca después
    u8 flags = 0, why = 0;
    float pos[3] = {0, 0, 0}, vel[3] = {0, 0, 0};
    float heat = 0, strength = 0, q = 0;
    float px = 0, pz = 0;  // dónde está el que golpea
    float height = 0;
    s8 side = 1;
    u8 zone = 0, type = 0, loser = 0;
    u8 score[2] = {0, 0};
    u8 server = 0, nextServer = 0;  // nextServer: un bit por equipo
    u16 rally = 0, longest = 0;
    u8 greats[4] = {0, 0, 0, 0}, biparetas[4] = {0, 0, 0, 0};
};
static_assert(sizeof(Event) == 80, "Event: cambiar tambien server.py");

// --- Lo que se ve pero no decide nada: posiciones y gestos ---
enum RelayKind : u8 { R_POSE = 1, R_SWING, R_CLAIM };
struct Pose {
    u8 kind = R_POSE, slot = 0;
    u8 type = 1, pad = 0;
    u32 tick = 0;
    float x = 0, z = 0, vx = 0, vz = 0, aim = 0, aimH = 2.7f;
};
struct Swing {
    u8 kind = R_SWING, slot = 0;
    s8 side = 1;
    u8 restart = 0;
    u32 tick = 0;
    float height = 1, contactIn = 0.1f, strength = 0.5f;
};
struct ClaimAsk {  // pedir la pelota a la consola que la tiene
    u8 kind = R_CLAIM, slot = 0;
    u16 n = 0;
};

Profile cpuProfile(int slot);  // los personajes de la CPU, iguales en todas las pantallas
struct Person {
    Profile prof;
    u8 cid = 0, local = 0, slot = 0;  // consola, qué jugador de ella es, y su hueco
};
struct RoomInfo {
    int code = 0;  // 0 = de matchmaking
    bool doubles = false, playing = false;
    int rounds = 1, level = 1;
    u8 host = 0, me = 0;
    int n = 0;
    Person who[4];
    bool amHost() const { return host == me; }
};
struct MatchInfo {
    u32 id = 0;
    u8 me = 0;
    bool doubles = false;
    int rounds = 1, level = 1, slots = 2;
    u8 owner[4] = {NOBODY, NOBODY, NOBODY, NOBODY};  // consola que lo lleva ahora
    u8 home[4] = {NOBODY, NOBODY, NOBODY, NOBODY};   // de quién es (NOBODY = CPU)
    int local[4] = {-1, -1, -1, -1};                  // mando de esta consola, si es de aquí
    Profile prof[4];
};

// Conexión y sala (desde las escenas)
bool configured();            // ¿se sabe la dirección del servidor?
void connect(const Profile* players, int n);  // n personas en esta consola (1-3)
void leaveAll();              // deja sala y partido y se desconecta
void leaveRoom();             // deja la sala, sigue conectado
void create();
void join(int code);
void queue(bool doubles);
void setSlot(int local, int slot);
void setConfig(bool doubles, int rounds, int level);
void startMatch();
Phase phase();
Error error();                // el último fallo (se borra al leerlo)
const RoomInfo& room();
int pingMs();                 // ida y vuelta, en ms (−1 = aún no se sabe)
void frame();                 // una vez por frame (main): procesa lo recibido

// Partido (desde la escena)
const MatchInfo& match();
bool takeStart();             // ¿hay un partido nuevo que abrir? (se contesta que sí una vez)
// Reloj común en pasos de TICKS. Nunca va hacia atrás; se queda quieto si falta alguien
double now();
bool waiting(int* who, int* secondsLeft);  // parado esperando a la consola `who`
bool connected();             // la conexión está viva ahora mismo
void alive(bool ready);       // la escena sigue jugando (cada frame). Sin esto, el servidor para el partido
void send(const Event& e);
void relay(const void* data, int len);
void digest(const void* data, int len);  // comprobación (server.py --check)
// Lo recibido, en orden. IN_RESYNC: olvidar el partido y rehacerlo con las jugadas que vienen detrás, hasta IN_SYNCED
enum InKind { IN_NONE, IN_EVENT, IN_RELAY, IN_OWNER, IN_RESYNC, IN_SYNCED, IN_GIVE };
struct In {
    InKind kind = IN_NONE;
    u8 from = 0, slot = 0;
    Event ev;
    u8 data[64];
};
bool receive(In& in);
void giveBack(int slot);      // devolver un jugador a su consola (tras IN_GIVE, entre tantos)

}  // namespace online
