#include "engine/music.h"
#include <asndlib.h>
#include <gccore.h>
#include "engine/math.h"

#ifdef MUSIC_EMBED
__asm__(
    ".section .rodata\n"
    ".balign 32\n.global hk_music\nhk_music: .incbin \"../musica/intro.adp\"\n.global hk_music_end\nhk_music_end:\n"
    ".balign 4\n.previous\n");
extern "C" const u8 hk_music[], hk_music_end[];
#endif

namespace music {

#ifdef MUSIC_EMBED

static const int VOICE = 0;  // los efectos cogen primero las demás (ASND_GetFirstUnusedVoice)
static const int RATE = 32000, BLOCK = 1024, BLOCK_FRAMES = 1017;
static const int BUF_FRAMES = 2048, BUFS = 10;  // 64 ms cada uno: aguanta parones de medio segundo largo
static s16 s_buf[BUFS][BUF_FRAMES * 2] ATTRIBUTE_ALIGN(32);
static s16 s_dec[BLOCK_FRAMES * 2];
static int s_fill = 0, s_block = 0, s_decPos = BLOCK_FRAMES;  // s_fill: el siguiente que se rellena
static volatile int s_next = 0, s_ready = 0;                  // el siguiente que se le da a ASND y cuántos hay listos
static volatile bool s_starved = false;                       // se quedó sin datos
static bool s_playing = false;
static float s_from = 0, s_vol = 1, s_gain = 1, s_fadeRate = 0;

static const s16 STEPS[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253,
    279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const s8 INDEX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int numBlocks() { return (hk_music_end - hk_music) / BLOCK; }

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
    for (int i = 0; i < BUF_FRAMES; i++) {
        if (s_decPos >= BLOCK_FRAMES && s_block < numBlocks()) {
            decodeBlock(hk_music + s_block++ * BLOCK);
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

bool available() { return true; }

void play(float from, float volume) {
    ASND_StopVoice(VOICE);
    s_block = clampv((int)(from * RATE / BLOCK_FRAMES), 0, numBlocks() - 1);
    s_from = s_block * (float)BLOCK_FRAMES / RATE;
    s_decPos = BLOCK_FRAMES;
    s_vol = volume;
    s_gain = 1;
    s_fadeRate = 0;
    s_fill = s_next = s_ready = 0;
    s_starved = false;
    refill();
    s_next = 1;
    s_ready = s_ready - 1;
    s_playing = true;
    const int v = clampv((int)(volume * 255), 0, 255);
    ASND_SetVoice(VOICE, VOICE_STEREO_16BIT_BE, RATE, 0, s_buf[0], sizeof(s_buf[0]), v, v, onNeed);
}

void stop(float fade) {
    if (s_playing && s_fadeRate <= 0) s_fadeRate = 1.0f / fmaxf(fade, 0.01f);
}

float time() { return s_playing ? s_from + ASND_GetTimerVoice(VOICE) / 1000.0f : -1.0f; }

void update(float dt) {
    if (!s_playing) return;
    const bool more = refill();
    if (!more && s_starved && s_ready == 0) s_playing = false;  // se acabó
    s_starved = false;
    if (!s_playing || s_fadeRate <= 0) return;
    s_gain -= dt * s_fadeRate;
    if (s_gain <= 0) {
        s_playing = false;
        ASND_StopVoice(VOICE);
        return;
    }
    const int v = (int)(s_vol * s_gain * 255);
    ASND_ChangeVolumeVoice(VOICE, v, v);
}

#else

bool available() { return false; }
void play(float, float) {}
void stop(float) {}
float time() { return -1; }
void update(float) {}

#endif

}  // namespace music
