#include "forge/models.h"

#include <cstdio>
#include <cstring>

namespace rv {

static constexpr u32 kMagic = 0x32464d52;  // "RMF2"

bool readModels(const u8* d, size_t n, ModelPack& out) {
    if (n < 16) return false;
    u32 h[4];
    std::memcpy(h, d, 16);
    if (h[0] != kMagic || h[1] != u32(kModels)) {
        RV_ERR("models: the pack has %u models, the game knows %d (run the forge)", h[1], kModels);
        return false;
    }
    const size_t infoB = sizeof(ModelInfo) * size_t(kModels), vb = size_t(h[2]) * sizeof(MeshVertex), ib = size_t(h[3]) * 2;
    if (n < 16 + infoB + vb + ib) return false;
    std::memcpy(static_cast<void*>(out.info), d + 16, infoB);
    out.verts.resize(h[2]);
    out.idx.resize(h[3]);
    std::memcpy(static_cast<void*>(out.verts.data()), d + 16 + infoB, vb);
    std::memcpy(out.idx.data(), d + 16 + infoB + vb, ib);
    return true;
}

bool writeModels(const char* path, const ModelPack& p) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    const u32 h[4] = {kMagic, u32(kModels), u32(p.verts.size()), u32(p.idx.size())};
    std::fwrite(h, 4, 4, f);
    std::fwrite(p.info, sizeof(ModelInfo), size_t(kModels), f);
    std::fwrite(p.verts.data(), sizeof(MeshVertex), p.verts.size(), f);
    std::fwrite(p.idx.data(), 2, p.idx.size(), f);
    return std::fclose(f) == 0;
}

}  // namespace rv
