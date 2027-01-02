#pragma once
// Telemetría por WiFi: la Wii abre el puerto TCP 4300 y envía todas las lecturas del mando
// a quien se conecte (tools/telemetry.py en el PC). Sirve para afinar el gesto del hachazo.
#include "engine/input.h"

namespace telemetry {

constexpr int PORT = 4300;

void init();  // arranca un hilo: inicia la red y espera conexiones (no bloquea el juego)
void push(int chan, const input::Sample& s);
// 0 = sin red, 1 = red lista (esperando PC), 2 = PC conectado
int status();
extern volatile u32 g_netBeat;
const char* ip();  // IP de la Wii ("" si no hay red)
s32 netListen(u16 port);     // socket de escucha con reintentos (-1 si falla)
bool readable(s32 sock);     // ¿hay algo que leer? (net_poll sin esperar)
bool canWrite(s32 sock);     // ¿se puede enviar sin quedarse esperando?
void setBlocking(s32 sock);
void setNonBlocking(s32 sock);
void note(const char* text); // manda una línea "# texto" al PC (depuración)
// Otra tarea para el único hilo de red (el online): devuelve los microsegundos que puede dormir el hilo después
void setNetTask(int (*task)());
void stop();                 // cierra los sockets (antes de saltar a otra versión)

}  // namespace telemetry
