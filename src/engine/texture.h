#pragma once
// Texturas de los escenarios (propias: tools/gen_textures.py → data/tex_*.bin). Se usan como material de MeshBuilder:
// b.mat(TEX_ASHLAR, 2.4f) y lo que se construya después lleva esa piedra, repetida cada 2,4 m.
#include <gccore.h>

enum Tex : u8 {
    TEX_NONE,
    // De color: dibujar con el vértice en blanco (o gris, para sombrear)
    TEX_PAVING, TEX_SLABS, TEX_ASHLAR, TEX_PEBBLES, TEX_ROOF, TEX_BARK, TEX_ENDGRAIN, TEX_CUTWOOD,
    // Neutras: toman el color del vértice
    TEX_PLASTER, TEX_CONCRETE, TEX_PLANKS, TEX_LAWN, TEX_LEAVES,
    TEX_CLOUDS,  // 4 nubes en 2x2, con transparencia
    TEX_LOGO,    // portada (tools/gen_logo.py): solo 2D, con gfx::beginImage
    TEX_COUNT
};

namespace texture {
void init();
GXTexObj* get(Tex t);
}  // namespace texture
