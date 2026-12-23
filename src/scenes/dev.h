#pragma once
// Pruebas: arrancar en una escena concreta (START_SCENE), recorrer varias seguidas (SCENE_TOUR) y medidor de
// rendimiento (SHOW_PERF). En la versión para jugar no hace nada. Lista de escenas: docs/HARNESS.md.
class Scene;

namespace dev {
Scene* firstScene();
int scene();              // número de la escena de prueba en marcha (0 = juego normal)
bool touring();           // compilado con SCENE_TOUR
void update(float dt);    // recorrido: pasa a la siguiente escena cuando toca
void drawOverlay();       // encima de todo: marca del recorrido (la lee tools/review_sheet.py) y medidor
}  // namespace dev
