#pragma once
// Generado por tools/gen_logo.py: no editar. Piezas del logo (la última, la txapela): casilla de la textura y centro
constexpr float LOGO_CELL_W = 136, LOGO_CELL_H = 128, LOGO_CELL_U = 0.199219f, LOGO_CELL_V = 0.333333f;
constexpr int LOGO_COLS = 5;
struct LogoPiece { int cell; float x, y; };
constexpr LogoPiece LOGO[] = {
    {0, -138.9f, 64.0f},
    {1, -58.0f, 64.0f},
    {2, 19.0f, 64.0f},
    {2, 100.8f, 64.0f},
    {3, 162.6f, 64.0f},
    {4, -267.4f, 146.0f},
    {5, -192.8f, 146.0f},
    {6, -119.4f, 146.0f},
    {7, -20.0f, 146.0f},
    {8, 71.9f, 146.0f},
    {9, 165.2f, 146.0f},
    {4, 267.4f, 146.0f},
    {10, -142.9f, 17.0f},
};
constexpr int LOGO_N = sizeof(LOGO) / sizeof(LOGO[0]);
