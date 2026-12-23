#include "forge/font.h"

#include <cstdio>
#include <cstring>

namespace rv {

bool readFont(const u8* d, size_t n, FontPack& f) {
    if (n < 32) return false;
    u32 h[4];
    float k[3];
    std::memcpy(h, d, 16);
    std::memcpy(k, d + 16, 12);
    d += 28;
    if (h[0] != 0x46324652) return false;
    f.pxPerEm[0] = k[0], f.pxPerEm[1] = k[1], f.spread = k[2];
    for (int i = 0; i < 2; ++i) {
        f.face[i].resize(h[1 + i]);
        std::memcpy(static_cast<void*>(f.face[i].data()), d, h[1 + i] * sizeof(Glyph));
        d += h[1 + i] * sizeof(Glyph);
    }
    f.px.assign(d, d + size_t(FontPack::kSize) * FontPack::kSize);
    return true;
}

bool writeFont(const char* path, const FontPack& f) {
    FILE* o = std::fopen(path, "wb");
    if (!o) return false;
    const u32 h[4] = {0x46324652, u32(f.face[0].size()), u32(f.face[1].size()), 0};
    const float k[3] = {f.pxPerEm[0], f.pxPerEm[1], f.spread};
    std::fwrite(h, 4, 4, o);
    std::fwrite(k, 4, 3, o);
    for (const auto& g : f.face) std::fwrite(g.data(), sizeof(Glyph), g.size(), o);
    std::fwrite(f.px.data(), 1, f.px.size(), o);
    return std::fclose(o) == 0;
}

}  // namespace rv
