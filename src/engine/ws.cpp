#include "engine/ws.h"
#include <errno.h>
#include <gccore.h>
#include <network.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "engine/telemetry.h"

namespace ws {

static s32 s_sock = -1;
static u8 s_in[MAX_MSG + 16];
static int s_got = 0;
static const int OPEN_TIMEOUT_MS = 8000, SEND_TIMEOUT_MS = 2000;

static u32 nowMs() { return (u32)ticks_to_millisecs(gettime()); }

void close() {
    if (s_sock >= 0) net_close(s_sock);
    s_sock = -1;
    s_got = 0;
}
bool isOpen() { return s_sock >= 0; }

// Espera a que el socket admita datos: un envío bloqueante con la WiFi atascada dejaría colgado el hilo de red
static bool sendAll(const u8* p, int len) {
    const u32 t0 = nowMs();
    while (len > 0) {
        if (!telemetry::canWrite(s_sock)) {
            if (nowMs() - t0 > (u32)SEND_TIMEOUT_MS) return false;
            usleep(1000);
            continue;
        }
        s32 n = net_send(s_sock, p, len, 0);
        if (n == -EAGAIN) {
            usleep(1000);
            continue;
        }
        if (n <= 0) return false;
        p += n;
        len -= n;
    }
    return true;
}

bool open(const char* host, int port, const char* path) {
    close();
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    unsigned b[4];
    char tail;
    if (sscanf(host, "%u.%u.%u.%u%c", &b[0], &b[1], &b[2], &b[3], &tail) == 4) {
        a.sin_addr.s_addr = htonl((b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3]);
    } else {
        struct hostent* h = net_gethostbyname(host);
        if (!h || !h->h_addr_list || !h->h_addr_list[0]) return false;
        memcpy(&a.sin_addr, h->h_addr_list[0], 4);
    }
    s_sock = net_socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (s_sock < 0) return false;
    u32 one = 1;
    net_setsockopt(s_sock, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));  // sin esperar a juntar paquetes
    if (net_connect(s_sock, (struct sockaddr*)&a, sizeof(a)) < 0) {
        close();
        return false;
    }
    // (la clave puede ser fija: no es seguridad, solo demuestra que al otro lado hay un WebSocket)
    char req[384];
    int n = snprintf(req, sizeof(req),
                     "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: herri-kirolak\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                     "Sec-WebSocket-Key: aGVycmkta2lyb2xhay0wMQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", path, host);
    if (n >= (int)sizeof(req) || !sendAll((const u8*)req, n)) {
        close();
        return false;
    }
    // Cabecera de la respuesta, byte a byte hasta la línea vacía: lo que venga detrás ya son mensajes
    const u32 t0 = nowMs();
    char res[1024];
    int got = 0;
    while (got < (int)sizeof(res) - 1) {
        if (!telemetry::readable(s_sock)) {
            if (nowMs() - t0 > (u32)OPEN_TIMEOUT_MS) break;
            usleep(2000);
            continue;
        }
        s32 r = net_recv(s_sock, res + got, 1, 0);
        if (r <= 0) break;
        got += r;
        res[got] = 0;
        if (got >= 4 && memcmp(res + got - 4, "\r\n\r\n", 4) == 0) {
            if (strncmp(res, "HTTP/1.1 101", 12) == 0) return true;
            break;
        }
    }
    res[got < 60 ? got : 60] = 0;
    for (char* c = res; *c; c++)
        if (*c == '\r' || *c == '\n') *c = ' ';
    char note[96];
    snprintf(note, sizeof(note), "online: erantzun txarra: %.60s", res);
    telemetry::note(note);
    close();
    return false;
}

static bool frame(u8 op, const u8* data, int len) {
    static u8 f[MAX_MSG + 16];
    if (s_sock < 0 || len > MAX_MSG) return false;
    int n = 0;
    f[n++] = 0x80 | op;
    if (len < 126) f[n++] = 0x80 | len;
    else {
        f[n++] = 0x80 | 126;
        f[n++] = len >> 8;
        f[n++] = len & 255;
    }
    const u32 mask = (u32)gettime() * 2654435761u;  // el protocolo obliga a enmascarar lo que manda el cliente
    memcpy(f + n, &mask, 4);
    const u8* m = f + n;
    n += 4;
    for (int i = 0; i < len; i++) f[n + i] = data[i] ^ m[i & 3];
    if (sendAll(f, n + len)) return true;
    close();
    return false;
}

bool send(const u8* data, int len) { return frame(2, data, len); }

int receive(u8* out, int max) {
    if (s_sock < 0) return -1;
    while (true) {
        // ¿Hay un mensaje entero?
        if (s_got >= 2) {
            int len = s_in[1] & 127, head = 2;
            const u8 op = s_in[0] & 15;
            const bool odd = (s_in[1] & 128) || len == 127 || !(s_in[0] & 128);  // el servidor no manda nada así
            if (len == 126) {
                head = 4;
                len = s_got >= 4 ? (s_in[2] << 8) | s_in[3] : 0;
            }
            if (odd || len > MAX_MSG) {
                close();
                return -1;
            }
            if (s_got >= head && s_got >= head + len) {
                int ret = 0;
                if (op == 8) {
                    close();
                    return -1;
                }
                if (op == 9) {
                    static u8 pong[128];
                    const int k = len < 125 ? len : 125;
                    memcpy(pong, s_in + head, k);
                    if (!frame(10, pong, k)) return -1;
                } else if (op == 2 && len > 0 && len <= max) {
                    memcpy(out, s_in + head, len);
                    ret = len;
                }
                s_got -= head + len;
                memmove(s_in, s_in + head + len, s_got);
                if (ret) return ret;
                continue;
            }
        }
        if (!telemetry::readable(s_sock)) return 0;
        s32 n = net_recv(s_sock, s_in + s_got, sizeof(s_in) - s_got, 0);
        if (n <= 0) {
            close();
            return -1;
        }
        s_got += n;
    }
}

}  // namespace ws
