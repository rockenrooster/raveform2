#include "game/ui.h"

namespace rv {

V4 rgba(u32 h, float a) { return {float((h >> 16) & 255) / 255, float((h >> 8) & 255) / 255, float(h & 255) / 255, a}; }

static u32 utf8(const char*& s) {
    const u8 c = u8(*s++);
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && *s) return (u32(c & 0x1F) << 6) | (u8(*s++) & 0x3F);
    if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
        const u32 v = (u32(c & 0x0F) << 12) | (u32(u8(s[0]) & 0x3F) << 6) | (u8(s[1]) & 0x3F);
        s += 2;
        return v;
    }
    return '?';
}

const Glyph* Ui::find(u32 code, int face) const {
    if (code >= 'a' && code <= 'z') code -= 32;
    for (const Glyph& g : font_->face[face])
        if (g.code == code) return &g;
    return nullptr;
}

float Ui::width(const char* s, float size, int face, float track) const {
    const float em = size / 0.7f;
    float w = 0;
    int n = 0;
    while (*s) {
        if (const Glyph* g = find(utf8(s), face)) w += g->adv * em + track * size, ++n;
    }
    return n ? w - track * size : 0;
}

float Ui::text(const char* s, float x, float y, float size, int face, V4 col, const TextOpt& o) {
    const float em = size / 0.7f, w = width(s, size, face, o.track);
    float pen = o.align == kLeft ? 0 : (o.align == kMid ? -w * 0.5f : -w);
    const float base = size * 0.5f, k = em / font_->pxPerEm[face];
    const float c = std::cos(o.turn), sn = std::sin(o.turn), inv = 1.0f / float(FontPack::kSize);
    while (*s) {
        const Glyph* g = find(utf8(s), face);
        if (!g) continue;
        if (g->w) {
            const float gw = float(g->w) * k, gh = float(g->h) * k;
            const float lx = pen + g->ox * em + gw * 0.5f, ly = base + g->oy * em + gh * 0.5f;
            UiRec r;
            r.box = {x + lx * c - ly * sn, y + lx * sn + ly * c, gw * 0.5f, gh * 0.5f};
            r.uv = {float(g->x) * inv, float(g->y) * inv, float(g->x + g->w) * inv, float(g->y + g->h) * inv};
            r.a = col;
            r.b = o.fade.w >= 0 ? o.fade : o.edge;
            const float room = font_->spread * k * 0.82f;  // the field knows no more than this round a letter
            r.p = {0, 0, minv(o.outline, room), minv(o.glow, maxv(room - o.outline, room * 0.5f))};
            r.q = {o.turn, o.fade.w >= 0 ? 1.0f : 0.0f, 2 * font_->spread * k, 0};
            d_->ui.add(r);
        }
        pen += g->adv * em + o.track * size;
    }
    return w;
}

void Ui::box(float cx, float cy, float w, float h, float radius, V4 fill, V4 edge, float edgePx, float glow) {
    d_->ui.add({{cx, cy, w * 0.5f, h * 0.5f}, {}, fill, edge, {1, minv(radius, minv(w, h) * 0.5f), edgePx, glow}, {}});
}
void Ui::gradient(float cx, float cy, float w, float h, float radius, V4 a, V4 b, bool across) {
    d_->ui.add({{cx, cy, w * 0.5f, h * 0.5f}, {}, a, b, {1, minv(radius, minv(w, h) * 0.5f), 0, 0}, {0, across ? 2.0f : 1.0f, 0, 0}});
}
void Ui::shadow(float cx, float cy, float w, float h, float radius, float soft, V4 col) {
    d_->ui.add({{cx, cy, w * 0.5f, h * 0.5f}, {}, col, {}, {5, radius, 0, soft}, {}});
}
void Ui::arc(float cx, float cy, float r, float from, float to, float thick, V4 col, float glow) {
    d_->ui.add({{cx, cy, r, r}, {from, to, thick, 0}, col, {}, {2, 0, 0, glow}, {}});
}
void Ui::record(float cx, float cy, float r, float turn, V4 vinyl, V4 label, float share, float hue, float shine) {
    d_->ui.add({{cx, cy, r, r}, {turn, share, hue, shine}, vinyl, label, {3, 0, 0, 0}, {turn, 0, 0, 0}});
}
void Ui::sides(float cx, float cy, float r, float turn, float phase, float amp, V4 a, V4 b, float glow, float ring, float ringA) {
    V4 bb = b;
    bb.w = ringA;
    d_->ui.add({{cx, cy, r, r}, {turn, phase, amp, glow}, a, bb, {4, 0, ring, 0}, {}});
}

}  // namespace rv
