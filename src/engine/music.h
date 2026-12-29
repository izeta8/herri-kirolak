#pragma once
// Música en streaming (IMA ADPCM estéreo a 32 kHz) por la voz 0 de ASND. Dos fuentes:
//  - la canción de la intro, dentro del ejecutable (build.ps1 -Wii o -Music; tools/make_music.py). Sin ella, play() no hace nada;
//  - las canciones de los menús, en la carpeta musica/ junto al juego (SD o USB): las que diga musica/lista.txt, en orden
//    aleatorio (tools/make_menu_music.py y scripts/send-music.ps1). Sin ellas, los menús van en silencio.
// Las canciones tienen derechos: ninguna va al repositorio.

namespace music {
bool available();                     // ¿está la canción de la intro?
void play(float from, float volume);  // la de la intro, desde el segundo `from` (si suena una de los menús, antes la apaga)
void stop(float fade);                // apaga la de la intro en `fade` s
float time();                         // segundo de la intro que suena ahora; < 0 si no suena
void menu(bool on, float volume);     // cada fotograma: ¿toca una canción (menús y pantalla de victoria)? Empieza y se apaga sola
void reload();                        // hay lista nueva (llega por WiFi; se puede llamar desde otro hilo)
void update(float dt);                // cada fotograma (descomprime, fundidos)
void shutdown();                      // antes de soltar la SD: para todo
}  // namespace music
