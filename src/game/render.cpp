#include "game/render.h"

#include <atomic>
#include <cstring>
#include <thread>
#include <vector>

namespace rv {

using namespace gpu;

namespace {

constexpr int kRip = 256, kRad = 384, kEnv = 128, kEnvMips = 6, kBars = 192;
constexpr int kRings = 74, kSegs = 176;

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

}  // namespace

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
    const int row = kSegs + 1;
    for (int r = 0; r + 1 < kRings; ++r)
        for (int s = 0; s < kSegs; ++s) {
            const u16 a = u16(r * row + s), b = u16(a + 1), c = u16(a + row), d = u16(c + 1);
            const u16 q[6] = {a, b, c, b, d, c};
            di.insert(di.end(), q, q + 6);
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
    for (Image& i : ripple_) i = makeImage(kRip, kRip, VK_FORMAT_R16G16_SFLOAT, use);
    const u32 n = u32(tier_.flow), dn = u32(tier_.dye);
    for (Image& i : vel_) i = makeImage(n, n, VK_FORMAT_R16G16_SFLOAT, use);
    curl_ = makeImage(n, n, VK_FORMAT_R16_SFLOAT, kSampled | kStorage);
    div_ = makeImage(n, n, VK_FORMAT_R16_SFLOAT, kSampled | kStorage);
    for (Image& i : press_) i = makeImage(n, n, VK_FORMAT_R16_SFLOAT, kSampled | kStorage);
    for (Image& i : dye_) i = makeImage(dn, dn, VK_FORMAT_R16G16B16A16_SFLOAT, use);
    rad_ = makeImage(kRad, kRad, VK_FORMAT_R16G16B16A16_SFLOAT, kSampled | kColor);
    env_ = makeImage(kEnv, kEnv, VK_FORMAT_R16G16B16A16_SFLOAT, use, kEnvMips);
    for (int i = 0; i < 2; ++i) {
        fRip_[i] = makeFb(pVel_, &ripple_[i].view, 1, kRip, kRip);
        fVel_[i] = makeFb(pVel_, &vel_[i].view, 1, n, n);
        fDye_[i] = makeFb(pDye_, &dye_[i].view, 1, dn, dn);
    }
    fRad_ = makeFb(pRad_, &rad_.view, 1, kRad, kRad);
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
    RV_LOG("lacquer: display %ux%u, scene %ux%u x%u, mirror %ux%u, hdr format %d, tier %d", width(), height(), sceneW_, sceneH_, ms, rw, rh, int(hdr_), tier_.level);
}

void Renderer::dropSized() {
    destroy(fScene_), destroy(fRefl_);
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
    f.vs = "full.vert", f.pass = &presentPass(), f.fs = "composite.frag", f.spec[0] = 1;
    gComp_ = makeGfx(f);
    GfxDesc u;
    u.vs = "ui.vert", u.fs = "ui.frag", u.pass = &presentPass(), u.blend = Blend::Premul;
    gUi_ = makeGfx(u);

    GfxDesc d;
    d.pass = &pScene_, d.vs = "disc.vert", d.fs = "disc.frag", d.depthTest = d.depthWrite = true, d.mesh = true;
    d.spec[0] = u32(tier_.lamps), d.spec[1] = u32(tier_.taps);
    d.attrs = 1 | 4;
    gfx(gDisc_, d);  // the longest ones first
    for (int m = 0; m < (tier_.reflect > 0 ? 2 : 1); ++m) {
        const Pass* p = m ? &pRefl_ : &pScene_;
        d = GfxDesc{};
        d.pass = p, d.depthTest = d.depthWrite = true, d.mesh = true, d.cull = m ? 2 : 1;
        d.vs = "mesh.vert", d.fs = "mesh.frag";
        gfx(gMesh_[m], d);
        d.spec[0] = 1;
        gfx(gMeshCut_[m], d);
        GfxDesc g = d;
        g.spec[0] = 2, g.depthWrite = false, g.blend = Blend::Premul;
        gfx(m ? gGhostR_ : gGhost_, g);
        d.spec[0] = 0;
        d.vs = "crowd.vert", d.fs = "crowd.frag";
        gfx(gCrowd_[m], d);
        d.mesh = false, d.vs = "bars.vert", d.fs = "bars.frag", d.cull = 0;
        gfx(gBars_[m], d);
        GfxDesc k;
        k.pass = p, k.vs = "full.vert", k.fs = "sky.frag", k.depthTest = true;
        gfx(gSky_[m], k);
        GfxDesc b;
        b.pass = p, b.depthTest = true, b.blend = Blend::Premul;
        b.vs = "beam.vert", b.fs = "beam.frag";
        gfx(gBeam_[m], b);
        b.vs = "sprite.vert", b.fs = "sprite.frag";
        gfx(gSprite_[m], b);
        b.vs = "part.vert", b.fs = "part.frag";
        gfx(gPart_[m], b);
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
    for (Pipe* p : {&cRipple_, &cCurl_, &cVort_, &cDiv_, &cPress_, &cFlow_, &cDye_, &cEmit_, &cParts_, &cEnvMip_, &gSplatV_, &gSplatD_, &gSplatR_, &gSplatL_, &gEnv_,
                    &gMesh_[0], &gMesh_[1], &gMeshCut_[0], &gMeshCut_[1], &gGhost_, &gGhostR_, &gCrowd_[0], &gCrowd_[1], &gBars_[0], &gBars_[1], &gDisc_, &gSky_[0],
                    &gSky_[1], &gBeam_[0], &gBeam_[1], &gSprite_[0], &gSprite_[1], &gPart_[0], &gPart_[1], &gDown_, &gUp_, &gComp_, &gUi_})
        destroy(*p);
}

void Renderer::close() {
    if (!ready_) return;
    waitIdle();
    dropPipes();
    dropSized();
    dropGround();
    destroy(pVel_), destroy(pDye_), destroy(pRad_), destroy(pEnv_);
    destroy(noise_), destroy(font_);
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

void Renderer::meshes(const DrawList&, int pass, bool mirror) {
    for (int m = 0; m < kModels; ++m) {
        const Range& r = meshR_[pass][m];
        if (!r.n) continue;
        const ModelInfo& i = info_[m];
        drawIndexed(i.indices, u32(r.n), i.firstIndex, i.baseVertex, r.off);
        triangles_ += int(i.indices / 3) * r.n;
    }
    (void)mirror;
}

// Everything but the record itself: once as it is, once upside down for the mirror.
void Renderer::world(FrameU&, DrawList& d, bool mirror) {
    const int k = mirror ? 1 : 0;
    const float pc = mirror ? 1.0f : 0.0f;
    Binds mb;
    mb.tex[0] = {&env_, Samp::Clamp}, mb.tex[1] = {&dye_[di_], Samp::Clamp}, mb.tex[2] = {&rad_, Samp::Clamp}, mb.tex[3] = {&noise_, Samp::Repeat};
    const u32 recs = meshR_[3][0].off;
    bindMesh(vb_, ib_);
    bind(gMesh_[k], mb, recs, &pc, 4);
    meshes(d, 0, mirror);
    bind(gMeshCut_[k], mb, recs, &pc, 4);
    meshes(d, 1, mirror);
    if (d.crowd) {
        Binds cb;
        cb.tex[0] = {&env_, Samp::Clamp};
        cb.buf[0] = &crowdB_;
        const float c[4] = {pc, d.excite, d.sway, d.crowdY};
        bind(gCrowd_[k], cb, 0, c, 16);
        const ModelInfo& i = info_[int(Mdl::Dancer)];
        const int n = mirror ? tier_.crowd / 2 : tier_.crowd;
        drawIndexed(i.indices, u32(n), i.firstIndex, i.baseVertex);
        triangles_ += int(i.indices / 3) * n;
    }
    if (d.bars) {
        const float c[4] = {pc, float(kBars), kDiscR + 0.95f, d.barsTall};
        bind(gBars_[k], Binds{}, 0, c, 16);
        draw(18, u32(kBars));
    }
}

bool Renderer::render(FrameU& f, DrawList& d, const Post& post, const Ground& g) {
    if (takeResized() && ready_) resize();
    if (!beginFrame()) return false;
    if (takeResized()) resize();  // (the swapchain was rebuilt inside beginFrame)
    triangles_ = 0;
    born_ = 0;
    f.screen = {float(sceneW_), float(sceneH_), 1.0f / float(sceneW_), 1.0f / float(sceneH_)};
    f.disc.w = 1.0f / kDomain;
    f.tier.x = float(tier_.level);
    f.tier.y = tier_.reflect > 0 ? 1.0f : 0.0f;
    setFrameUniforms(&f, sizeof f);

    // Records into the ring: meshes sorted by pass and model, the rest as they come.
    {
        int count[3][kModels] = {};
        for (int i = 0; i < d.mesh.n; ++i) {
            const MeshRec& r = d.mesh.v[i];
            if (r.pass == 3) ++count[1][int(r.m)], ++count[2][int(r.m)];
            else ++count[r.pass][int(r.m)];
        }
        u32 at = 0;
        u32 fill[3][kModels];
        for (int p = 0; p < 3; ++p)
            for (int m = 0; m < kModels; ++m) meshR_[p][m] = {at, count[p][m]}, fill[p][m] = at, at += u32(count[p][m]);
        const Slice s = ring(maxv(at, 1u) * sizeof(Inst));
        Inst* o = static_cast<Inst*>(s.p);
        for (int i = 0; i < d.mesh.n; ++i) {
            const MeshRec& r = d.mesh.v[i];
            if (r.pass == 3) o[fill[1][int(r.m)]++] = r.i, o[fill[2][int(r.m)]++] = r.i;
            else o[fill[r.pass][int(r.m)]++] = r.i;
        }
        meshR_[3][0].off = s.off;
    }
    auto put = [&](const void* v, int n, size_t each) {
        const Slice s = ring(size_t(maxv(n, 1)) * each);
        std::memcpy(s.p, v, size_t(n) * each);
        return s.off;
    };
    beamOff_ = put(d.beams.v, d.beams.n, sizeof(Beam));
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
    if (!g.still) {
        const int gr = (kRip + 7) / 8;
        // Steps small enough for the wave equation (it needs c dt / dx < 0.7), however slow the frame.
        const int steps = clampv(int(std::ceil(dt / 0.0092f)), 1, 4);
        for (int s = 0; s < steps; ++s) {
            const float cells = kRip / kDomain, c = 13.0f;
            const float pc[5] = {dt / float(steps), c * c * cells * cells, 0.55f, float(kRip), edge};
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
    Binds sky;
    sky.tex[0] = {&noise_, Samp::Repeat};
    Binds nz;
    nz.tex[0] = {&noise_, Samp::Repeat};
    Binds pb;
    pb.buf[0] = &parts_;
    if (tier_.reflect > 0) {
        beginPass(pRefl_, fRefl_, &black);
        world(f, d, true);
        const float sp[6] = {1, 0, 0, 1, 0, 1};
        bind(gSky_[1], sky, 0, sp, sizeof sp);
        draw(3);
        const float one = 1;
        if (d.beams.n) bind(gBeam_[1], nz, beamOff_, &one, 4), draw(72, u32(d.beams.n));
        if (d.sprites.n) bind(gSprite_[1], Binds{}, spriteOff_, &one, 4), draw(6, u32(d.sprites.n));
        if (tier_.level >= 2) bind(gPart_[1], pb, 0, &one, 4), draw(6 * tier_.particles);
        endPass();
        mark("mirror");
    }
    beginPass(pScene_, fScene_, &black);
    world(f, d, false);
    if (d.disc) {
        Binds b;
        b.tex[0] = {tier_.reflect > 0 ? &refl_ : &env_, Samp::Clamp}, b.tex[1] = {&dye_[di_], Samp::Clamp}, b.tex[2] = {&ripple_[rip_], Samp::Clamp}, b.tex[3] = {&rad_, Samp::Clamp};
        b.tex[4] = {&noise_, Samp::Repeat}, b.tex[5] = {&env_, Samp::Clamp};
        bindMesh(discV_, discI_);
        bind(gDisc_, b);
        drawIndexed(discIdx_, 1, 0, 0);
        triangles_ += int(discIdx_ / 3);
    }
    const float sp[6] = {1, 0, 0, 1, 0, 0};
    bind(gSky_[0], sky, 0, sp, sizeof sp);
    draw(3);
    const float zero = 0;
    if (d.floor.n) bind(gSprite_[0], Binds{}, floorOff_, &zero, 4), draw(6, u32(d.floor.n));
    {
        Binds mb;
        mb.tex[0] = {&env_, Samp::Clamp}, mb.tex[1] = {&dye_[di_], Samp::Clamp}, mb.tex[2] = {&rad_, Samp::Clamp}, mb.tex[3] = {&noise_, Samp::Repeat};
        bindMesh(vb_, ib_);
        bind(gGhost_, mb, meshR_[3][0].off, &zero, 4);
        meshes(d, 2, false);
    }
    bind(gPart_[0], pb, 0, &zero, 4);
    draw(6 * tier_.particles);
    if (d.beams.n) bind(gBeam_[0], nz, beamOff_, &zero, 4), draw(72, u32(d.beams.n));
    if (d.sprites.n) bind(gSprite_[0], Binds{}, spriteOff_, &zero, 4), draw(6, u32(d.sprites.n));
    endPass();
    mark("scene");

    // ---- Bloom ----------------------------------------------------------------------------------------------------------------
    for (int i = 0; i < 6; ++i) {
        const Image& src = i ? down_[i - 1] : scene_;
        const float pc[9] = {1, 0, 0, 1, 0, i ? 0.0f : 1.0f, 1.0f / float(src.w), 1.0f / float(src.hgt), 0.55f};
        Binds b;
        b.tex[0] = {&src, Samp::Clamp};
        beginPass(pBloom_, fDown_[i]);
        bind(gDown_, b, 0, pc, sizeof pc);
        draw(3);
        endPass();
    }
    static const float kW[6] = {0.42f, 0.36f, 0.32f, 0.30f, 0.26f, 0.24f};
    for (int i = 4; i >= 0; --i) {
        const Image& c = i == 4 ? down_[5] : up_[i + 1];
        const float pc[9] = {1, 0, 0, 1, 0, i == 4 ? kW[5] : 1.0f, 1.0f / float(c.w), 1.0f / float(c.hgt), kW[i]};
        Binds b;
        b.tex[0] = {&c, Samp::Clamp}, b.tex[1] = {&down_[i], Samp::Clamp};
        beginPass(pBloom_, fUp_[i]);
        bind(gUp_, b, 0, pc, sizeof pc);
        draw(3);
        endPass();
    }
    mark("bloom");

    // ---- The lens, the interface --------------------------------------------------------------------------------------------------
    struct {
        float rot[4];
        float z, bloom, split, vignette;
        V4 tone, tint, shock[3];
    } cp;
    rotation(cp.rot);
    cp.z = 0, cp.bloom = post.bloom, cp.split = post.split, cp.vignette = post.vignette;
    cp.tone = {post.exposure, post.saturation, post.contrast, post.fade};
    cp.tint = v4(post.tint, f.eye.w);
    for (int i = 0; i < 3; ++i) cp.shock[i] = post.shock[i];
    beginPresent();
    Binds c;
    c.tex[0] = {&scene_, Samp::Clamp}, c.tex[1] = {&up_[0], Samp::Clamp};
    bind(gComp_, c, 0, &cp, sizeof cp);
    draw(3);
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
