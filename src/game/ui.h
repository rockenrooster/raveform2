#pragma once
// Text and shapes for the screen: each call adds records to the draw list. Sizes in pixels; a text's size is the height of its
// capitals and its y their middle.
#include "forge/font.h"
#include "game/frame.h"

namespace rv {

enum Face { kText = 0, kGroove = 1 };
enum Align { kLeft = 0, kMid = 1, kRight = 2 };

struct TextOpt {
    int align = kMid;
    float track = 0;       // extra space between letters, shares of the size
    float glow = 0;        // pixels
    float outline = 0;     // pixels, in `edge`
    V4 edge{0, 0, 0, 1};
    V4 fade{0, 0, 0, -1};  // w >= 0: a vertical gradient toward this colour
    float turn = 0;
};

class Ui {
public:
    void init(const FontPack* f) { font_ = f; }
    void begin(DrawList* d) { d_ = d; }
    float width(const char* s, float size, int face, float track = 0) const;
    float text(const char* s, float x, float y, float size, int face, V4 col, const TextOpt& o = {});
    void box(float cx, float cy, float w, float h, float radius, V4 fill, V4 edge = {0, 0, 0, 0}, float edgePx = 0, float glow = 0);
    void gradient(float cx, float cy, float w, float h, float radius, V4 a, V4 b, bool across);
    void shadow(float cx, float cy, float w, float h, float radius, float soft, V4 col);
    void arc(float cx, float cy, float r, float from, float to, float thick, V4 col, float glow = 0);  // turns, clockwise from the top
    void record(float cx, float cy, float r, float turn, V4 vinyl, V4 label, float labelShare, float hue, float shine);
    void sides(float cx, float cy, float r, float turn, float wavePhase, float waveAmp, V4 a, V4 b, float glow, float ring, float ringA);

private:
    const Glyph* find(u32 code, int face) const;
    const FontPack* font_ = nullptr;
    DrawList* d_ = nullptr;
};

V4 rgba(u32 hex, float a = 1);  // sRGB values as the interface uses them (no light there)

}  // namespace rv
