#pragma once
// La canción de la intro, en streaming desde memoria (IMA ADPCM, tools/make_music.py). Solo está en las versiones compiladas
// con la canción (build.ps1 -Wii o -Music): tiene derechos y no va al repositorio. Sin ella, todo esto no hace nada.

namespace music {
bool available();
void play(float from, float volume);  // desde el segundo `from`
void stop(float fade);                // se apaga en `fade` s
float time();                         // segundo de la canción que suena ahora; < 0 si no suena
void update(float dt);                // cada fotograma (fundido)
}  // namespace music
