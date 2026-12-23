#pragma once
// The game's own two typefaces, drawn from one set of skeletons (typeface.cpp): TEXT, a round pen; GROOVE, a heavy, wide,
// square pen for titles. Distance fields in one atlas.
#include <vector>

#include "core/base.h"

namespace rv {

struct Glyph {
    u32 code = 0;
    u16 x = 0, y = 0, w = 0, h = 0;  // in the atlas
    float ox = 0, oy = 0, adv = 0;   // em: the box's corner from the pen (y down from the baseline), the pen's step
};
struct FontPack {
    static constexpr int kSize = 1024;
    std::vector<Glyph> face[2];   // 0 text, 1 groove
    float pxPerEm[2] = {};
    float spread = 9;             // atlas pixels the field reaches on each side
    std::vector<u8> px;
};
bool readFont(const u8* d, size_t n, FontPack& out);
bool writeFont(const char* path, const FontPack& f);
void drawFont(FontPack& out);  // the tool's
}  // namespace rv
