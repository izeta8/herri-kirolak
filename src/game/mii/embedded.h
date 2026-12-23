#pragma once
#include <gctypes.h>

namespace mii {
// Fichero de los Miis metido en el ejecutable (solo con MII_EMBED); nullptr si no. Copia alineada para free()
u8* embeddedAsset(const char* name, u32* size);
}  // namespace mii
