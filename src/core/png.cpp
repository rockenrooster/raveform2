#include "core/png.h"

#include <cstdio>
#include <vector>

namespace rv {

static u32 g_crc[256];
static void crcInit() {
    if (g_crc[1]) return;
    for (u32 n = 0; n < 256; ++n) {
        u32 c = n;
        for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
        g_crc[n] = c;
    }
}

bool writePng(const char* path, const u8* rgba, int w, int h) {
    crcInit();
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    auto be = [](u8* p, u32 v) { p[0] = u8(v >> 24), p[1] = u8(v >> 16), p[2] = u8(v >> 8), p[3] = u8(v); };
    auto chunk = [&](const char* type, const u8* data, size_t n) {
        u8 head[8];
        be(head, u32(n));
        for (int i = 0; i < 4; ++i) head[4 + i] = u8(type[i]);
        std::fwrite(head, 1, 8, f);
        if (n) std::fwrite(data, 1, n, f);
        u32 c = 0xffffffffu;
        for (int i = 4; i < 8; ++i) c = g_crc[(c ^ head[i]) & 255] ^ (c >> 8);
        for (size_t i = 0; i < n; ++i) c = g_crc[(c ^ data[i]) & 255] ^ (c >> 8);
        u8 tail[4];
        be(tail, c ^ 0xffffffffu);
        std::fwrite(tail, 1, 4, f);
    };
    static const u8 sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    std::fwrite(sig, 1, 8, f);
    u8 ihdr[13] = {};
    be(ihdr, u32(w));
    be(ihdr + 4, u32(h));
    ihdr[8] = 8, ihdr[9] = 2;
    chunk("IHDR", ihdr, 13);
    const size_t row = size_t(w) * 3 + 1, raw = row * size_t(h);
    std::vector<u8> z;
    z.reserve(raw + raw / 65535 * 5 + 16);
    z.push_back(0x78), z.push_back(0x01);
    std::vector<u8> px(raw);
    for (int y = 0; y < h; ++y) {
        u8* d = px.data() + row * size_t(y);
        *d++ = 0;
        const u8* s = rgba + size_t(y) * size_t(w) * 4;
        for (int x = 0; x < w; ++x) *d++ = s[0], *d++ = s[1], *d++ = s[2], s += 4;
    }
    u32 a = 1, b = 0;
    for (size_t at = 0; at < raw;) {
        const size_t n = minv<size_t>(65535, raw - at);
        z.push_back(at + n == raw);
        z.push_back(u8(n)), z.push_back(u8(n >> 8)), z.push_back(u8(~n)), z.push_back(u8(~n >> 8));
        for (size_t i = 0; i < n; ++i) {
            z.push_back(px[at + i]);
            a = (a + px[at + i]) % 65521, b = (b + a) % 65521;
        }
        at += n;
    }
    u8 ad[4];
    be(ad, (b << 16) | a);
    z.insert(z.end(), ad, ad + 4);
    chunk("IDAT", z.data(), z.size());
    chunk("IEND", nullptr, 0);
    return std::fclose(f) == 0;
}

}  // namespace rv
