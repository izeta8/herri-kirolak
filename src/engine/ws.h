#pragma once
// Cliente WebSocket mínimo (RFC 6455) sobre TCP sin cifrar, para hablar con el servidor del online a través de Cloudflare.
// Solo desde el hilo de red (telemetry.cpp). Conectar bloquea ese hilo; enviar y recibir, no.
#include <gctypes.h>

namespace ws {
constexpr int MAX_MSG = 2048;  // mensaje más grande que se acepta

bool open(const char* host, int port, const char* path);
void close();
bool isOpen();
bool send(const u8* data, int len);   // un mensaje binario; false = conexión rota
int receive(u8* out, int max);        // > 0 bytes de un mensaje; 0 = nada todavía; < 0 = conexión rota
}  // namespace ws
