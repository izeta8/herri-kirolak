#include "engine/texture.h"
#include <malloc.h>
#include <string.h>
#include "logo_bin.h"
#include "tex_ashlar_bin.h"
#include "tex_bark_bin.h"
#include "tex_clouds_bin.h"
#include "tex_concrete_bin.h"
#include "tex_cutwood_bin.h"
#include "tex_endgrain_bin.h"
#include "tex_lawn_bin.h"
#include "tex_leaves_bin.h"
#include "tex_paving_bin.h"
#include "tex_pebbles_bin.h"
#include "tex_planks_bin.h"
#include "tex_plaster_bin.h"
#include "tex_rooftiles_bin.h"
#include "tex_slabs_bin.h"

namespace texture {

static GXTexObj s_obj[TEX_COUNT];

static void load(Tex t, const u8* bin, u32 size, u8 aniso, bool clamp = false) {
    const u16* h = (const u16*)(bin + 4);  // ancho, alto, formato, niveles (big endian, como la Wii)
    const u32 bytes = size - 32;
    void* data = memalign(32, (bytes + 31) & ~31u);  // copiada: GX la quiere alineada a 32
    memcpy(data, bin + 32, bytes);
    DCFlushRange(data, (bytes + 31) & ~31u);
    const u8 wrap = clamp ? GX_CLAMP : GX_REPEAT;
    const bool mips = h[3] > 1;
    GX_InitTexObj(&s_obj[t], data, h[0], h[1], (u8)h[2], wrap, wrap, mips ? GX_TRUE : GX_FALSE);
    // Con mipmaps lo lejano no parpadea; la anisotropía mantiene nítido el suelo visto de lado
    if (mips) GX_InitTexObjLOD(&s_obj[t], GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, h[3] - 1.0f, 0.0f, GX_FALSE, GX_ENABLE, aniso);
    else GX_InitTexObjFilterMode(&s_obj[t], GX_LINEAR, GX_LINEAR);
}

void init() {
#define LOAD(t, name, ...) load(t, tex_##name##_bin, tex_##name##_bin_size, __VA_ARGS__)
    LOAD(TEX_PAVING, paving, GX_ANISO_4);
    LOAD(TEX_SLABS, slabs, GX_ANISO_4);
    LOAD(TEX_ASHLAR, ashlar, GX_ANISO_2);
    LOAD(TEX_PEBBLES, pebbles, GX_ANISO_2);
    LOAD(TEX_ROOF, rooftiles, GX_ANISO_2);
    LOAD(TEX_BARK, bark, GX_ANISO_2);
    LOAD(TEX_ENDGRAIN, endgrain, GX_ANISO_1, true);
    LOAD(TEX_CUTWOOD, cutwood, GX_ANISO_1);
    LOAD(TEX_PLASTER, plaster, GX_ANISO_1);
    LOAD(TEX_CONCRETE, concrete, GX_ANISO_2);
    LOAD(TEX_PLANKS, planks, GX_ANISO_4);
    LOAD(TEX_LAWN, lawn, GX_ANISO_2);
    LOAD(TEX_LEAVES, leaves, GX_ANISO_1);
    LOAD(TEX_CLOUDS, clouds, GX_ANISO_1, true);
    load(TEX_LOGO, logo_bin, logo_bin_size, GX_ANISO_1, true);
#undef LOAD
}

GXTexObj* get(Tex t) { return &s_obj[t]; }

}  // namespace texture
