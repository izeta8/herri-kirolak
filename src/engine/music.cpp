#include "engine/music.h"
#include <asndlib.h>
#include <gccore.h>
#include <malloc.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "engine/math.h"
#include "engine/save.h"
#include "engine/telemetry.h"
#include "engine/tuning.h"

#ifdef MUSIC_EMBED
__asm__(
    ".section .rodata\n"
    ".balign 32\n.global hk_music\nhk_music: .incbin \"../musica/intro.adp\"\n.global hk_music_end\nhk_music_end:\n"
    ".balign 4\n.previous\n");
extern "C" const u8 hk_music[], hk_music_end[];
static u32 introSize() { return hk_music_end - hk_music; }
#else
static const u8 hk_music[1] = {0};
static u32 introSize() { return 0; }
#endif

namespace music {

static const int VOICE = 0;  // los efectos cogen primero las demás (ASND_GetFirstUnusedVoice)
static const int RATE = 32000, BLOCK = 1024, BLOCK_FRAMES = 1017;
static const int BUF_FRAMES = 2048, BUFS = 10;  // 64 ms cada uno: aguanta parones de medio segundo largo
static s16 s_buf[BUFS][BUF_FRAMES * 2] ATTRIBUTE_ALIGN(32);
static s16 s_dec[BLOCK_FRAMES * 2];
static int s_fill = 0, s_block = 0, s_decPos = BLOCK_FRAMES;  // s_fill: el siguiente que se rellena
static volatile int s_next = 0, s_ready = 0;                  // el siguiente que se le da a ASND y cuántos hay listos
static volatile bool s_starved = false;                       // se quedó sin datos
static bool s_playing = false;
// Lo que suena: los datos, cuántos hay ya en memoria (los de la SD van llegando) y cuántos serán
static const u8* s_src = nullptr;
static volatile u32 s_have = 0, s_total = 0;
static bool s_isMenu = false;
static float s_from = 0, s_vol = 1, s_gain = 1, s_fadeRate = 0;

static const s16 STEPS[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253,
    279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const s8 INDEX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int numBlocks() { return s_total / BLOCK; }
static int readyBlocks() { return s_have / BLOCK; }

// Bloque IMA de WAV: por canal, muestra (16 bits LE) e índice; luego 4 bytes de cada canal por turnos (8 muestras, el nibble bajo antes)
static void decodeBlock(const u8* b) {
    for (int ch = 0; ch < 2; ch++) {
        int pred = (s16)(b[ch * 4] | b[ch * 4 + 1] << 8), idx = clampv((int)b[ch * 4 + 2], 0, 88);
        s16* out = s_dec + ch;
        *out = (s16)pred;
        out += 2;
        const u8* p = b + 8 + ch * 4;
        for (int g = 0; g < (BLOCK - 8) / 8; g++, p += 8)
            for (int k = 0; k < 8; k++) {
                const int n = (p[k >> 1] >> ((k & 1) * 4)) & 15, step = STEPS[idx];
                int d = step >> 3;
                if (n & 1) d += step >> 2;
                if (n & 2) d += step >> 1;
                if (n & 4) d += step;
                pred = clampv(n & 8 ? pred - d : pred + d, -32768, 32767);
                idx = clampv(idx + INDEX[n & 7], 0, 88);
                *out = (s16)pred;
                out += 2;
            }
    }
}

static bool fill(s16* out) {
    if (s_block >= numBlocks() && s_decPos >= BLOCK_FRAMES) return false;
    if (s_block + 3 > readyBlocks() && s_have < s_total) return false;  // un búfer gasta como mucho 3 bloques: aún no han llegado
    for (int i = 0; i < BUF_FRAMES; i++) {
        if (s_decPos >= BLOCK_FRAMES && s_block < numBlocks()) {
            decodeBlock(s_src + s_block++ * BLOCK);
            s_decPos = 0;
        }
        const bool ok = s_decPos < BLOCK_FRAMES;
        *out++ = ok ? s_dec[s_decPos * 2] : 0;
        *out++ = ok ? s_dec[s_decPos * 2 + 1] : 0;
        if (ok) s_decPos++;
    }
    DCFlushRange(out - BUF_FRAMES * 2, sizeof(s_buf[0]));
    return true;
}

// Lo llama ASND desde una interrupción mientras tenga libre el segundo búfer: aquí solo se entrega uno ya relleno y
// lo de descomprimir queda para update(), que no corta a nadie
static void onNeed(s32 voice) {
    if (s_ready == 0) {
        s_starved = true;
        return;
    }
    if (ASND_AddVoice(voice, s_buf[s_next], sizeof(s_buf[0])) != SND_OK) return;
    s_next = (s_next + 1) % BUFS;
    s_ready = s_ready - 1;
}

// Rellena lo que ya ha sonado. Los dos últimos entregados aún los está leyendo ASND
static bool refill() {
    while (s_ready < BUFS - 2) {
        if (!fill(s_buf[s_fill])) return false;
        s_fill = (s_fill + 1) % BUFS;
        const u32 level = IRQ_Disable();
        s_ready = s_ready + 1;
        IRQ_Restore(level);
    }
    return true;
}

static void start(const u8* src, bool isMenu, float from, float volume) {
    ASND_StopVoice(VOICE);
    s_src = src;
    s_isMenu = isMenu;
    s_block = clampv((int)(from * RATE / BLOCK_FRAMES), 0, numBlocks() - 1);
    s_from = s_block * (float)BLOCK_FRAMES / RATE;
    s_decPos = BLOCK_FRAMES;
    s_vol = volume;
    s_gain = 1;
    s_fadeRate = 0;
    s_fill = s_next = s_ready = 0;
    s_starved = false;
    refill();
    if (s_ready == 0) return;
    s_next = 1;
    s_ready = s_ready - 1;
    s_playing = true;
    const int v = clampv((int)(volume * 255), 0, 255);
    ASND_SetVoice(VOICE, VOICE_STEREO_16BIT_BE, RATE, 0, s_buf[0], sizeof(s_buf[0]), v, v, onNeed);
}

static void fadeOut(float fade) {
    if (s_playing && s_fadeRate <= 0) s_fadeRate = 1.0f / fmaxf(fade, 0.01f);
}

// --- Canciones de los menús: un hilo lee la que toca de la SD a memoria, para que la lectura nunca pare la imagen ---
static const int MAX_SONGS = 64, NAME = 40;
static const u32 CHUNK = 32 * 1024, START_BYTES = 128 * 1024;  // con 4 s leídos ya puede empezar
static const u32 MAX_SONG = 11 * 1024 * 1024;
static char s_songs[MAX_SONGS][NAME];
static int s_numSongs = 0, s_pos = 0;
static volatile bool s_reload = true;
static u8* s_song = nullptr;  // siempre el mismo trozo de memoria, del tamaño de la canción más larga
static u32 s_songCap = 0;
static char s_path[300];
static lwp_t s_thread = LWP_THREAD_NULL;
static volatile bool s_abort = false;
static bool s_loading = false;
static float s_menuVol = 0;  // volumen que pide la escena
static bool s_pending = false;  // la de la intro espera a que se apague la del menú
static float s_pendFrom = 0, s_pendVol = 0;

static void* loader(void*) {
    FILE* f = fopen(s_path, "rb");
    u32 got = 0;
    if (f) {
        setvbuf(f, nullptr, _IONBF, 0);
        while (got < s_total && !s_abort) {
            const u32 want = s_total - got < CHUNK ? s_total - got : CHUNK;
            if (fread(s_song + got, 1, want, f) != want) break;
            got += want;
            s_have = got;
        }
        fclose(f);
    }
    if (got < s_total) s_total = got;  // no se pudo leer entera: suena lo que haya
    return nullptr;
}

static void joinLoader() {
    if (s_thread == LWP_THREAD_NULL) return;
    s_abort = true;
    LWP_JoinThread(s_thread, nullptr);
    s_thread = LWP_THREAD_NULL;
    s_abort = false;
}

static u32 songSize(const char* name) {
    snprintf(s_path, sizeof(s_path), "%smusica/%s", save::directory(), name);
    struct stat st;
    if (stat(s_path, &st) != 0 || st.st_size < (off_t)START_BYTES) return 0;
    return st.st_size > (off_t)MAX_SONG ? MAX_SONG : (u32)st.st_size / BLOCK * BLOCK;
}

static void shuffle() {
    const int last = s_numSongs - 1;
    u32 seed = (u32)gettime() ^ (u32)(gettime() >> 20);  // azar propio: rand() sale igual en cada arranque (World::build pone su semilla)
    char prev[NAME];
    strcpy(prev, s_songs[last]);
    for (int i = last; i > 0; i--) {
        seed = seed * 1664525u + 1013904223u;
        const int j = (seed >> 16) % (i + 1);
        if (j == i) continue;
        char tmp[NAME];
        memcpy(tmp, s_songs[i], NAME);
        memcpy(s_songs[i], s_songs[j], NAME);
        memcpy(s_songs[j], tmp, NAME);
    }
    if (last > 0 && strcmp(s_songs[0], prev) == 0) {  // que no repita la que acaba de sonar
        memcpy(s_songs[0], s_songs[last], NAME);
        memcpy(s_songs[last], prev, NAME);
    }
    s_pos = 0;
}

static void readList() {
    s_reload = false;
    s_numSongs = 0;
    if (!save::directory()[0]) return;
    snprintf(s_path, sizeof(s_path), "%smusica/lista.txt", save::directory());
    FILE* f = fopen(s_path, "r");
    if (!f) return;
    char line[96];
    u32 biggest = 0;
    while (s_numSongs < MAX_SONGS && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || strlen(line) >= NAME || strchr(line, '/')) continue;
        const u32 size = songSize(line);
        if (!size) continue;
        if (size > biggest) biggest = size;
        strcpy(s_songs[s_numSongs++], line);
    }
    fclose(f);
    if (biggest > s_songCap) {
        free(s_song);
        s_song = (u8*)memalign(32, biggest);
        s_songCap = s_song ? biggest : 0;
    }
    if (!s_song) s_numSongs = 0;
    if (s_numSongs) shuffle();
    char msg[64];
    snprintf(msg, sizeof(msg), "musika: %d abesti, %u KB", s_numSongs, (unsigned)(s_songCap / 1024));
    telemetry::note(msg);
}

static void loadNext() {
    joinLoader();
    if (s_reload) readList();
    if (!s_numSongs) return;
    if (s_pos >= s_numSongs) shuffle();
    const u32 size = songSize(s_songs[s_pos]);
    char msg[80];
    snprintf(msg, sizeof(msg), "musika: %s (%u KB)", s_songs[s_pos], (unsigned)(size / 1024));
    telemetry::note(msg);
    s_pos++;
    if (!size || size > s_songCap) return;
    s_have = 0;
    s_total = size;
    if (LWP_CreateThread(&s_thread, loader, nullptr, nullptr, 32 * 1024, 40) < 0) {
        s_thread = LWP_THREAD_NULL;
        return;
    }
    s_loading = true;
}

void menu(bool on, float volume) {
    s_menuVol = volume;
    if (!on) {
        s_loading = false;
        if (s_isMenu) fadeOut(tuning::MENU_MUSIC_FADE);
        return;
    }
    if (s_playing || s_pending) return;
    if (!s_loading) {
        if (s_numSongs || s_reload) loadNext();
    } else if (s_have >= START_BYTES || s_have >= s_total) {
        s_loading = false;
        if (s_total >= START_BYTES) start(s_song, true, 0, s_menuVol);
    }
}

void reload() { s_reload = true; }

void shutdown() {
    joinLoader();
    ASND_StopVoice(VOICE);
    s_playing = s_loading = s_pending = false;
    s_numSongs = 0;
    s_reload = false;
}

// --- La de la intro ---
bool available() { return introSize() > 0; }

static void startIntro(float from, float volume) {
    s_pending = false;
    s_loading = false;
    joinLoader();  // s_total y s_have son de los dos: que el hilo no los toque ya
    s_have = s_total = introSize();
    start(hk_music, false, from, volume);
}

void play(float from, float volume) {
    if (!available()) return;
    if (s_playing && s_isMenu) {
        s_pending = true;
        s_pendFrom = from;
        s_pendVol = volume;
        fadeOut(0.3f);
        return;
    }
    startIntro(from, volume);
}

void stop(float fade) {
    s_pending = false;
    if (!s_isMenu) fadeOut(fade);
}

float time() {
    if (s_pending) return s_pendFrom;
    return s_playing && !s_isMenu ? s_from + ASND_GetTimerVoice(VOICE) / 1000.0f : -1.0f;
}

void update(float dt) {
    if (s_playing) {
        refill();
        if (s_block >= numBlocks() && s_decPos >= BLOCK_FRAMES && s_starved && s_ready == 0) s_playing = false;  // se acabó
        s_starved = false;
        if (s_playing && s_isMenu && s_fadeRate <= 0 && fabsf(s_vol - s_menuVol) > 0.004f) {  // de la fiesta a los menús: baja poco a poco
            s_vol = approach(s_vol, s_menuVol, 3, dt);
            const int v = (int)(s_vol * 255);
            ASND_ChangeVolumeVoice(VOICE, v, v);
        }
        if (s_playing && s_fadeRate > 0) {
            s_gain -= dt * s_fadeRate;
            if (s_gain <= 0) {
                s_playing = false;
                ASND_StopVoice(VOICE);
            } else {
                const int v = (int)(s_vol * s_gain * 255);
                ASND_ChangeVolumeVoice(VOICE, v, v);
            }
        }
    }
    if (s_pending && !s_playing) startIntro(s_pendFrom, s_pendVol);
}

}  // namespace music
