#include "game/online.h"
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine/math.h"
#include "engine/telemetry.h"
#include "engine/ws.h"
#include "game/mii/mii.h"
#include "game/palette.h"
#include "game/character.h"

// Dirección del servidor: online.txt en la carpeta del juego ("dominio [puerto] [ruta]"), o la que se ponga al compilar
// (-DONLINE_HOST=dominio -DONLINE_PORT=80; scripts/build.ps1 la coge de server/host.txt, que git ignora)
#define STR2(x) #x
#define STR(x) STR2(x)
#ifndef ONLINE_PORT
#define ONLINE_PORT 80
#endif

namespace online {

// ------------------------------------------------------------------ protocolo (server.py)
static const u16 PROTO = 1;
enum { C_HELLO = 1, C_CREATE, C_JOIN, C_QUEUE, C_LEAVE, C_SLOT, C_CONFIG, C_START, C_PING, C_EVENT, C_RELAY, C_DIGEST };
enum { S_ERROR = 65, S_ROOM, S_START, S_PONG, S_EVENT, S_RELAY, S_CLOCK, S_OWNER, S_SYNCED, S_QUEUE, S_GIVE, S_WELCOME };
static const int BLOB = sizeof(Profile) + sizeof(MiiInfo);
static_assert(BLOB < 200, "el tamano va en un byte");

static const u32 UNIT = 10000;       // el reloj va en décimas de ms
static const u32 HOLD = UNIT / 2;    // sin noticias del servidor más de esto, el reloj se queda quieto
static const u32 PING_EVERY = 1500, PING_IDLE = 10000;

static u64 local() { return ticks_to_microsecs(gettime()) / 100; }

static u32 get32(const u8* p) { u32 v; memcpy(&v, p, 4); return v; }
static u16 get16(const u8* p) { u16 v; memcpy(&v, p, 2); return v; }

// ------------------------------------------------------------------ colas entre el juego y el hilo de red
struct Msg {
    u16 len;
    u8 d[640];
};
template <int N> struct Ring {
    Msg m[N];
    volatile int head = 0, tail = 0;
    bool push(const u8* d, int len) {
        const int next = (head + 1) % N;
        if (next == tail || len > (int)sizeof(m[0].d)) return false;
        memcpy(m[head].d, d, len);
        m[head].len = len;
        __sync_synchronize();
        head = next;
        return true;
    }
    const Msg* front() const { return tail == head ? nullptr : &m[tail]; }
    void pop() { tail = (tail + 1) % N; }
};
static Ring<96> s_rx;   // red → juego
static Ring<48> s_tx;   // juego → red
static mutex_t s_mutex = LWP_MUTEX_NULL;  // saludo y reloj

static volatile bool s_want = false;        // queremos estar conectados
static volatile bool s_restart = false;     // tirar la conexión y volver a saludar
static u8 s_hello[16 + 3 * (BLOB + 1)];
static int s_helloLen = 0;
static volatile bool s_up = false;
static volatile u32 s_fails = 0;            // intentos seguidos sin conectar
static volatile u32 s_epoch = 0;            // sube con cada conexión nueva
static volatile u32 s_aliveAt = 0;          // último frame del partido (ms) y si se puede jugar
static volatile bool s_ready = false, s_inMatch = false;
static volatile u64 s_heardAt = 0;
static volatile int s_ping = -1;
static char s_host[96] = "";
static char s_path[64] = "/";
static int s_port = ONLINE_PORT;

// Diferencia con el reloj del servidor: de los últimos ecos, el que menos tardó es el más exacto
struct Echo { u32 rtt; s32 off; };
static Echo s_echo[16];
static int s_echoN = 0;
static volatile s32 s_offGoal = 0;
static volatile bool s_offKnown = false;
// Hora del servidor en su último eco, y de qué conexión: todo lo que mandó antes (TCP va en orden) ya está aquí
static u32 s_certWall = 0, s_certEpoch = 0;

static void onPong(const u8* d, int len) {
    if (len < 9) return;
    const u64 t = local();
    const u32 rtt = (u32)t - get32(d + 1);
    if (rtt > 5 * UNIT) return;
    LWP_MutexLock(s_mutex);
    s_echo[s_echoN++ % 16] = {rtt, (s32)(get32(d + 5) + rtt / 2 - (u32)t)};
    const int n = s_echoN < 16 ? s_echoN : 16;
    int best = 0;
    for (int i = 1; i < n; i++)
        if (s_echo[i].rtt < s_echo[best].rtt) best = i;
    s_offGoal = s_echo[best].off;
    s_offKnown = true;
    s_certWall = get32(d + 5);
    s_certEpoch = s_epoch;
    s_ping = s_ping < 0 ? (int)(rtt / 10) : (s_ping * 7 + (int)(rtt / 10)) / 8;
    LWP_MutexUnlock(s_mutex);
}

// El trabajo del hilo de red. Devuelve cuántos µs puede dormir
static int netTask() {
    static u64 retryAt = 0, pingAt = 0;
    if (!s_want) {
        if (ws::isOpen()) {  // lo último (C_LEAVE) sale antes de cerrar
            for (const Msg* m; (m = s_tx.front()) && ws::send(m->d, m->len);) s_tx.pop();
            ws::close();
        }
        s_up = false;
        retryAt = 0;
        return 10000;
    }
    if (s_restart) {
        ws::close();
        s_restart = false;
        retryAt = 0;
    }
    if (!ws::isOpen()) {
        s_up = false;
        if (local() < retryAt) return 10000;
        if (!ws::open(s_host, s_port, s_path)) {
            s_fails++;
            retryAt = local() + UNIT * (s_fails < 4 ? 1 : 3);
            return 10000;
        }
        // Lo que quedara por enviar era de la conexión anterior: las jugadas sin confirmar se repiten tras S_SYNCED
        s_tx.tail = s_tx.head;
        u8 hello[sizeof(s_hello)];
        LWP_MutexLock(s_mutex);
        const int n = s_helloLen;
        memcpy(hello, s_hello, n);
        s_echoN = 0;
        LWP_MutexUnlock(s_mutex);
        if (!ws::send(hello, n)) return 10000;
        s_heardAt = local();
        pingAt = 0;
        s_epoch++;
        s_up = true;
    }
    static u8 buf[ws::MAX_MSG];
    for (int k = 0; k < 32; k++) {
        const int n = ws::receive(buf, sizeof(buf));
        if (n < 0) return 10000;
        if (n == 0) break;
        s_heardAt = local();
        s_fails = 0;
        if (buf[0] == S_PONG) onPong(buf, n);
        else if (!s_rx.push(buf, n)) {  // el juego no las recoge (no debería pasar): mejor empezar de nuevo que perder una
            telemetry::note("online: ilara beteta");
            ws::close();
            return 10000;
        }
    }
    while (const Msg* m = s_tx.front()) {
        if (!ws::send(m->d, m->len)) return 10000;
        s_tx.pop();
    }
    const u64 t = local();
    if (t >= pingAt) {
        pingAt = t + (s_inMatch ? PING_EVERY : PING_IDLE);
        u8 p[6] = {C_PING};
        const u32 stamp = (u32)t;
        memcpy(p + 1, &stamp, 4);
        p[5] = s_ready && (u32)(t / 10) - s_aliveAt < 400;
        if (!ws::send(p, 6)) return 10000;
    }
    // Conexión muda: el servidor contesta a cada eco, así que está muerta aunque TCP no lo diga
    if (t - s_heardAt > (s_inMatch ? 4 : 10) * UNIT) {
        telemetry::note("online: isilik, berriro konektatzen");
        ws::close();
    }
    return s_inMatch ? 1500 : 5000;
}

// ------------------------------------------------------------------ estado (solo el juego)
static Phase s_phase = OFF;
static Error s_error = ERR_NONE;
static RoomInfo s_room;
static MatchInfo s_match;
static bool s_start = false;
static u32 s_seenEpoch = 0;
static u8 s_id[8];  // quién soy para el servidor (lo reparte él; ceros = aún nadie)
static Profile s_mine[3];
static int s_mineN = 0;
static u16 s_count = 0;
struct Sent { u16 count; Event ev; bool seen; };
static Sent s_sent[8];  // jugadas mías que el servidor aún no ha repartido
static int s_sentN = 0;
static bool s_syncing = false;
static bool s_leaving = false;  // ha pedido salir de la sala: lo que llegue de ella hasta que conteste, no vale
static bool s_lost = false;     // nadie leyó las jugadas a tiempo: hay que pedir el partido entero

static const int IN_MAX = 128;
static In s_in[IN_MAX];
static int s_inHead = 0, s_inTail = 0;

// Reloj del partido
static u32 s_base = 0, s_floor = 0, s_cap = 0;
static int s_why = 0, s_left = 0;
static double s_off = 0, s_now = 0;
static bool s_offSet = false;
static bool s_rejoin = false;  // acaba de llegar el partido entero: la hora se toma de nuevo, aunque haya que retroceder
static u64 s_lastFrame = 0;

static In* pushIn(InKind kind) {
    const int next = (s_inHead + 1) % IN_MAX;
    if (next == s_inTail) s_inTail = (s_inTail + 1) % IN_MAX, s_lost = true;  // (HOME abierto mucho rato)
    In* in = &s_in[s_inHead];
    s_inHead = next;
    in->kind = kind;
    return in;
}

static void tx(const u8* d, int len) {
    if (s_up && !s_tx.push(d, len)) telemetry::note("online: bidaltzeko ilara beteta");
}
static void tx1(u8 type, int a = -1, int b = -1, int c = -1) {
    u8 d[4] = {type, (u8)a, (u8)b, (u8)c};
    tx(d, 1 + (a >= 0) + (b >= 0) + (c >= 0));
}

static void makeHello(u32 matchId) {
    LWP_MutexLock(s_mutex);
    u8* d = s_hello;
    d[0] = C_HELLO;
    memcpy(d + 1, &PROTO, 2);
    memcpy(d + 3, s_id, 8);
    memcpy(d + 11, &matchId, 4);
    d[15] = s_mineN;
    int n = 16;
    for (int i = 0; i < s_mineN; i++) {
        d[n++] = BLOB;
        memcpy(d + n, &s_mine[i], sizeof(Profile));
        MiiInfo m;
        if (s_mine[i].mii && mii::validUser(s_mine[i].mii - 1)) m = mii::user(s_mine[i].mii - 1);
        memcpy(d + n + sizeof(Profile), &m, sizeof(MiiInfo));
        n += BLOB;
    }
    s_helloLen = n;
    LWP_MutexUnlock(s_mutex);
}

// Un personaje que llega de fuera: nada de lo que diga puede salirse de una tabla ni de la pantalla
static Profile readBlob(const u8* d, int len, bool mine, int localIdx) {
    if (mine && localIdx < s_mineN) return s_mine[localIdx];
    Profile p;
    memset(&p, 0, sizeof(p));
    if (len == BLOB) memcpy(&p, d, sizeof(p));
    p.name[NAME_LEN] = 0;
    for (int i = 0; p.name[i]; i++) {
        const u8 c = p.name[i], c1 = p.name[i + 1];
        if (c >= 0x20 && c < 0x7F) continue;
        if ((c == 0xC2 || c == 0xC3) && (c1 & 0xC0) == 0x80) i++;
        else p.name[i] = '?';
    }
    if (!p.name[0]) strcpy(p.name, "Mii");
    p.used = 1;
    p.color %= NUM_COLORS;
    p.skin %= NUM_SKINS;
    p.hair %= NUM_HAIRS;
    p.hairStyle %= NUM_HAIR_STYLES;
    p.txapela = p.txapela != 0;
    if (p.mii && len == BLOB) {
        MiiInfo m;
        u8 raw[sizeof(MiiInfo)];
        memcpy(raw, d + sizeof(Profile), sizeof(raw));
        raw[offsetof(MiiInfo, female)] = raw[offsetof(MiiInfo, female)] != 0;
        memcpy(&m, raw, sizeof(m));
        // El mismo Mii llega con cada aviso de la sala: no gastar un índice cada vez
        static struct { MiiInfo m; int idx; } last[8];
        static int lastN = 0;
        int idx = -1;
        for (int i = 0; i < lastN && i < 8; i++)
            if (memcmp(&last[i].m, &m, sizeof(m)) == 0) idx = last[i].idx;
        if (idx < 0) {
            idx = mii::addVisitor(m);
            last[lastN % 8] = {m, idx};
            lastN = lastN + 1 >= 16 ? 8 : lastN + 1;
        }
        p.mii = (u8)(idx + 1);
    } else {
        p.mii = 0;
    }
    return p;
}

// Las CPU, iguales en todas las pantallas
Profile cpuProfile(int slot) {
    static const struct { const char* name; u8 color, skin, hair, txapela, style; } CPU[4] = {
        {"Iñaki", 0, 0, 0, 1, 0}, {"Ane", 5, 1, 1, 0, 2}, {"Mikel", 4, 0, 2, 1, 1}, {"Maite", 2, 2, 0, 0, 3}};
    Profile p;
    memset(&p, 0, sizeof(p));
    strcpy(p.name, CPU[slot].name);
    p.used = 1;
    p.color = CPU[slot].color, p.skin = CPU[slot].skin, p.hair = CPU[slot].hair;
    p.txapela = CPU[slot].txapela, p.hairStyle = CPU[slot].style;
    return p;
}

static void resetClock() {
    s_base = s_floor = s_cap = 0;
    s_now = 0;
    s_why = s_left = 0;
}

static void onStart(const u8* d, int len) {
    const u32 id = get32(d + 1);
    const int resume = d[5];
    if (id != s_match.id || s_phase != MATCH) {
        s_match = MatchInfo();
        s_match.id = id;
        s_start = true;
        s_sentN = 0;
        s_inHead = s_inTail = 0;
        s_lost = false;
        resetClock();
        makeHello(id);  // si se corta, al volver se pide este partido
    }
    s_match.doubles = d[6] != 0;
    s_match.rounds = clampv((int)d[7], 1, 3);
    s_match.level = clampv((int)d[8], 0, 2);
    s_match.me = d[9];
    s_match.slots = d[10] == 4 ? 4 : 2;
    int at = 11, mine = 0;
    for (int s = 0; s < 4 && at + 3 <= len; s++) {
        s_match.owner[s] = d[at];
        s_match.home[s] = d[at + 1];
        const int n = d[at + 2];
        if (at + 3 + n > len) break;
        const bool here = s_match.home[s] == s_match.me;
        s_match.local[s] = -1;
        if (here) {
            // Qué jugador de esta consola: el que la sala puso en ese hueco
            int k = mine++;
            for (int i = 0; i < s_room.n; i++)
                if (s_room.who[i].cid == s_match.me && s_room.who[i].slot == s) k = s_room.who[i].local;
            s_match.local[s] = k;
        }
        s_match.prof[s] = s_match.home[s] == NOBODY ? cpuProfile(s) : readBlob(d + at + 3, n, here, s_match.local[s]);
        at += 3 + n;
    }
    s_rejoin = true;
    if (resume == 2) s_sentN = 0;  // lo que mandé estaba fuera de turno: manda lo que diga el servidor
    for (int i = 0; i < s_sentN; i++) s_sent[i].seen = false;
    s_syncing = true;
    pushIn(IN_RESYNC);
    s_phase = MATCH;
    s_inMatch = true;
}

static void onRoom(const u8* d, int len) {
    RoomInfo r;
    r.code = get16(d + 1);
    r.playing = d[3] != 0;
    r.doubles = d[4] != 0;
    r.rounds = clampv((int)d[5], 1, 3);
    r.level = clampv((int)d[6], 0, 2);
    r.host = d[7];
    r.me = d[8];
    int at = 10;
    for (int i = 0; i < d[9] && i < 4 && at + 4 <= len; i++) {
        Person& p = r.who[r.n];
        p.cid = d[at];
        p.local = d[at + 1];
        p.slot = d[at + 2] & 3;
        const int n = d[at + 3];
        if (at + 4 + n > len) break;
        p.prof = readBlob(d + at + 4, n, p.cid == r.me, p.local);
        at += 4 + n;
        r.n++;
    }
    s_room = r;
    if (!r.playing) {
        s_phase = ROOM;
        s_inMatch = false;
        makeHello(0);
    }
}

static void handle(const u8* d, int len) {
    static const int LEAST[] = {2, 10, 11, 9, 4 + (int)sizeof(Event), 3, 15, 3, 1, 2, 2, 9};
    if (d[0] < S_ERROR || d[0] > S_WELCOME || len < LEAST[d[0] - S_ERROR]) return;
    if (s_leaving && d[0] != S_WELCOME) return;
    switch (d[0]) {
        case S_WELCOME:
            if (s_phase == CONNECTING) s_phase = IDLE;
            s_leaving = false;
            memcpy(s_id, d + 1, 8);
            makeHello(s_phase == MATCH ? s_match.id : 0);  // si se corta, vuelve con este nombre
            break;
        case S_ERROR:
            s_error = (Error)clampv((int)d[1], 1, (int)ERR_TRIES);
            if (s_error == ERR_VERSION) s_want = false, s_phase = OFF;
            else if (s_phase == MATCH) {  // el partido ya no existe
                s_error = ERR_LOST;
                s_phase = IDLE;
                s_inMatch = false;
                makeHello(0);
            }
            break;
        case S_QUEUE: s_phase = QUEUED; break;
        case S_ROOM: onRoom(d, len); break;
        case S_START: onStart(d, len); break;
        case S_CLOCK:
            s_base = get32(d + 1);
            s_floor = get32(d + 5);
            s_cap = get32(d + 9);
            s_why = d[13];
            s_left = d[14];
            break;
        case S_EVENT: {
            const u8 from = d[1];
            const u16 count = get16(d + 2);
            bool known = false;
            if (from == s_match.me)
                for (int i = 0; i < s_sentN; i++)
                    if (s_sent[i].count == count) {
                        known = true;
                        if (s_syncing) s_sent[i].seen = true;
                        else {
                            memmove(s_sent + i, s_sent + i + 1, sizeof(Sent) * (s_sentN - i - 1));
                            s_sentN--;
                        }
                        break;
                    }
            if (known && !s_syncing) break;  // mía y ya hecha: solo era la confirmación
            In* in = pushIn(IN_EVENT);
            in->from = from;
            memcpy(&in->ev, d + 4, sizeof(Event));
            break;
        }
        case S_SYNCED: {
            // Jugadas mías que se quedaron por el camino: se repiten, aquí y en el servidor
            int k = 0;
            for (int i = 0; i < s_sentN; i++) {
                if (s_sent[i].seen) continue;
                s_sent[k] = s_sent[i];
                In* in = pushIn(IN_EVENT);
                in->from = s_match.me;
                in->ev = s_sent[k].ev;
                u8 m[3 + sizeof(Event)] = {C_EVENT};
                memcpy(m + 1, &s_sent[k].count, 2);
                memcpy(m + 3, &s_sent[k].ev, sizeof(Event));
                tx(m, sizeof(m));
                k++;
            }
            s_sentN = k;
            s_syncing = false;
            pushIn(IN_SYNCED);
            break;
        }
        case S_RELAY: {
            In* in = pushIn(IN_RELAY);
            in->from = d[1];
            memset(in->data, 0, sizeof(in->data));
            memcpy(in->data, d + 2, len - 2 < (int)sizeof(in->data) ? len - 2 : (int)sizeof(in->data));
            break;
        }
        case S_OWNER: {
            if (d[1] > 3) break;
            s_match.owner[d[1]] = d[2];
            In* in = pushIn(IN_OWNER);
            in->slot = d[1];
            in->from = d[2];
            break;
        }
        case S_GIVE:
            if (d[1] < 4) pushIn(IN_GIVE)->slot = d[1];
            break;
    }
}

// cert: hasta qué hora del servidor se sabe que no falta ningún S_CLOCK por recoger
static void updateClock(u32 cert, u32 certEpoch) {
    const u64 t = local();
    const double dt = s_lastFrame ? (double)(t - s_lastFrame) : 0;
    s_lastFrame = t;
    if (!s_offKnown) return;
    const double goal = s_offGoal;
    // Las correcciones, poco a poco (5 %): un salto se vería en la pelota
    if (!s_offSet || fabs(goal - s_off) > 1000) s_off = goal, s_offSet = true;
    else s_off += clampv(goal - s_off, -0.05 * dt, 0.05 * dt);
    auto at = [](double wall) {
        // (los relojes dan la vuelta a los 32 bits: la diferencia, no)
        const u32 w = (u32)(u64)(s64)wall;
        s32 m = (s32)(w - s_base);
        double v = m < 0 ? 0 : (double)m;
        if (v < s_floor) v = s_floor;
        return s_cap != 0xFFFFFFFF && v > s_cap ? (double)s_cap : v;
    };
    double m = at((double)t + s_off);
    // Ni un paso más allá de lo que el servidor ha confirmado. (Con "la última vez que llegó algo" no vale: al reconectar llega
    // el saludo antes que la hora nueva, y el reloj se adelantaba lo que hubiera durado la parada)
    if (certEpoch != s_epoch && s_rejoin) return;
    const double sure = at((double)(u32)(cert + HOLD));
    if (m > sure) m = sure;
    if (m > s_now || s_rejoin) s_now = m;
    s_rejoin = false;
}

// ------------------------------------------------------------------ API
static void readAddress() {
    static bool done = false;
    if (done) return;
    done = true;
#ifdef ONLINE_HOST
    static const char built[] = STR(ONLINE_HOST);  // "dominio" o "dominio:puerto"
    snprintf(s_host, sizeof(s_host), "%s", built);
    if (char* colon = strchr(s_host, ':')) {
        *colon = 0;
        s_port = atoi(colon + 1);
    }
#endif
    if (!save::directory()[0]) return;
    char path[300];
    snprintf(path, sizeof(path), "%sonline.txt", save::directory());
    FILE* f = fopen(path, "r");
    if (!f) return;
    char line[200] = "";
    if (fgets(line, sizeof(line), f)) {
        char host[96], where[64] = "/";
        int port = 80;
        if (sscanf(line, "%95s %d %63s", host, &port, where) >= 1) {
            strcpy(s_host, host);
            strcpy(s_path, where);
            s_port = port;
        }
    }
    fclose(f);
}

bool configured() {
    readAddress();
    return s_host[0] != 0;
}

void connect(const Profile* players, int n) {
    if (!configured()) {
        s_error = ERR_NO_HOST;
        return;
    }
    if (s_mutex == LWP_MUTEX_NULL) {
        LWP_MutexInit(&s_mutex, false);
    }
    s_mineN = clampv(n, 1, 3);
    for (int i = 0; i < s_mineN; i++) s_mine[i] = players[i];
    s_room = RoomInfo();
    s_match = MatchInfo();
    s_error = ERR_NONE;
    s_start = false;
    s_inMatch = false;
    s_fails = 0;
    s_ping = -1;
    makeHello(0);
    s_rx.tail = s_rx.head;
    s_seenEpoch = s_epoch;
    s_phase = CONNECTING;
    s_leaving = s_lost = s_syncing = false;
    s_restart = true;
    s_want = true;
    telemetry::setNetTask(netTask);
}

void leaveAll() {
    if (s_phase == OFF) return;
    tx1(C_LEAVE);  // así el servidor no espera a que vuelva
    s_want = false;
    s_phase = OFF;
    s_inMatch = s_start = false;
    s_match = MatchInfo();
}

void leaveRoom() {
    tx1(C_LEAVE);
    s_leaving = s_up;
    s_phase = s_up ? IDLE : CONNECTING;
    s_inMatch = s_start = false;
    s_room = RoomInfo();
    s_match = MatchInfo();
    makeHello(0);
}

void create() { tx1(C_CREATE); }
void join(int code) {
    u8 d[3] = {C_JOIN, (u8)(code >> 8), (u8)code};
    tx(d, 3);
}
void queue(bool doubles) { tx1(C_QUEUE, doubles); }
void setSlot(int k, int slot) { tx1(C_SLOT, k, slot); }
void setConfig(bool doubles, int rounds, int level) { tx1(C_CONFIG, doubles, rounds, level); }
void startMatch() { tx1(C_START); }
Phase phase() { return s_phase; }
Error error() {
    const Error e = s_error;
    s_error = ERR_NONE;
    return e;
}
const RoomInfo& room() { return s_room; }
int pingMs() { return s_ping; }
const MatchInfo& match() { return s_match; }
bool takeStart() {
    const bool r = s_start;
    s_start = false;
    return r;
}
double now() { return s_now * TICKS / UNIT; }
bool connected() { return s_up && local() < s_heardAt + 2 * HOLD; }
bool waiting(int* who, int* left) {
    if (s_phase != MATCH || (connected() && s_cap == 0xFFFFFFFF)) return false;
    *who = connected() ? s_why : s_match.me;
    *left = s_left;
    return true;
}
void alive(bool ready) {
    s_ready = ready;
    s_aliveAt = (u32)(local() / 10);
}

void send(const Event& e) {
    if (s_sentN == 8) {
        memmove(s_sent, s_sent + 1, sizeof(Sent) * 7);
        s_sentN--;
    }
    Sent& s = s_sent[s_sentN++];
    s.count = ++s_count;
    s.ev = e;
    s.seen = false;
    u8 m[3 + sizeof(Event)] = {C_EVENT};
    memcpy(m + 1, &s.count, 2);
    memcpy(m + 3, &e, sizeof(Event));
    if (!s_syncing) tx(m, sizeof(m));
}

void relay(const void* data, int len) {
    u8 m[65] = {C_RELAY};
    if (len > 64 || s_syncing) return;
    memcpy(m + 1, data, len);
    tx(m, len + 1);
}
void digest(const void* data, int len) {
    u8 m[65] = {C_DIGEST};
    if (len > 64) return;
    memcpy(m + 1, data, len);
    tx(m, len + 1);
}
bool receive(In& in) {
    if (s_rejoin && !s_lost) return false;  // primero, la hora
    if (s_lost) {
        s_lost = false;
        s_inTail = s_inHead;
        s_restart = true;  // al volver a entrar llega entero
        return false;
    }
    if (s_inTail == s_inHead) return false;
    in = s_in[s_inTail];
    s_inTail = (s_inTail + 1) % IN_MAX;
    return true;
}
void giveBack(int slot) {
    // No es una jugada del turno: no se guarda para repetirla (si se pierde, el servidor vuelve a pedirla)
    u8 m[3 + sizeof(Event)] = {C_EVENT};
    Event e;
    e.kind = EV_OWNER;
    e.player = (u8)slot;
    memcpy(m + 3, &e, sizeof(Event));
    tx(m, sizeof(m));
}

void frame() {
    if (s_phase == OFF) return;
    if (s_seenEpoch != s_epoch) {
        s_seenEpoch = s_epoch;
        s_leaving = false;
        // Conexión nueva con una sala a medias: la sala se ha perdido. En un partido, no: el servidor lo manda entero
        if (s_phase == ROOM || s_phase == QUEUED) {
            s_error = ERR_LOST;
            s_phase = CONNECTING;
        }
    }
    if (s_phase == CONNECTING && s_fails >= 3) {
        s_error = ERR_CONNECT;
        s_want = false;
        s_phase = OFF;
    }
    // Antes de recoger los mensajes: lo que entre mientras tanto cuenta para el frame siguiente
    LWP_MutexLock(s_mutex);
    const u32 cert = s_certWall, certEpoch = s_certEpoch;
    LWP_MutexUnlock(s_mutex);
    while (const Msg* m = s_rx.front()) {
        handle(m->d, m->len);
        s_rx.pop();
        if (s_phase == OFF) return;
    }
    updateClock(cert, certEpoch);
}

}  // namespace online
