#include "game/render.h"

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

namespace rv {

using namespace gpu;

namespace {

constexpr int kEnv = 128, kEnvMips = 6, kBars = 192;
constexpr int kRings = 74, kSegs = 256;
enum Skip : u32 { kNoDisc = 1, kNoSky = 2, kNoCrowd = 4, kNoBars = 8, kNoMesh = 16, kNoParts = 32, kNoBeams = 64, kNoSprites = 128, kNoLiquid = 256, kNoBloom = 512 };

struct Dancer { V4 p; };

float vnoise(int x, int y, int per, u32 seed) { return hashf(u32(((x % per) + per) % per) * 7919u + u32(((y % per) + per) % per) * 104729u + seed * 1299709u); }
float smoothNoise(float x, float y, int per, u32 seed) {
    const int xi = int(std::floor(x)), yi = int(std::floor(y));
    float fx = x - float(xi), fy = y - float(yi);
    fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10), fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
    return lerp(lerp(vnoise(xi, yi, per, seed), vnoise(xi + 1, yi, per, seed), fx), lerp(vnoise(xi, yi + 1, per, seed), vnoise(xi + 1, yi + 1, per, seed), fx), fy);
}
float fbm(float u, float v, int per, int oct, u32 seed, float gain) {
    float s = 0, a = 1, t = 0;
    for (int i = 0; i < oct; ++i) {
        s += a * smoothNoise(u * float(per), v * float(per), per, seed + u32(i) * 17u);
        t += a;
        a *= gain;
        per *= 2;
    }
    return s / t;
}

// The ten labels as masks (the same drawings disc.frag makes): 1 where the second colour goes.
float labelMask(int st, V2 p) {
    const float x = len(p) / kLabelR, a = std::atan2(p.y, p.x);
    if (std::fabs(x - 0.90f) < 0.013f || std::fabs(x - 0.30f) < 0.012f) return 1;
    auto fr = [](float v) { return v - std::floor(v); };
    switch (st) {
        case 0: return std::sin(x * 40) * 0.02f + (x > 0.34f && x < 0.86f ? 0.025f * std::sin(a * 6 + x * 5) : 0.0f) > 0;
        case 1: return smooth(-0.1f, 0.1f, std::sin(a * 3 + std::sin(x * 14) * 1.6f));
        case 2: return smooth(-0.15f, 0.15f, std::sin(x * 26 + std::sin(a * 4) * 1.2f));
        case 3: return smooth(-0.05f, 0.05f, std::sin(a * 12) * (x > 0.5f ? 1.0f : -1.0f));
        case 4: return fr(std::floor(a / kTau * 24) * 0.5f + std::floor(x * 8) * 0.5f) >= 0.5f;
        case 5: return smooth(-0.1f, 0.1f, std::sin(p.x * 3.4f + std::sin(p.y * 2.2f) * 1.4f));
        case 6: return fr((std::floor(p.x * 1.4f) + std::floor(p.y * 1.4f)) * 0.5f) >= 0.5f;
        case 7: return 1 - smooth(0, 0.02f, std::fabs(std::fabs(fr(a / kTau * 12) - 0.5f) * 2 - x) - 0.05f);
        case 8: return smooth(-0.08f, 0.08f, std::sin(a * 8) + x * 1.5f - 1.2f);
        default: return x > 0.55f;
    }
}

}  // namespace

void Renderer::without(const char* s) {
    static const char* k[] = {"disc", "sky", "crowd", "bars", "mesh", "parts", "beams", "sprites", "liquid", "bloom"};
    skip_ = 0;
    for (int i = 0; i < countOf(k); ++i)
        if (std::strstr(s, k[i])) skip_ |= 1u << i;
}

