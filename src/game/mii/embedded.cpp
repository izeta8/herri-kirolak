// Versión para la Wii del usuario (scripts/build.ps1 -Wii): las piezas de los Miis van dentro del propio ejecutable, para
// que salgan siempre, haya USB o no. Se copian a build-wii/miis/ al compilar. Son ficheros de Nintendo de la consola y el
// disco del usuario: ni ellos ni ese boot.dol van nunca al repositorio ni se reparten.
#include "game/mii/embedded.h"
#include <malloc.h>
#include <string.h>

#ifdef MII_EMBED
__asm__(
    ".section .rodata\n"
    ".balign 32\n.global hk_embed_res\nhk_embed_res: .incbin \"../miis/RFL_Res.dat\"\n.global hk_embed_res_end\nhk_embed_res_end:\n"
    ".balign 32\n.global hk_embed_body\nhk_embed_body: .incbin \"../miis/hk_body.bin\"\n.global hk_embed_body_end\nhk_embed_body_end:\n"
    ".balign 4\n.previous\n");
extern "C" const u8 hk_embed_res[], hk_embed_res_end[], hk_embed_body[], hk_embed_body_end[];
#endif

namespace mii {

u8* embeddedAsset(const char* name, u32* size) {
#ifdef MII_EMBED
    const bool res = strcmp(name, "RFL_Res.dat") == 0;
    if (!res && strcmp(name, "hk_body.bin") != 0) return nullptr;
    const u8* from = res ? hk_embed_res : hk_embed_body;
    const u32 len = (res ? hk_embed_res_end : hk_embed_body_end) - from;
    u8* buf = (u8*)memalign(32, (len + 31) & ~31u);
    if (!buf) return nullptr;
    memcpy(buf, from, len);
    *size = len;
    return buf;
#else
    (void)name;
    (void)size;
    return nullptr;
#endif
}

}  // namespace mii
