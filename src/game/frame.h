#pragma once
// What a frame is made of: the values every shader sees (shaders/common.glsl's FrameU, field for field) and the records the
// passes draw. The game fills a DrawList; the renderer turns it into a picture.

#include "core/math.h"
#include "forge/models.h"

namespace rv {

struct SidePal {
    V4 skyTop, skyMid, skyLow, haze, sunDir, sunCol, vinyl, groove;
    V4 acc[4];
    V4 body[2];
    V4 danger, amb;
    V4 foe[2];  // the enemies' own colour, which nothing else wears, and its partner
};

struct FrameU {
    M4 vp, invVp;
    V4 eye, focus, beat, pulse, pulse2, screen, flip, sides, split, needle, disc, tier, label;
    SidePal side[2];
    V4 lamp[16];
    V4 spec[16];
    V4 wave[64];
};
static_assert(sizeof(SidePal) == 18 * 16);
static_assert(sizeof(FrameU) == 128 + 13 * 16 + 576 + 256 + 256 + 1024);

constexpr float kDiscR = 26.0f, kLabelR = 5.2f, kDomain = 64.0f;  // metres: the record, its label, the ground pictures' width

struct Inst { V4 pos, rot, colA, colB, misc; };
struct Beam { V4 a, b, col, misc; };
struct Sprite { V4 pos, col, misc; };
struct Splat { V4 at, how, what; };
struct Burst { V4 pos, vel, speed, look; u32 n[4]; u32 col[4]; };
struct UiRec { V4 box, uv, a, b, p, q; };

enum BeamKind { kCone = 0, kLaser = 1, kLethal = 2, kBolt = 3, kString = 4 };
enum SpriteKind { kGlow = 0, kRing = 1, kFlare = 2, kBullet = 3, kDiamond = 4, kQuaver = 5, kFloorRing = 10, kWarn = 11, kFloorDisc = 12, kArc = 13 };
enum SplatKind { kBlob = 0, kPush = 1, kSwirl = 2, kLight = 3, kRingS = 4, kPool = 5, kLine = 6 };
enum PartKind { kSpark = 0, kDust = 1, kConfetti = 2, kDrop = 3, kEmber = 4 };

template <typename T, int N>
struct Pool {
    T* v = nullptr;
    int n = 0;
    int lost = 0;
    static constexpr int cap = N;
    void init() { v = new T[N]; }
    T* add() {
        if (n >= N) {
            ++lost;
            return nullptr;
        }
        return &v[n++];
    }
    void add(const T& t) {
        if (T* p = add()) *p = t;
    }
};

struct MeshRec {
    Mdl m;
    u8 pass;  // 0 solid, 1 solid but cut (border, dissolving), 2 ghost, 3 cut and ghost
    Inst i;
};

struct DrawList {
    Pool<MeshRec, 3072> mesh;
    Pool<Beam, 768> beams;
    Pool<Sprite, 4096> floor, sprites;   // lying on the record, then in the air
    Pool<Splat, 2048> light;             // the ground's light (rgb) and shadow (a)
    Pool<Splat, 384> dye, push, ripple;  // liquid, its motion, the skin's waves
    Pool<Burst, 128> bursts;
    Pool<UiRec, 4096> ui;
    // What stands round the record.
    float excite = 0.4f, sway = 0, crowdY = -1.55f, barsTall = 2.4f;
    bool crowd = true, bars = true, disc = true;
    // Poured in on every frame, by how long the frame lasts: 30, 60 and 120 Hz look alike. (What happens once is added whole.)
    float rate = 1;
    static Splat times(Splat s, float k) {
        s.what.x *= k, s.what.y *= k, s.what.z *= k;
        return s;
    }
    void pourDye(const Splat& s) { dye.add(times(s, rate)); }
    void pourPush(const Splat& s) { push.add(times(s, rate)); }
    void pourRipple(const Splat& s) { ripple.add(times(s, rate)); }
    void init();
    void clear();
};

struct Post {
    float exposure = 1, bloom = 0.55f, saturation = 1.06f, contrast = 1.05f, vignette = 0.35f, split = 0, fade = 0;
    V3 tint{1, 1, 1};
    V4 shock[3];
    float uiAlpha = 1;
};

// The simulated ground, how it moves this frame.
struct Ground {
    float dt = 1.0f / 60;
    float dyeFade = 0.55f, dyeSink = 0.0006f, velFade = 0.35f, swirl = 9.0f;
    float suck = 0;  // a build: everything flows to the ship
    bool still = false;
};

struct Tier {
    int level = 2;          // 0 low, 1 medium, 2 high, 3 ultra
    float scale = 0.85f;    // of the display's pixels
    int msaa = 4;
    float reflect = 0.5f;   // of the scene's size; 0: none
    int flow = 192, dye = 512, press = 14;
    u32 particles = 65536;
    int crowd = 1800;
    int lamps = 8, taps = 5;
    bool half = true;       // 16-bit float scene (else 11-11-10)
    int smooth = 2;         // without multisampling, edges are smoothed as the picture is put on the screen: 0 never, 1 in calm frames, 2 always
    bool lite = false;      // the light shaders: the record lit at its vertices, the sky drawn small, chrome from the probe
    bool small() const { return lite || msaa <= 1; }  // graded at the scene's size, then put on the screen (with smoothed edges)
    int rip = 256, rad = 384, skyDiv = 1;  // the waves' and the light map's size, how much smaller the sky is drawn
    static Tier of(int level);
};

V4 quatYaw(float a);                       // +x turned to (cos a, sin a) on the record
V4 quatMul(V4 a, V4 b);                    // b first, then a
V4 quatAxis(V3 axis, float a);
V4 quatBetween(V3 from, V3 to);
V3 quatRot(V4 q, V3 v);
M4 viewProj(V3 eye, V3 at, float fovY, float aspect, float shiftY);

}  // namespace rv
