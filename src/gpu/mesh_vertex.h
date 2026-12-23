#pragma once
#include "core/base.h"
namespace rv {
// 20 bytes. The normal is a signed byte vector; `mat` holds the surface: metalness, roughness, glow, tint (which of the
// instance's two colours, 0..255).
struct MeshVertex {
    float p[3];
    i8 n[4];
    u8 mat[4];
};
static_assert(sizeof(MeshVertex) == 20);
}  // namespace rv