bool Renderer::init(const Tier& tier, const ModelPack& m, const u8* fontPx, int fw, int fh) {
    tier_ = tier;
    vb_ = makeBuffer(m.verts.size() * sizeof(MeshVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, m.verts.data());
    ib_ = makeBuffer((m.idx.size() * 2 + 3) & ~size_t(3), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, [&] {
        static std::vector<u16> pad;
        pad = m.idx;
        pad.push_back(0);
        return pad.data();
    }());
    std::memcpy(static_cast<void*>(info_), m.info, sizeof info_);

    // The record: rings close together where the eye looks, a bead round the edge and a wall below it.
    std::vector<MeshVertex> dv;
    std::vector<u16> di;
    for (int r = 0; r < kRings; ++r) {
        float rad, y = 0;
        u8 wall = 0;
        if (r < kRings - 4) rad = kDiscR * std::pow(float(r) / float(kRings - 5), 0.92f);
        else if (r == kRings - 4) rad = kDiscR + 0.12f, y = -0.05f;
        else if (r == kRings - 3) rad = kDiscR + 0.16f, y = -0.14f, wall = 255;
        else if (r == kRings - 2) rad = kDiscR + 0.16f, y = -0.70f, wall = 255;
        else rad = kDiscR - 0.5f, y = -0.95f, wall = 255;
        for (int s = 0; s <= kSegs; ++s) {
            MeshVertex v{};
            v.p[0] = rad, v.p[1] = y, v.p[2] = kTau * float(s) / float(kSegs);
            v.n[1] = 127;
            v.mat[0] = wall;
            dv.push_back(v);
        }
    }
    // In patches a few cells wide: they can be drawn by different shaders, and neighbours in a patch share their corners.
    const int row = kSegs + 1;
    patches_ = 0;
    for (int r0 = 0; r0 + 1 < kRings; r0 += kPatchRings)
        for (int s0 = 0; s0 < kSegs; s0 += kPatchSegs) {
            const int r1 = minv(r0 + kPatchRings, kRings - 1);
            Patch& q = patch_[patches_++];
            q.first = u32(di.size());
            for (int r = r0; r < r1; ++r)
                for (int s = s0; s < s0 + kPatchSegs; ++s) {
                    const u16 a = u16(r * row + s), b = u16(a + 1), c = u16(a + row), e = u16(c + 1);
                    const u16 t[6] = {a, b, c, b, e, c};
                    di.insert(di.end(), t, t + 6);
                }
            q.n = u32(di.size()) - q.first;
            const float mid = kTau * (float(s0) + 0.5f * float(kPatchSegs)) / float(kSegs);
            const float ra = dv[size_t(r0 * row)].p[0], rb = maxv(dv[size_t(r1 * row)].p[0], dv[size_t((r1 - 1) * row)].p[0]);
            q.at = {0.5f * (ra + rb) * std::cos(mid), 0.5f * (ra + rb) * std::sin(mid)};
            q.r = 0;
            for (int r = r0; r <= r1; ++r)
                for (int s = s0; s <= s0 + kPatchSegs; ++s) {
                    const MeshVertex& v = dv[size_t(r * row + s)];
                    q.r = maxv(q.r, len(V2{v.p[0] * std::cos(v.p[2]), v.p[0] * std::sin(v.p[2])} - q.at));
                }
        }
    discIdx_ = u32(di.size());
    discV_ = makeBuffer(dv.size() * sizeof(MeshVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, dv.data());
    discI_ = makeBuffer(di.size() * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, di.data());

    // The crowd, thickest by the edge.
    std::vector<Dancer> cr;
    Rng g(11);
    for (int i = 0; i < 4096; ++i) {
        const float t = std::sqrt(g.f()), a = g.f() * kTau;
        const float rr = kDiscR + 3.0f + 20.0f * t * t * 0.55f + 20.0f * g.f() * 0.45f;
        const float rowed = std::floor(rr / 1.15f) * 1.15f + g.f(-0.22f, 0.22f);
        cr.push_back({{rowed * std::cos(a), rowed * std::sin(a), g.f(0.92f, 1.16f), g.f(0.001f, 0.999f)}});
    }
    crowdB_ = makeBuffer(cr.size() * sizeof(Dancer), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, cr.data());

    // Noise: r clouds, g ridges, b white, a slow clouds.
    std::vector<u8> nz(256 * 256 * 4);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x) {
            const float u = float(x) / 256, v = float(y) / 256;
            u8* p = &nz[size_t(y * 256 + x) * 4];
            const float r = fbm(u, v, 5, 6, 3, 0.55f), g0 = 1 - std::fabs(fbm(u, v, 9, 4, 71, 0.5f) * 2 - 1);
            p[0] = u8(sat((r - 0.5f) * 1.9f + 0.5f) * 255), p[1] = u8(sat((g0 - 0.55f) * 2.2f) * 255), p[2] = u8(hashf(u32(y * 256 + x)) * 255),
            p[3] = u8(sat((fbm(u, v, 3, 3, 29, 0.45f) - 0.5f) * 2.0f + 0.5f) * 255);
        }
    noise_ = makeImage(256, 256, VK_FORMAT_R8G8B8A8_UNORM, kSampled | kUpload, 8);
    uploadImage(noise_, nz.data(), nz.size());
    {  // five by two labels, each drawn twice as fine and halved
        constexpr int N = 256;
        std::vector<u8> lb(size_t(N * 5 * N * 2));
        for (int st = 0; st < 10; ++st)
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    float m = 0;
                    for (int k = 0; k < 4; ++k)
                        m += 0.25f * labelMask(st, V2{(float(x) + 0.25f + 0.5f * float(k & 1)) / N * 2 - 1, (float(y) + 0.25f + 0.5f * float(k >> 1)) / N * 2 - 1} * kLabelR);
                    lb[size_t(((st / 5) * N + y) * N * 5 + (st % 5) * N + x)] = u8(sat(m) * 255 + 0.5f);
                }
        labels_ = makeImage(N * 5, N * 2, VK_FORMAT_R8_UNORM, kSampled | kUpload);
        uploadImage(labels_, lb.data(), lb.size());
    }
    font_ = makeImage(u32(fw), u32(fh), VK_FORMAT_R8_UNORM, kSampled | kUpload);
    uploadImage(font_, fontPx, size_t(fw) * size_t(fh));

    // Passes that never change.
    PassDesc pd;
    pd.clear = false, pd.load = true, pd.final = VK_IMAGE_LAYOUT_GENERAL;
    pd.color = VK_FORMAT_R16G16_SFLOAT;
    pVel_ = makePass(pd);
    pd.color = VK_FORMAT_R16G16B16A16_SFLOAT;
    pDye_ = makePass(pd);
    pd.load = false;
    pEnv_ = makePass(pd);
    PassDesc pl;
    pl.color = VK_FORMAT_R16G16B16A16_SFLOAT;
    pRad_ = makePass(pl);
    depthFmt_ = pickFormat({VK_FORMAT_D32_SFLOAT, VK_FORMAT_X8_D24_UNORM_PACK32, VK_FORMAT_D16_UNORM}, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
    makeGround();
    makeSized();
    makePipes();
    ready_ = true;
    return true;
}

void Renderer::makeGround() {
    const u32 use = kSampled | kStorage | kColor;
    for (Image& i : ripple_) i = makeImage(u32(tier_.rip), u32(tier_.rip), VK_FORMAT_R16G16_SFLOAT, use);
    const u32 n = u32(tier_.flow), dn = u32(tier_.dye);
    for (Image& i : vel_) i = makeImage(n, n, VK_FORMAT_R16G16_SFLOAT, use);
    curl_ = makeImage(n, n, VK_FORMAT_R16_SFLOAT, kSampled | kStorage);
    div_ = makeImage(n, n, VK_FORMAT_R16_SFLOAT, kSampled | kStorage);
    for (Image& i : press_) i = makeImage(n, n, VK_FORMAT_R16_SFLOAT, kSampled | kStorage);
    for (Image& i : dye_) i = makeImage(dn, dn, VK_FORMAT_R16G16B16A16_SFLOAT, use);
    rad_ = makeImage(u32(tier_.rad), u32(tier_.rad), VK_FORMAT_R16G16B16A16_SFLOAT, kSampled | kColor);
    env_ = makeImage(kEnv, kEnv, VK_FORMAT_R16G16B16A16_SFLOAT, use, kEnvMips);
    for (int i = 0; i < 2; ++i) {
        fRip_[i] = makeFb(pVel_, &ripple_[i].view, 1, u32(tier_.rip), u32(tier_.rip));
        fVel_[i] = makeFb(pVel_, &vel_[i].view, 1, n, n);
        fDye_[i] = makeFb(pDye_, &dye_[i].view, 1, dn, dn);
    }
    fRad_ = makeFb(pRad_, &rad_.view, 1, u32(tier_.rad), u32(tier_.rad));
    fEnv_ = makeFb(pEnv_, &env_.mip[0], 1, kEnv, kEnv);
    parts_ = makeBuffer(VkDeviceSize(tier_.particles) * 48, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false);
    head_ = 0;
}

void Renderer::dropGround() {
    for (int i = 0; i < 2; ++i) destroy(fRip_[i]), destroy(fVel_[i]), destroy(fDye_[i]);
    destroy(fRad_), destroy(fEnv_);
    for (int i = 0; i < 2; ++i) destroy(ripple_[i]), destroy(vel_[i]), destroy(press_[i]), destroy(dye_[i]);
    destroy(curl_), destroy(div_), destroy(rad_), destroy(env_);
    destroy(parts_);
}

void Renderer::makeSized() {
    const VkFormatFeatureFlags need = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    hdr_ = tier_.half ? VK_FORMAT_R16G16B16A16_SFLOAT : pickFormat({VK_FORMAT_B10G11R11_UFLOAT_PACK32, VK_FORMAT_R16G16B16A16_SFLOAT}, need);
    u32 ms = u32(tier_.msaa);
    while (ms > 1 && !(caps().msaa & ms)) ms /= 2;
    const auto smp = VkSampleCountFlagBits(ms);
    sceneW_ = maxv(64u, u32(float(width()) * tier_.scale + 0.5f) & ~1u);
    sceneH_ = maxv(64u, u32(float(height()) * tier_.scale + 0.5f) & ~1u);
    scene_ = makeImage(sceneW_, sceneH_, hdr_, kSampled | kColor);
    msDepth_ = makeImage(sceneW_, sceneH_, depthFmt_, kDepth | kTransient, 1, smp);
    PassDesc p;
    p.color = hdr_, p.depth = depthFmt_, p.samples = smp;
    pScene_ = makePass(p);
    if (ms > 1) {
        msColor_ = makeImage(sceneW_, sceneH_, hdr_, kColor | kTransient, 1, smp);
        const VkImageView v[3] = {msColor_.view, scene_.view, msDepth_.view};
        fScene_ = makeFb(pScene_, v, 3, sceneW_, sceneH_);
    } else {
        const VkImageView v[2] = {scene_.view, msDepth_.view};
        fScene_ = makeFb(pScene_, v, 2, sceneW_, sceneH_);
    }
    const float rs = tier_.reflect > 0 ? tier_.reflect : 0.1f;
    const u32 rw = maxv(16u, u32(float(sceneW_) * rs)), rh = maxv(16u, u32(float(sceneH_) * rs));
    refl_ = makeImage(rw, rh, hdr_, kSampled | kColor);
    reflDepth_ = makeImage(rw, rh, depthFmt_, kDepth | kTransient);
    p.samples = VK_SAMPLE_COUNT_1_BIT;
    pRefl_ = makePass(p);
    const VkImageView rv2[2] = {refl_.view, reflDepth_.view};
    fRefl_ = makeFb(pRefl_, rv2, 2, rw, rh);
    PassDesc b;
    b.color = hdr_, b.clear = false;
    pBloom_ = makePass(b);
    u32 w = sceneW_, h = sceneH_;
    for (int i = 0; i < 6; ++i) {
        w = maxv(2u, w / 2), h = maxv(2u, h / 2);
        down_[i] = makeImage(w, h, hdr_, kSampled | kColor);
        fDown_[i] = makeFb(pBloom_, &down_[i].view, 1, w, h);
        if (i < 5) {
            up_[i] = makeImage(w, h, hdr_, kSampled | kColor);
            fUp_[i] = makeFb(pBloom_, &up_[i].view, 1, w, h);
        }
    }
    if (tier_.skyDiv > 1) {
        const u32 sw = maxv(64u, sceneW_ / u32(tier_.skyDiv)), sh = maxv(32u, sceneH_ / u32(tier_.skyDiv));
        sky_ = makeImage(sw, sh, hdr_, kSampled | kColor);
        fSky_ = makeFb(pBloom_, &sky_.view, 1, sw, sh);
    }
    if (tier_.small()) {
        PassDesc g;
        g.color = VK_FORMAT_R8G8B8A8_UNORM, g.clear = false;
        pGrade_ = makePass(g);
        graded_ = makeImage(sceneW_, sceneH_, VK_FORMAT_R8G8B8A8_UNORM, kSampled | kColor);
        fGrade_ = makeFb(pGrade_, &graded_.view, 1, sceneW_, sceneH_);
    }
    RV_LOG("lacquer: display %ux%u, scene %ux%u x%u, mirror %ux%u, hdr format %d, tier %d", width(), height(), sceneW_, sceneH_, ms, rw, rh, int(hdr_), tier_.level);
}

void Renderer::dropSized() {
    destroy(fScene_), destroy(fRefl_), destroy(fSky_), destroy(sky_), destroy(fGrade_), destroy(graded_), destroy(pGrade_);
    for (Fb& f : fDown_) destroy(f);
    for (Fb& f : fUp_) destroy(f);
    destroy(pScene_), destroy(pRefl_), destroy(pBloom_);
    destroy(msColor_), destroy(msDepth_), destroy(scene_), destroy(refl_), destroy(reflDepth_);
    for (Image& i : down_) destroy(i);
    for (Image& i : up_) destroy(i);
}

// Every pipeline, made on a few threads; while they work the first start shows how far it is.
void Renderer::makePipes() {
    struct Job {
        Pipe* to;
        const char* cs;
        GfxDesc d;
    };
    std::vector<Job> jobs;
    auto comp = [&](Pipe& p, const char* cs) { jobs.push_back({&p, cs, {}}); };
    auto gfx = [&](Pipe& p, const GfxDesc& d) { jobs.push_back({&p, nullptr, d}); };
    GfxDesc f;
    f.vs = "full.vert", f.pass = &presentPass(), f.fs = tier_.small() ? "present.frag" : "composite.frag", f.spec[0] = 1;
    (tier_.small() ? gPresent_[0] : gComp_) = makeGfx(f);
    if (tier_.small()) f.spec[1] = 1, gPresent_[1] = makeGfx(f);
    GfxDesc u;
    u.vs = "ui.vert", u.fs = "ui.frag", u.pass = &presentPass(), u.blend = Blend::Premul;
    gUi_ = makeGfx(u);

    const u32 lite = tier_.lite;
    if (tier_.small()) {
        GfxDesc g;
        g.vs = "full.vert", g.fs = "composite.frag", g.pass = &pGrade_, g.spec[1] = lite;
        gfx(gComp_, g);
    }
    for (int wv = 2; wv >= 0; --wv) {
        GfxDesc d;
        d.world = u32(wv);
        d.pass = &pScene_, d.depthTest = d.depthWrite = true, d.mesh = true, d.attrs = 1 | 4;
        d.vs = lite ? "disc_lite.vert" : "disc.vert", d.fs = lite ? "disc_lite.frag" : "disc.frag";
        d.spec[0] = u32(tier_.lamps), d.spec[1] = lite ? u32(tier_.reflect > 0) : u32(tier_.taps), d.spec[2] = lite && tier_.level > 0;
        gfx(gDisc_[wv], d);  // the longest ones first
        for (int m = 0; m < (tier_.reflect > 0 ? 2 : 1); ++m) {
            const Pass* p = m ? &pRefl_ : &pScene_;
            d = GfxDesc{};
            d.world = u32(wv);
            d.pass = p, d.depthTest = d.depthWrite = true, d.mesh = true, d.cull = m ? 2 : 1;
            d.vs = "mesh.vert", d.fs = "mesh.frag", d.spec[1] = lite;
            gfx(gMesh_[m][wv], d);
            d.spec[0] = 1;
            gfx(gMeshCut_[m][wv], d);
            if (!m) {
                GfxDesc g = d;
                g.spec[0] = 2, g.depthWrite = false, g.blend = Blend::Premul;
                gfx(gGhost_[wv], g);
            }
            d.spec[0] = d.spec[1] = 0;
            d.vs = "crowd.vert", d.fs = "crowd.frag";
            gfx(gCrowd_[m][wv], d);
            d.mesh = false, d.vs = "bars.vert", d.fs = "bars.frag", d.cull = 0;
            gfx(gBars_[m][wv], d);
            GfxDesc b;
            b.world = u32(wv);
            b.pass = p, b.depthTest = true, b.blend = Blend::Premul;
            b.vs = "beam.vert", b.fs = "beam.frag";
            gfx(gBeam_[m][wv], b);
            b.vs = "sprite.vert", b.fs = "sprite.frag";
            gfx(gSprite_[m][wv], b);
            b.vs = "part.vert", b.fs = "part.frag";
            gfx(gPart_[m][wv], b);
            GfxDesc k;
            k.world = u32(wv);
            k.pass = p, k.vs = m ? "full.vert" : "tiles.vert", k.fs = "sky.frag", k.depthTest = true;
            if (!lite) gfx(gSky_[m][wv], k);
            k.vs = "full.vert", k.fs = "skycopy.frag", k.world = 2;
            if (lite && wv == 2) gfx(gSkyCopy_[m], k);
        }
        GfxDesc k;
        k.world = u32(wv);
        k.pass = &pBloom_, k.vs = "tiles.vert", k.fs = "sky.frag";
        if (lite) gfx(gSkyLow_[wv], k);
    }
    GfxDesc e;
    e.vs = "full.vert", e.fs = "env.frag", e.pass = &pEnv_;
    gfx(gEnv_, e);
    comp(cRipple_, "ripple.comp"), comp(cCurl_, "curl.comp"), comp(cVort_, "vort.comp"), comp(cDiv_, "div.comp"), comp(cPress_, "press.comp");
    comp(cFlow_, "flow.comp"), comp(cDye_, "dye.comp"), comp(cEmit_, "emit.comp"), comp(cParts_, "parts.comp"), comp(cEnvMip_, "envmip.comp");
    auto splat = [&](Pipe& to, const Pass& p) {
        GfxDesc q;
        q.vs = "splat.vert", q.fs = "splat.frag", q.pass = &p, q.blend = Blend::Add;
        gfx(to, q);
    };
    splat(gSplatV_, pVel_), splat(gSplatD_, pDye_), splat(gSplatR_, pVel_), splat(gSplatL_, pRad_);
    f = GfxDesc{};
    f.vs = "full.vert", f.pass = &pBloom_, f.fs = "bloom_down.frag";
    gfx(gDown_, f);
    f.fs = "bloom_up.frag";
    gfx(gUp_, f);

    const int n = int(jobs.size());
    std::atomic<int> next{0}, done{0};
    auto work = [&] {
        for (int i = next++; i < n; i = next++) {
            const Job& j = jobs[size_t(i)];
            *j.to = j.cs ? makeCompute(j.cs) : makeGfx(j.d);
            ++done;
        }
    };
    std::thread crew[3];
    for (std::thread& t : crew) t = std::thread(work);
    if (loading_) {
        while (done < n) loading_(float(done) / float(n));
    } else {
        work();
    }
    for (std::thread& t : crew) t.join();
}

// Only the interface: while the rest is being made.
bool Renderer::splash(DrawList& d, float time) {
    if (takeResized()) return false;
    if (!beginFrame()) return false;
    FrameU f{};
    f.eye.w = time;
    setFrameUniforms(&f, sizeof f);
    beginPresent();
    const Slice s = ring(size_t(maxv(d.ui.n, 1)) * sizeof(UiRec));
    std::memcpy(s.p, d.ui.v, size_t(d.ui.n) * sizeof(UiRec));
    struct {
        float rot[4], w, h, alpha, time;
    } up{};
    rotation(up.rot);
    up.w = float(width()), up.h = float(height()), up.alpha = 1, up.time = time;
    Binds b;
    b.tex[0] = {&font_, Samp::Clamp};
    bind(gUi_, b, s.off, &up, sizeof up);
    draw(6, u32(d.ui.n));
    endPass();
    endFrame();
    return true;
}

void Renderer::dropPipes() {
    for (Pipe* p : {&cRipple_, &cCurl_, &cVort_, &cDiv_, &cPress_, &cFlow_, &cDye_, &cEmit_, &cParts_, &cEnvMip_, &gSplatV_, &gSplatD_, &gSplatR_, &gSplatL_, &gEnv_, &gSkyCopy_[0],
                    &gSkyCopy_[1], &gDown_, &gUp_, &gComp_, &gPresent_[0], &gPresent_[1], &gUi_})
        destroy(*p);
    for (int w = 0; w < 3; ++w) {
        destroy(gDisc_[w]), destroy(gGhost_[w]), destroy(gSkyLow_[w]);
        for (int m = 0; m < 2; ++m)
            for (Pipe* p : {&gMesh_[m][w], &gMeshCut_[m][w], &gCrowd_[m][w], &gBars_[m][w], &gSky_[m][w], &gBeam_[m][w], &gSprite_[m][w], &gPart_[m][w]}) destroy(*p);
    }
}

void Renderer::close() {
    if (!ready_) return;
    waitIdle();
    dropPipes();
    dropSized();
    dropGround();
    destroy(pVel_), destroy(pDye_), destroy(pRad_), destroy(pEnv_);
    destroy(noise_), destroy(font_), destroy(labels_);
    for (Buffer* b : {&vb_, &ib_, &discV_, &discI_, &crowdB_}) destroy(*b);
    ready_ = false;
}

void Renderer::setTier(const Tier& t) {
    waitIdle();
    dropPipes();
    dropSized();
    dropGround();
    tier_ = t;
    makeGround();
    makeSized();
    makePipes();
}

void Renderer::resize() {
    waitIdle();
    dropPipes();
    dropSized();
    makeSized();
    makePipes();
}

void Renderer::calm() {
    waitIdle();
    dropGround();
    makeGround();
}

void Renderer::meshes(int world, int pass) {
    for (int m = 0; m < kModels; ++m) {
        const Range& r = meshR_[world][pass][m];
        if (!r.n) continue;
        const ModelInfo& i = info_[m];
        drawIndexed(i.indices, u32(r.n), i.firstIndex, i.baseVertex, r.off);
        triangles_ += int(i.indices / 3) * r.n;
    }
}

// ---- Which world is where -----------------------------------------------------------------------------------------------------------
// While a flip rolls or a drop splits the record, both worlds are on the screen, but most places show only one of them. A shader
// that knows a single world is much cheaper, so everything is sorted by what it shows: 0 side A, 1 side B, 2 the border is
// within `band` metres of the circle at `p` with radius `r`. (The same rules as sideB() and splitField() in common.glsl.)
int Renderer::worldOf(const FrameU& f, V2 p, float r, float band) const {
    if (wv_ < 2) return wv_;
    const float in = f.flip.z - len(p - V2{f.flip.x, f.flip.y});
    if (f.sides.x != f.sides.y && std::fabs(in) < r + maxv(f.flip.w, band)) return 2;
    bool b = (in > 0 ? f.sides.x : f.sides.y) > 0.5f;
    if (f.sides.z > 0) {
        const V2 n{f.split.x, f.split.y}, t{-n.y, n.x};
        const float away = dot(p, n) - f.split.z, edge = r + band + 0.05f;
        float lo = away, hi = away;
        if (std::fabs(away) < edge + f.split.w * 1.02f) {  // the wave itself decides
            const float* w = &f.wave[0].x;
            const float along = dot(p, t);
            const int i0 = int(std::floor(((along - r) * 0.02f + 0.5f) * 256)) - 1, i1 = int(std::floor(((along + r) * 0.02f + 0.5f) * 256)) + 2;
            float wl = 0, wh = 0;
            for (int i = i0; i <= i1; ++i) wl = minv(wl, w[i & 255]), wh = maxv(wh, w[i & 255]);
            lo += f.split.w * wl, hi += f.split.w * wh;
        }
        if (lo - edge < 0 && hi + edge > 0) return 2;
        if (lo > 0) b = !b;
    }
    return b;
}

void Renderer::discRuns(const FrameU& f) {
    runN_[0] = runN_[1] = runN_[2] = 0;
    if (wv_ < 2) {
        runs_[wv_][runN_[wv_]++] = {0, discIdx_};
        return;
    }
    for (int i = 0; i < patches_; ++i) {
        const Patch& q = patch_[i];
        const int w = worldOf(f, q.at, q.r, 0.55f * 4);
        if (runN_[w] && runs_[w][runN_[w] - 1].first + runs_[w][runN_[w] - 1].n == q.first) runs_[w][runN_[w] - 1].n += q.n;
        else runs_[w][runN_[w]++] = {q.first, q.n};
    }
}

// The sky behind it all, in tiles: none where the record hides it, the others sorted by world.
void Renderer::skyTiles(const FrameU& f, const DrawList& d) {
    constexpr int kSub = 3;  // looks a tile and direction
    static V4 list[3][kSkyX * kSkyY];
    u32 n[3] = {};
    struct Look { i8 world; bool hidden; };
    static Look look[kSkyY * kSub + 1][kSkyX * kSub + 1];
    const V3 eye{f.eye.x, f.eye.y, f.eye.z};
    const float hangC = std::cos(f.label.y), hangS = std::sin(f.label.y);
    for (int y = 0; y <= kSkyY * kSub; ++y)
        for (int x = 0; x <= kSkyX * kSub; ++x) {
            const V4 q = mul(f.invVp, V4{float(x) / float(kSkyX * kSub) * 2 - 1, float(y) / float(kSkyY * kSub) * 2 - 1, 0, 1});
            const V3 dir = norm(V3{q.x / q.w, q.y / q.w, q.z / q.w} - eye);
            Look& L = look[y][x];
            // Where the look meets the record, a little inside its edge, there is no sky to be seen.
            L.hidden = false;
            if (d.disc && dir.y < -0.05f && eye.y > 0.5f) {
                V2 g{}, was{};
                float sunk = 0;
                for (int k = 0; k < 5; ++k) {  // where the look meets the curve
                    const float t = (eye.y + sunk) / -dir.y;
                    was = g, g = {eye.x + dir.x * t, eye.z + dir.z * t};
                    const float far = maxv(len(g - V2{f.focus.x, f.focus.z}) - 5.0f, 0.0f);
                    sunk = f.focus.w * far * far;
                    if (len(g) > kDiscR) break;  // past the edge already
                }
                L.hidden = len(g) < kDiscR - 1.5f && len(g - was) < 0.5f;
            }
            if (wv_ < 2) {
                L.world = i8(wv_);
                continue;
            }
            const float up = dir.y * hangC + std::sqrt(maxv(1 - dir.y * dir.y, 0.0f)) * hangS;  // (hung lower, as in sky.frag)
            const V2 h = V2{dir.x, dir.z} * (1.0f / maxv(len(V2{dir.x, dir.z}), 1e-4f));
            const V2 sp = V2{f.focus.x, f.focus.z} + h * (42.0f + 130.0f * maxv(up, 0.0f));
            L.world = i8(worldOf(f, sp, 0.5f, 20.0f));
        }
    for (int y = 0; y < kSkyY; ++y)
        for (int x = 0; x < kSkyX; ++x) {
            bool hidden = true;
            int w = look[y * kSub][x * kSub].world;
            for (int j = 0; j <= kSub; ++j)
                for (int i = 0; i <= kSub; ++i) {
                    const Look& L = look[y * kSub + j][x * kSub + i];
                    hidden = hidden && L.hidden;
                    if (L.world != w) w = 2;
                }
            if (hidden) continue;
            list[w][n[w]++] = {float(x) / kSkyX, float(y) / kSkyY, float(x + 1) / kSkyX, float(y + 1) / kSkyY};
        }
    for (int w = 0; w < 3; ++w) {
        tileN_[w] = n[w];
        if (!n[w]) continue;
        const Slice s = ring(n[w] * sizeof(V4));
        std::memcpy(s.p, list[w], n[w] * sizeof(V4));
        tileOff_[w] = s.off;
    }
}

// Everything but the record itself: once as it is, once upside down for the mirror.
void Renderer::world(FrameU&, DrawList& d, bool mirror) {
    const int k = mirror ? 1 : 0;
    const float pc = mirror ? 1.0f : 0.0f;
    Binds mb;
    mb.tex[0] = {&env_, Samp::Clamp}, mb.tex[1] = {&dye_[di_], Samp::Clamp}, mb.tex[2] = {&rad_, Samp::Clamp}, mb.tex[3] = {&noise_, Samp::Repeat};
    bindMesh(vb_, ib_);
    for (int w = 0; w < 3 && !(skip_ & kNoMesh); ++w) {
        if (wv_ < 2 && w != wv_) continue;
        bind(gMesh_[k][w], mb, meshOff_, &pc, 4);
        meshes(w, 0);
        bind(gMeshCut_[k][w], mb, meshOff_, &pc, 4);
        meshes(w, 1);
    }
    if (d.crowd && !(skip_ & kNoCrowd)) {
        Binds cb;
        cb.tex[0] = {&env_, Samp::Clamp};
        cb.buf[0] = &crowdB_;
        const float c[4] = {pc, d.excite, d.sway, d.crowdY};
        bind(gCrowd_[k][wv_], cb, 0, c, 16);
        const ModelInfo& i = info_[int(Mdl::Dancer)];
        const int n = mirror ? tier_.crowd / 2 : tier_.crowd;
        drawIndexed(i.indices, u32(n), i.firstIndex, i.baseVertex);
        triangles_ += int(i.indices / 3) * n;
    }
    if (d.bars && !(skip_ & kNoBars)) {
        const float c[4] = {pc, float(kBars), kDiscR + 0.95f, d.barsTall};
        bind(gBars_[k][wv_], Binds{}, barsOff_, c, 16);
        draw(18, u32(kBars));
    }
}

bool Renderer::render(FrameU& f, DrawList& d, const Post& post, const Ground& g) {
    if (takeResized() && ready_) resize();
    if (!beginFrame()) return false;
    if (takeResized()) resize();  // (the swapchain was rebuilt inside beginFrame)
    triangles_ = 0;
    born_ = 0;
    wv_ = f.sides.z > 0 || f.sides.x != f.sides.y ? 2 : (f.sides.x > 0.5f ? 1 : 0);
    // Everything of the scene's size is drawn into the same share of its images.
    auto part = [&](u32 n) { return maxv(2u, minv(n, u32(float(n) * breath_ + 0.5f))); };
    const u32 vw = part(sceneW_), vh = part(sceneH_);
    f.screen = {float(vw), float(vh), 1.0f / float(vw), 1.0f / float(vh)};
    f.tier.w = breath_;
    f.disc.w = 1.0f / kDomain;
    f.tier.x = float(tier_.level);
    f.tier.y = tier_.reflect > 0 ? 1.0f : 0.0f;
    setFrameUniforms(&f, sizeof f);

    // Records into the ring: meshes sorted by the world they stand in, by pass and by model; the rest as they come.
    {
        int count[3][3][kModels] = {};
        struct How { u8 world, solid, ghost; };  // solid: 0 whole, 1 cut or dissolving, 255 not here
        static How how[decltype(d.mesh)::cap];
        for (int i = 0; i < d.mesh.n; ++i) {
            const MeshRec& r = d.mesh.v[i];
            How& h = how[i];
            const float squash = std::fabs(r.i.misc.z) - (r.i.misc.z < -5 ? 10.0f : 0.0f), scale = r.i.pos.w * maxv(1.0f, maxv(squash, 1.0f / std::sqrt(maxv(squash, 0.05f))));
            h.world = u8(worldOf(f, {r.i.pos.x, r.i.pos.z}, info_[int(r.m)].radius * scale, 0.1f));
            h.solid = r.pass == 0 ? 0 : (r.pass == 2 ? 255 : 1), h.ghost = r.pass >= 2;
            if (h.world < 2 && r.pass) {  // one world all over: it is here or it is not
                const bool here = r.i.misc.x > 1.5f || (r.i.misc.x > 0.5f) == (h.world == 1);
                if (here) h.ghost = 0, h.solid = h.solid == 1 && r.i.misc.y >= 0.999f ? 0 : h.solid;
                else h.solid = 255;
            }
            if (h.solid != 255) ++count[h.world][h.solid][int(r.m)];
            if (h.ghost) ++count[h.world][2][int(r.m)];
        }
        u32 at = 0;
        u32 fill[3][3][kModels];
        for (int w = 0; w < 3; ++w)
            for (int p = 0; p < 3; ++p)
                for (int m = 0; m < kModels; ++m) meshR_[w][p][m] = {at, count[w][p][m]}, fill[w][p][m] = at, at += u32(count[w][p][m]);
        const Slice s = ring(maxv(at, 1u) * sizeof(Inst));
        Inst* o = static_cast<Inst*>(s.p);
        for (int i = 0; i < d.mesh.n; ++i) {
            const MeshRec& r = d.mesh.v[i];
            const How& h = how[i];
            if (h.solid != 255) o[fill[h.world][h.solid][int(r.m)]++] = r.i;
            if (h.ghost) o[fill[h.world][2][int(r.m)]++] = r.i;
        }
        meshOff_ = s.off;
    }
    discRuns(f);
    skyTiles(f, d);
    auto put = [&](const void* v, int n, size_t each) {
        const Slice s = ring(size_t(maxv(n, 1)) * each);
        std::memcpy(s.p, v, size_t(n) * each);
        return s.off;
    };
    beamOff_ = put(d.beams.v, d.beams.n, sizeof(Beam));
    if (d.bars) {  // the spectrum three times round the edge, mirrored so it closes
        static V4 bar[kBars][2];
        const float* sp = &f.spec[0].x;
        for (int i = 0; i < kBars; ++i) {
            const float a = (float(i) + 0.5f) / float(kBars), t = a * 3, x = std::fabs(t - std::floor(t) - 0.5f) * 2;
            const float at = clampv(0.02f + 0.9f * std::pow(x, 1.25f), 0.0f, 0.999f) * 63;
            const int k = int(at);
            const float lv = lerp(sp[k], sp[minv(k + 1, 63)], at - float(k));
            bar[i][0] = {std::cos(a * kTau), std::sin(a * kTau), 0.10f + d.barsTall * std::pow(maxv(lv, 0.0f), 1.3f), kTau * (kDiscR + 0.95f) / float(kBars) * 0.31f};
            bar[i][1] = {lv, x, 0, 0};
        }
        barsOff_ = put(bar, kBars, sizeof bar[0]);
    }
    floorOff_ = put(d.floor.v, d.floor.n, sizeof(Sprite));
    spriteOff_ = put(d.sprites.v, d.sprites.n, sizeof(Sprite));

    // ---- The ground, simulated ------------------------------------------------------------------------------------------
    fragmentToCompute();
    const float dt = clampv(g.dt, 0.0f, 1.0f / 30);
    auto splats = [&](const Pipe& p, const Pass& pass, const Fb& fb, const Splat* v, int n) {
        if (!n) return;
        const u32 off = put(v, n, sizeof(Splat));
        beginPass(pass, fb);
        bind(p, Binds{}, off);
        draw(6, u32(n));
        endPass();
    };
    splats(gSplatR_, pVel_, fRip_[rip_], d.ripple.v, d.ripple.n);
    splats(gSplatV_, pVel_, fVel_[vi_], d.push.v, d.push.n);
    splats(gSplatD_, pDye_, fDye_[di_], d.dye.v, d.dye.n);
    const float edge = kDiscR / kDomain;
    if (!g.still && !(skip_ & kNoLiquid)) {
        const int gr = (tier_.rip + 7) / 8;
        // Steps small enough for the wave equation (it needs c dt / dx < 0.7), however slow the frame.
        const int steps = clampv(int(std::ceil(dt / 0.0092f)), 1, 4);
        for (int s = 0; s < steps; ++s) {
            const float cells = tier_.rip / kDomain, c = 13.0f;
            const float pc[5] = {dt / float(steps), c * c * cells * cells, 0.55f, float(tier_.rip), edge};
            Binds b;
            b.img[0] = &ripple_[rip_], b.img[1] = &ripple_[rip_ ^ 1];
            bind(cRipple_, b, 0, pc, sizeof pc);
            dispatch(u32(gr), u32(gr));
            rip_ ^= 1;
            computeBarrier();
        }
        const u32 n = u32((tier_.flow + 7) / 8);
        Binds b;
        b.img[0] = &vel_[vi_], b.img[1] = &curl_;
        bind(cCurl_, b);
        dispatch(n, n);
        computeBarrier();
        const float vp[2] = {dt, g.swirl};
        b = Binds{};
        b.img[0] = &vel_[vi_], b.img[1] = &curl_, b.img[2] = &vel_[vi_ ^ 1];
        bind(cVort_, b, 0, vp, sizeof vp);
        dispatch(n, n);
        vi_ ^= 1;
        computeBarrier();
        b = Binds{};
        b.img[0] = &vel_[vi_], b.img[1] = &div_;
        bind(cDiv_, b);
        dispatch(n, n);
        computeBarrier();
        for (int i = 0; i < tier_.press; ++i) {
            const float keep = i == 0 ? 0.8f : 1.0f;
            b = Binds{};
            b.img[0] = &press_[pi_], b.img[1] = &div_, b.img[2] = &press_[pi_ ^ 1];
            bind(cPress_, b, 0, &keep, 4);
            dispatch(n, n);
            pi_ ^= 1;
            computeBarrier();
        }
        const float fp[4] = {dt, std::exp(-dt * g.velFade), 1.0f / kDomain, edge};
        b = Binds{};
        b.tex[0] = {&vel_[vi_], Samp::Clamp}, b.tex[1] = {&press_[pi_], Samp::Clamp};
        b.img[0] = &vel_[vi_ ^ 1];
        bind(cFlow_, b, 0, fp, sizeof fp);
        dispatch(n, n);
        vi_ ^= 1;
        computeBarrier();
        const float dp[5] = {dt, std::exp(-dt * g.dyeFade), 1.0f / kDomain, edge, g.dyeSink};
        b = Binds{};
        b.tex[0] = {&dye_[di_], Samp::Clamp}, b.tex[1] = {&vel_[vi_], Samp::Clamp};
        b.img[0] = &dye_[di_ ^ 1];
        bind(cDye_, b, 0, dp, sizeof dp);
        const u32 dn = u32((tier_.dye + 7) / 8);
        dispatch(dn, dn);
        di_ ^= 1;
    }
    mark("liquid");
    // Births, then everyone moves.
    if (d.bursts.n) {
        Binds b;
        b.buf[0] = &parts_;
        for (int i = 0; i < d.bursts.n; ++i) {
            Burst& u = d.bursts.v[i];
            u.n[1] = minv(u.n[1], tier_.particles / 4);
            if (!u.n[1]) continue;
            u.n[0] = head_, u.n[2] = tier_.particles - 1;
            head_ = (head_ + u.n[1]) & (tier_.particles - 1);
            born_ += int(u.n[1]);
            bind(cEmit_, b, 0, &u, sizeof u);
            dispatch((u.n[1] + 63) / 64, 1);
        }
    }
    computeBarrier();
    {
        Binds b;
        b.buf[0] = &parts_;
        b.tex[0] = {&vel_[vi_], Samp::Clamp}, b.tex[1] = {&ripple_[rip_], Samp::Clamp}, b.tex[2] = {&noise_, Samp::Repeat};
        const float pc[4] = {dt, g.suck, float(tier_.particles), 0};
        bind(cParts_, b, 0, pc, sizeof pc);
        dispatch(tier_.particles / 64, 1);
        computeBarrier();
    }
    mark("particles");

    // ---- Light on the ground, the light probe ----------------------------------------------------------------------------
    {
        const u32 off = put(d.light.v, d.light.n, sizeof(Splat));
        const VkClearColorValue zero{};
        beginPass(pRad_, fRad_, &zero);
        if (d.light.n) {
            bind(gSplatL_, Binds{}, off);
            draw(6, u32(d.light.n));
        }
        endPass();
        beginPass(pEnv_, fEnv_);
        Binds b;
        b.tex[0] = {&noise_, Samp::Repeat}, b.tex[1] = {&dye_[di_], Samp::Clamp}, b.tex[2] = {&rad_, Samp::Clamp};
        const float pc[6] = {1, 0, 0, 1, 0, f.sides.y != f.sides.x && f.flip.z > 2 ? f.sides.x : f.sides.y};
        bind(gEnv_, b, 0, pc, sizeof pc);
        draw(3);
        endPass();
        for (int m = 0; m + 1 < kEnvMips; ++m) {
            Binds c;
            c.img[0] = &env_, c.imgMip[0] = m, c.img[1] = &env_, c.imgMip[1] = m + 1;
            bind(cEnvMip_, c);
            const u32 s = u32(kEnv >> (m + 1));
            dispatch((s + 7) / 8, (s + 7) / 8);
            computeBarrier();
        }
    }
    mark("light");

    // ---- The two worlds, mirrored and plain ---------------------------------------------------------------------------------
    const VkClearColorValue black{};
    Binds waves;  // what lies on the record rides its waves
    waves.tex[2] = {&ripple_[rip_], Samp::Clamp};
    Binds sky;
    sky.tex[0] = {&noise_, Samp::Repeat};
    Binds nz;
    nz.tex[0] = {&noise_, Samp::Repeat};
    Binds pb;
    pb.buf[0] = &parts_;
    if (tier_.reflect > 0) {
        beginPass(pRefl_, fRefl_, &black, part(refl_.w), part(refl_.hgt));
        world(f, d, true);
        if (tier_.lite) {
            Binds e;
            e.tex[0] = {&env_, Samp::Clamp};
            const float sp[8] = {1, 0, 0, 1, 0, 1, 1, 1};
            bind(gSkyCopy_[1], e, 0, sp, sizeof sp);
        } else {
            const float sp[6] = {1, 0, 0, 1, 0, 1};
            bind(gSky_[1][wv_], sky, 0, sp, sizeof sp);
        }
        draw(3);
        const float one = 1;
        if (d.beams.n) bind(gBeam_[1][wv_], nz, beamOff_, &one, 4), draw(72, u32(d.beams.n));
        if (d.sprites.n) bind(gSprite_[1][wv_], waves, spriteOff_, &one, 4), draw(6, u32(d.sprites.n));
        if (tier_.level >= 2) bind(gPart_[1][wv_], pb, 0, &one, 4), draw(6 * tier_.particles);
        endPass();
        mark("mirror");
    }
    auto shareOf = [&](const Image& i) { return V2{float(part(i.w)) / float(i.w), float(part(i.hgt)) / float(i.hgt)}; };
    if (tier_.skyDiv > 1 && !(skip_ & kNoSky)) {
        beginPass(pBloom_, fSky_, nullptr, part(sky_.w), part(sky_.hgt));
        const float sp[6] = {1, 0, 0, 1, 0, 0};
        for (int w = 0; w < 3; ++w)
            if (tileN_[w]) bind(gSkyLow_[w], sky, tileOff_[w], sp, sizeof sp), draw(6, tileN_[w]);
        endPass();
        mark("sky");
    }
    beginPass(pScene_, fScene_, &black, vw, vh);
    world(f, d, false);
    if (d.disc && !(skip_ & kNoDisc)) {
        Binds b;
        b.tex[0] = {tier_.reflect > 0 ? &refl_ : &env_, Samp::Clamp}, b.tex[1] = {&dye_[di_], Samp::Clamp}, b.tex[2] = {&ripple_[rip_], Samp::Clamp}, b.tex[3] = {&rad_, Samp::Clamp};
        b.tex[4] = {&noise_, Samp::Repeat}, b.tex[5] = {&env_, Samp::Clamp}, b.tex[6] = {&labels_, Samp::Clamp};
        bindMesh(discV_, discI_);
        for (int w = 0; w < 3; ++w) {
            if (!runN_[w]) continue;
            bind(gDisc_[w], b);
            for (int i = 0; i < runN_[w]; ++i) drawIndexed(runs_[w][i].n, 1, runs_[w][i].first, 0);
        }
        triangles_ += int(discIdx_ / 3);
    }
    if (tier_.skyDiv > 1) {
        const V2 k = shareOf(sky_);
        const float sp[8] = {1, 0, 0, 1, 0, 0, k.x - 0.5f / float(sky_.w), k.y - 0.5f / float(sky_.hgt)};
        Binds b;
        b.tex[0] = {&sky_, Samp::Clamp};
        if (!(skip_ & kNoSky)) bind(gSkyCopy_[0], b, 0, sp, sizeof sp), draw(3);
    } else if (!(skip_ & kNoSky)) {
        const float sp[6] = {1, 0, 0, 1, 0, 0};
        for (int w = 0; w < 3; ++w)
            if (tileN_[w]) bind(gSky_[0][w], sky, tileOff_[w], sp, sizeof sp), draw(6, tileN_[w]);
    }
    const float zero = 0;
    if (d.floor.n && !(skip_ & kNoSprites)) bind(gSprite_[0][wv_], waves, floorOff_, &zero, 4), draw(6, u32(d.floor.n));
    if (!(skip_ & kNoMesh)) {
        Binds mb;
        mb.tex[0] = {&env_, Samp::Clamp}, mb.tex[1] = {&dye_[di_], Samp::Clamp}, mb.tex[2] = {&rad_, Samp::Clamp}, mb.tex[3] = {&noise_, Samp::Repeat};
        bindMesh(vb_, ib_);
        for (int w = 0; w < 3; ++w) {
            if (wv_ < 2 && w != wv_) continue;
            bind(gGhost_[w], mb, meshOff_, &zero, 4);
            meshes(w, 2);
        }
    }
    if (!(skip_ & kNoParts)) bind(gPart_[0][wv_], pb, 0, &zero, 4), draw(6 * tier_.particles);
    if (d.beams.n && !(skip_ & kNoBeams)) bind(gBeam_[0][wv_], nz, beamOff_, &zero, 4), draw(72, u32(d.beams.n));
    if (d.sprites.n && !(skip_ & kNoSprites)) bind(gSprite_[0][wv_], waves, spriteOff_, &zero, 4), draw(6, u32(d.sprites.n));
    endPass();
    mark("scene");

    // ---- Bloom ----------------------------------------------------------------------------------------------------------------
    auto share = [&](const Image& i) { return V2{float(part(i.w)) / float(i.w), float(part(i.hgt)) / float(i.hgt)}; };
    for (int i = 0; i < 6; ++i) {
        const Image& src = i ? down_[i - 1] : scene_;
        const V2 k = share(src);
        const float pc[12] = {1, 0, 0, 1, 0, i ? 0.0f : 1.0f, 1.0f / float(src.w), 1.0f / float(src.hgt), 0.55f, 0, k.x, k.y};
        Binds b;
        b.tex[0] = {&src, Samp::Clamp};
        beginPass(pBloom_, fDown_[i], nullptr, part(down_[i].w), part(down_[i].hgt));
        bind(gDown_, b, 0, pc, sizeof pc);
        draw(3);
        endPass();
    }
    static const float kW[6] = {0.42f, 0.36f, 0.32f, 0.30f, 0.26f, 0.24f};
    for (int i = 4; i >= 0; --i) {
        const Image& c = i == 4 ? down_[5] : up_[i + 1];
        const V2 k = share(c), q = share(down_[i]);
        const float pc[16] = {1, 0, 0, 1, 0, i == 4 ? kW[5] : 1.0f, 1.0f / float(c.w), 1.0f / float(c.hgt), kW[i], 0, 0, 0, k.x, k.y, q.x, q.y};
        Binds b;
        b.tex[0] = {&c, Samp::Clamp}, b.tex[1] = {&down_[i], Samp::Clamp};
        beginPass(pBloom_, fUp_[i], nullptr, part(up_[i].w), part(up_[i].hgt));
        bind(gUp_, b, 0, pc, sizeof pc);
        draw(3);
        endPass();
    }
    mark("bloom");

    // ---- The lens, the interface --------------------------------------------------------------------------------------------------
    struct {
        float rot[4];
        float z, bloom, split, vignette;
        V4 tone, tint, shock[3], k;
    } cp;
    rotation(cp.rot);
    cp.z = 0, cp.bloom = post.bloom, cp.split = post.split, cp.vignette = post.vignette;
    cp.tone = {post.exposure, post.saturation, post.contrast, post.fade};
    cp.tint = v4(post.tint, f.eye.w);
    for (int i = 0; i < 3; ++i) cp.shock[i] = post.shock[i];
    const V2 ks = share(scene_), kb = share(up_[0]);
    cp.k = {ks.x, ks.y, kb.x, kb.y};
    static_assert(sizeof cp <= 128);
    Binds c;
    c.tex[0] = {&scene_, Samp::Clamp}, c.tex[1] = {&up_[0], Samp::Clamp};
    if (tier_.small()) {
        const float turn[4] = {cp.rot[0], cp.rot[1], cp.rot[2], cp.rot[3]};
        cp.rot[0] = cp.rot[3] = 1, cp.rot[1] = cp.rot[2] = 0;
        beginPass(pGrade_, fGrade_, nullptr, vw, vh);
        bind(gComp_, c, 0, &cp, sizeof cp);
        draw(3);
        endPass();
        mark("grade");
        beginPresent();
        const float pp[8] = {turn[0], turn[1], turn[2], turn[3], 0, 5.588238f * float(std::fmod(double(f.eye.w) * 60, 64.0)), (float(vw) - 0.5f) / float(sceneW_), (float(vh) - 0.5f) / float(sceneH_)};
        Binds g;
        g.tex[0] = {&graded_, Samp::Clamp};
        bind(gPresent_[tier_.smooth > 1 || (tier_.smooth == 1 && wv_ < 2 && breath_ > 0.95f)], g, 0, pp, sizeof pp);
        draw(3);
    } else {
        beginPresent();
        bind(gComp_, c, 0, &cp, sizeof cp);
        draw(3);
    }
    if (d.ui.n) {
        const u32 off = put(d.ui.v, d.ui.n, sizeof(UiRec));
        struct {
            float rot[4], w, h, alpha, time;
        } up{};
        rotation(up.rot);
        up.w = float(width()), up.h = float(height()), up.alpha = post.uiAlpha, up.time = f.eye.w;
        Binds b;
        b.tex[0] = {&font_, Samp::Clamp};
        bind(gUi_, b, off, &up, sizeof up);
        draw(6, u32(d.ui.n));
    }
    endPass();
    mark("lens");
    endFrame();
    return true;
}

}  // namespace rv
