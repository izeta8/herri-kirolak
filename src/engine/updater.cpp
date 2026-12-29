#include "engine/updater.h"
#include <asndlib.h>
#include <errno.h>
#include <fat.h>
#include <gccore.h>
#include <malloc.h>
#include <network.h>
#include <ogc/machine/processor.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wiiuse/wpad.h>
#include "booter_bin.h"
#include "engine/music.h"
#include "engine/nand.h"
#include "engine/save.h"
#include "engine/telemetry.h"

namespace updater {

static u8* const DOL_ADDR = (u8*)0x92000000;     // donde el cargador espera el DOL
static u8* const BOOTER_ADDR = (u8*)0x93000000;  // donde vive el cargador (tools/booter)
static const u32 MAX_DOL = 12 * 1024 * 1024;

static volatile bool s_ready = false;
static s32 s_server = -1, s_client = -1;
static u8 s_header[8];
static u8* s_buf = nullptr;
static u32 s_size = 0, s_got = 0;
static bool s_inBody = false;

// Comprobación básica de que lo recibido parece un DOL
static bool looksLikeDol(const u8* d, u32 size) {
    if (size < 0x100) return false;
    const u32* h = (const u32*)d;
    u32 entry = h[56];
    return entry >= 0x80000000 && entry < 0x81800000;
}

void open() {
    s_server = telemetry::netListen(PORT);
    char msg[48];
    snprintf(msg, sizeof(msg), "eguneratzea: portua %d -> %d", PORT, (int)s_server);
    telemetry::note(msg);
}

static void dropClient() {
    if (s_client >= 0) net_close(s_client);
    s_client = -1;
    if (!s_ready) {
        free(s_buf);
        s_buf = nullptr;
    }
}

// Solo se puede leer lo de los Miis: /shared2, los contenidos compartidos (/shared1) y los títulos del Menú Wii y del
// Canal Mii (donde puede estar RFL_Res.dat). Nada de cuentas, tienda ni partidas guardadas.
static bool allowedPull(const char* path) {
    static const char* const OK[] = {"/shared2/menu/", "/shared2/FaceLib/", "/shared1/", "/title/00000001/00000002/",
                                     "/title/00010002/48414341/", "/title/00010002/48414345/", "/title/00010002/4841434a/",
                                     "/title/00010002/48414350/"};
    for (const char* p : OK)
        if (strncmp(path, p, strlen(p)) == 0) return true;
    return false;
}

// "HKPL" + longitud + ruta: manda al PC un fichero de /shared2 de la NAND (solo lectura). Sirve para copiar las piezas
// de los Miis (RFL_Res.dat) y la base de datos (RFL_DB.dat) a la NAND de Dolphin y probar allí. Respuesta: u32 tamaño
// (0 = no se pudo) y los datos.
static void servePull() {
    u32 len = (s_header[4] << 24) | (s_header[5] << 16) | (s_header[6] << 8) | s_header[7];
    char path[96];
    u32 size = 0;
    u8* data = nullptr;
    if (len > 0 && len < sizeof(path)) {
        u32 got = 0;
        while (got < len) {
            s32 n = net_recv(s_client, path + got, len - got, 0);
            if (n <= 0) break;
            got += n;
        }
        path[got] = 0;
        if (got == len && allowedPull(path) && !strstr(path, "..")) data = path[len - 1] == '/' ? nand::listDir(path, &size) : nand::readFile(path, &size);
    }
    char msg[128];
    snprintf(msg, sizeof(msg), "nand: %s -> %u byte (err %d)", len < sizeof(path) ? path : "?", (unsigned)(data ? size : 0), (int)nand::lastError());
    telemetry::note(msg);
    u8 hdr[4] = {(u8)(size >> 24), (u8)(size >> 16), (u8)(size >> 8), (u8)size};
    if (!data) hdr[0] = hdr[1] = hdr[2] = hdr[3] = 0;
    net_send(s_client, hdr, 4, 0);
    for (u32 sent = 0; data && sent < size;) {
        s32 n = net_send(s_client, data + sent, size - sent > 16384 ? 16384 : size - sent, 0);
        if (n <= 0) break;
        sent += n;
    }
    free(data);
    usleep(50000);
    dropClient();
}

static bool recvAll(void* dst, u32 len) {
    for (u32 got = 0; got < len;) {
        s32 n = net_recv(s_client, (u8*)dst + got, len - got, 0);
        if (n <= 0) return false;
        got += n;
    }
    return true;
}

// "HKFL": una canción de los menús (o lista.txt) para la carpeta musica/ del juego. Solo nombres sencillos y solo ahí
static bool songName(const char* s) {
    if (strcmp(s, "lista.txt") == 0) return true;
    const size_t n = strlen(s);
    if (n < 5 || strcmp(s + n - 4, ".adp") != 0) return false;
    for (size_t i = 0; i < n - 4; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-')) return false;
    return true;
}

static void serveSong() {
    const u32 size = (s_header[4] << 24) | (s_header[5] << 16) | (s_header[6] << 8) | s_header[7];
    static u8 chunk[32768] ATTRIBUTE_ALIGN(32);
    char name[41] = "", path[340];
    const bool valid = recvAll(name, 40) && songName(name) && size > 0 && size <= MAX_DOL;
    const bool list = strcmp(name, "lista.txt") == 0;
    const char* reply = "ERR\n";
    struct stat st;
    if (valid && !save::directory()[0]) reply = "NODI";
    else if (valid) {
        snprintf(path, sizeof(path), "%smusica", save::directory());
        mkdir(path, 0777);
        snprintf(path, sizeof(path), "%smusica/%s", save::directory(), name);
        reply = !list && stat(path, &st) == 0 && (u32)st.st_size == size ? "HAVE" : "SEND";
    }
    net_send(s_client, reply, 4, 0);
    if (strcmp(reply, "SEND") == 0) {
        // Se escribe encima: con remove() + rename() de libfat el fichero desaparecía (docs/WII-NOTAS.md). Si se corta, el
        // tamaño no cuadra y la próxima vez se vuelve a pedir
        FILE* f = fopen(path, "wb");
        if (f) setvbuf(f, nullptr, _IONBF, 0);
        bool ok = f != nullptr;
        for (u32 got = 0; ok && got < size;) {
            const u32 n = size - got < sizeof(chunk) ? size - got : sizeof(chunk);
            ok = recvAll(chunk, n) && fwrite(chunk, 1, n, f) == n;
            got += n;
        }
        if (f && fclose(f) != 0) ok = false;
        if (ok && list) music::reload();
        char msg[96];
        snprintf(msg, sizeof(msg), "musika: %s %s", name, ok ? "jasota" : "EZIN gorde");
        telemetry::note(msg);
        net_send(s_client, ok ? "OK\n" : "ERR", 3, 0);
    }
    usleep(50000);
    dropClient();
}

void poll() {
    if (s_server < 0 || s_ready) return;
    if (s_client < 0) {
        struct sockaddr_in client;
        socklen_t len = sizeof(client);
        s32 c = net_accept(s_server, (struct sockaddr*)&client, &len);  // no bloqueante
        if (c < 0) return;  // nadie quiere conectar
        telemetry::setBlocking(c);
        char msg[48];
        snprintf(msg, sizeof(msg), "eguneratzea: konexioa %d", (int)c);
        telemetry::note(msg);
        s_client = c;
        s_got = 0;
        s_inBody = false;
    }
    // Lee lo que haya llegado, sin quedarse esperando
    for (int chunk = 0; chunk < 64; chunk++) {
        if (!telemetry::readable(s_client)) return;
        u8* dst;
        u32 want;
        if (!s_inBody) {
            dst = s_header + s_got;
            want = 8 - s_got;
        } else {
            dst = s_buf + s_got;
            want = s_size - s_got;
            if (want > 32768) want = 32768;
        }
        s32 n = net_recv(s_client, dst, want, 0);
        if (n <= 0) {
            dropClient();
            return;
        }
        s_got += n;
        if (!s_inBody && s_got == 8 && memcmp(s_header, "HKPL", 4) == 0) {
            servePull();
            return;
        }
        if (!s_inBody && s_got == 8 && memcmp(s_header, "HKFL", 4) == 0) {
            serveSong();
            return;
        }
        if (!s_inBody && s_got == 8) {
            s_size = (s_header[4] << 24) | (s_header[5] << 16) | (s_header[6] << 8) | s_header[7];
            if (memcmp(s_header, "HKUP", 4) != 0 || s_size > MAX_DOL || !(s_buf = (u8*)memalign(32, s_size))) {
                dropClient();
                return;
            }
            s_inBody = true;
            s_got = 0;
        } else if (s_inBody && s_got == s_size) {
            telemetry::note("eguneratzea: DOL osoa jasota");
            if (looksLikeDol(s_buf, s_size)) {
                net_send(s_client, "OK\n", 3, 0);
                s_ready = true;
            } else {
                net_send(s_client, "ERR\n", 4, 0);
            }
            usleep(50000);
            dropClient();
            return;
        }
    }
}

bool ready() { return s_ready; }

void launch() {
    music::shutdown();
    ASND_End();
    for (int i = 0; i < 4; i++) WPAD_Rumble(i, 0);
    fatUnmount("sd:/");
    fatUnmount("usb:/");
    telemetry::stop();
    if (s_server >= 0) net_close(s_server);
    usleep(100000);
    net_deinit();

    memmove(DOL_ADDR, s_buf, s_size);
    DCFlushRange(DOL_ADDR, s_size);
    memcpy(BOOTER_ADDR, booter_bin, booter_bin_size);
    DCFlushRange(BOOTER_ADDR, booter_bin_size);
    ICInvalidateRange(BOOTER_ADDR, booter_bin_size);

    VIDEO_SetBlack(true);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
    u32 level;
    _CPU_ISR_Disable(level);
    (void)level;
    ((void (*)(void))BOOTER_ADDR)();
}

}  // namespace updater
