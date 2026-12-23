#pragma once
// Elementos de interfaz estilo Wii Sports / Wii Party (cristal perla abombado, cintas celestes, rayado fino Wii,
// tarjetas ilustradas, cursor con giro y LEDs de jugador), manejados con cruceta + A/B y puntero IR del Wii Remote.
#include "engine/math.h"

namespace ui {

enum Icon {
    ICON_NONE,
    ICON_SPORTS,
    ICON_PLAYERS,
    ICON_RECORDS,
    ICON_SETTINGS,
    ICON_EXIT,
    ICON_HOME,
    ICON_POSITION,
    ICON_AIZKO,
    ICON_PALA,
    ICON_LOCK,
    ICON_STAR,
};

void background(float t);
// El juego puede poner su propio fondo de menús (p. ej. el escenario en 3D); ui no sabe nada del juego.
void setBackground(void (*draw)(float t));

// Cabecera estilo Wii Sports Resort / Wii Party (cinta azul celeste superior con insignia circular e icono)
void header(const char* title, Icon icon = ICON_NONE);
// Indicador de pasos integrado a la derecha de la cabecera
void stepIndicator(int cur, int total, const char* stepName);

// Panel de cristal perla con rayado horizontal fino estilo menú Wii
void panel(float x, float y, float w, float h, Color c = 0xFFFFFFF0);
// Cápsula/botón abombado brillante estilo Wii (sombra doble, degradado nacarado, brillo superior, halo y barrido)
void glassPill(float x, float y, float w, float h, float r, float glow, float flash = 0);
// Fila de lista estilo Wii (el contenido lo dibuja quien la usa); anim 0..1 = elegida
void row(float x, float y, float w, float h, float anim);
// Botón grande y redondeado. `anim` 0..1 = cuánto está seleccionado (para animarlo).
void button(float cx, float cy, float w, float h, const char* label, float anim, bool enabled = true,
            const char* sub = nullptr, Color accent = 0x1E98F0FF);
// Icono redondo de botón del Wii Remote (A, B, +, 1...)
void buttonIcon(float cx, float cy, const char* letter, float r = 15, Color c = 0x1E98F0FF);
// Flecha arriba / abajo de la cruceta (para decir qué tecla es)
void dpadIcon(float cx, float cy, bool up, float r = 15, Color c = 0x1E98F0FF);
// Botón circular con flecha (estilo selector de Mii de Wii Sports Resort)
void circleArrow(float cx, float cy, float r, bool right, float hover = 0);
// Icono vectorial limpio (para cabecera, tarjetas y botones)
void drawIcon(Icon icon, float cx, float cy, float size, Color c);
// Barra de 4 LEDs del Wii Remote ([■][ ][ ][ ] para P1..P4)
void remoteLeds(float cx, float cy, int playerIdx, bool compact = false);
// Ilustración 2D del Wii Remote (HOME, reconectar mando)
void wiimote2D(float x, float y, float scale, int activeLed = -1, float pulse = 0);
// Medalla de puesto (1 = oro, 2 = plata, 3 = bronce)
void medal(float cx, float cy, float r, int rank);
// Cinta de aviso en partida estilo Wii Sports ("Prest?", "Hasi!", "Amaitu!"…)
void banner(const char* title, const char* sub, float cy, float alpha, float scale = 1.0f, Color accent = 0x1E98F0FF);

// Barra inferior estilo Wii: botón Atzera a la izquierda (clickable con el puntero) y ayudas (A)/(+) a la derecha
void hints(const char* aLabel, const char* bLabel = nullptr, const char* plusLabel = nullptr);
// True si el puntero acaba de pulsar A sobre el botón Atzera de hints() (para escenas sin ListMenu)
bool backClicked(unsigned down);

void fade(float a, Color c = 0x000000FF);
void colorDot(float cx, float cy, float r, Color c);
// Pila del mando: 4 rayas (verde, amarillo con 1, rojo con 0)
void battery(float x, float y, int bars);
// Formatea un tiempo en ms como "12.34" o "1:02.34"
void formatTime(unsigned ms, char* out, int size);

// ---------- Puntero IR ----------
// El de cualquier Wii Remote que apunte a la pantalla; manda el último que se movió o pulsó algo.
struct Pointer {
    bool valid = false;
    float x = 0, y = 0;
    int pad = 0;
};
void updatePointer();                 // una vez por frame, antes de la escena (scenes::frame)
const Pointer& pointer();
bool pointerOver(float x, float y, float w, float h);  // rectángulo con la esquina arriba a la izquierda
void usePointer();                    // la escena usa el puntero este frame: se dibujan las manos
void drawPointers();                  // al final del frame (scenes::frame), si alguien lo pidió
void pointerHand(float x, float y, int pad);  // la mano del puntero de ese mando (tutoriales)
void hoverFeedback();                 // clic y vibración corta al pasar el puntero a otro botón

// Lista (o cuadrícula) de opciones navegable con la cruceta o con el puntero
struct ListMenu {
    int sel = 0;
    int count = 0;
    int cols = 0;          // si > 1: navegación en cuadrícula (←/→ ±1, ↑/↓ ±cols)
    float anim[16] = {};
    float press[16] = {};  // 1 al pulsar A (el botón se hunde y destella), baja solo
    float age = 0;         // s desde que se creó (entrada en cascada de los botones)
    bool horizontal = false;
    bool enabled[16];
    // Rectángulos de las opciones (los pone el dibujo con place(), menuButton() o menuCard()) para el puntero
    float rx[16], ry[16], rw[16], rh[16];
    bool placed[16] = {};
    ListMenu() { for (bool& e : enabled) e = true; }
    void place(int i, float x, float y, float w, float h);
    int hovered() const;  // opción bajo el puntero, −1 si ninguna
    // Devuelve el índice elegido con A, -2 si se pulsa B (o el botón Atzera con puntero), -1 en otro caso
    int update(float dt, unsigned down);
};

// Diálogo "¿Seguro?" (Bai / Ez) estilo Wii con rayado fino; empieza con "Ez" elegido
struct Confirm {
    bool open = false;
    int action = 0;  // lo que se hará si dice que sí (lo decide quien lo usa)
    ListMenu menu;
    void ask(int what);
    int update(float dt, unsigned down);  // 1 = sí, 0 = no (o B), −1 = sigue abierto
    void draw(const char* question);
};

// Botón cápsula de una ListMenu: lo dibuja y apunta su rectángulo para el puntero
void menuButton(ListMenu& m, int i, float cx, float cy, float w, float h, const char* label, const char* sub = nullptr);
// Tarjeta visual estilo Wii Sports Resort / Wii Party (con icono o ilustración personalizada)
void menuCard(ListMenu& m, int i, float cx, float cy, float w, float h, const char* title, const char* sub,
              Color accent, Icon icon = ICON_NONE,
              void (*drawArt)(float x, float y, float w, float h, float anim, bool enabled) = nullptr);

}  // namespace ui
