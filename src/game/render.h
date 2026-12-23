#pragma once
#include <functional>
// LACQUER: the frame, pass by pass. Compute: the record's waves, the liquid, the particles. Then the ground's light, the light
// probe, the mirror world, the scene, the bloom, the lens and the interface.

#include "game/frame.h"
#include "gpu/gpu.h"

namespace rv {

class Renderer {
public:
    bool init(const Tier& tier, const ModelPack& models, const u8* fontPx, int fontW, int fontH);
    void close();
    // While the pipelines are made: called again and again with how far it is (0..1).
    void whileLoading(std::function<void(float)> f) { loading_ = std::move(f); }
    bool splash(DrawList& d, float time);
    void breathe(float k) { breath_ = clampv(k, 0.5f, 1.0f); }  // the share of the scene's size drawn: follows the load
    float breath() const { return breath_; }
    void without(const char* parts);      // measurements: "disc,sky,crowd,bars,mesh,parts,beams,sprites,liquid,bloom"
    void setTier(const Tier& t);          // rebuilds what depends on it
    const Tier& tier() const { return tier_; }
    void resize();                        // the display's size changed
    // Records and submits one frame. False: nothing could be drawn (no surface).
    bool render(FrameU& f, DrawList& d, const Post& post, const Ground& g);
    void calm();                          // the ground at rest, the particles gone (a new run)
    int particlesBorn() const { return born_; }
    int triangles() const { return triangles_; }
    int sceneW() const { return int(sceneW_); }
    int sceneH() const { return int(sceneH_); }

private:
    void makeSized();
    void dropSized();
    void makePipes();
    void dropPipes();
    void makeGround();
    void dropGround();
    void meshes(int world, int pass);
    int worldOf(const FrameU& f, V2 p, float r, float band) const;
    void discRuns(const FrameU& f);
    void skyTiles(const FrameU& f, const DrawList& d);
    void world(FrameU& f, DrawList& d, bool mirror);

    Tier tier_;
    bool ready_ = false;
    // Still things.
    gpu::Buffer vb_, ib_, discV_, discI_, crowdB_, parts_;
    u32 discIdx_ = 0;
    static constexpr int kPatchRings = 6, kPatchSegs = 4, kPatches = 13 * 64, kSkyX = 20, kSkyY = 12;
    struct Patch { V2 at; float r; u32 first, n; };
    Patch patch_[kPatches];                       // the record in pieces: each is drawn by the shader of the world it shows
    int patches_ = 0;
    struct Run { u32 first, n; };
    Run runs_[3][kPatches];
    int runN_[3] = {};
    u32 tileOff_[3] = {}, tileN_[3] = {};         // the sky's tiles by world
    ModelInfo info_[kModels];
    gpu::Image noise_, font_, labels_;
    // The ground.
    gpu::Image ripple_[2], vel_[2], curl_, div_, press_[2], dye_[2], rad_, env_;
    int rip_ = 0, vi_ = 0, pi_ = 0, di_ = 0;
    gpu::Pass pVel_, pDye_, pRad_, pEnv_;
    gpu::Fb fVel_[2], fDye_[2], fRip_[2], fRad_, fEnv_;
    // The picture.
    VkFormat hdr_ = VK_FORMAT_UNDEFINED, depthFmt_ = VK_FORMAT_UNDEFINED;
    u32 sceneW_ = 0, sceneH_ = 0;
    gpu::Image msColor_, msDepth_, scene_, refl_, reflDepth_, down_[6], up_[5], sky_, graded_;
    gpu::Pass pScene_, pRefl_, pBloom_, pGrade_;
    gpu::Fb fScene_, fRefl_, fDown_[6], fUp_[5], fSky_, fGrade_;
    // Pipelines.
    float breath_ = 1;
    std::function<void(float)> loading_;
    gpu::Pipe cRipple_, cCurl_, cVort_, cDiv_, cPress_, cFlow_, cDye_, cEmit_, cParts_, cEnvMip_;
    gpu::Pipe gSplatV_, gSplatD_, gSplatR_, gSplatL_, gEnv_;
    // By mirror (0 plain, 1 mirrored) and by world (0 side A, 1 side B, 2 both).
    gpu::Pipe gMesh_[2][3], gMeshCut_[2][3], gGhost_[3], gCrowd_[2][3], gBars_[2][3], gDisc_[3], gSky_[2][3], gBeam_[2][3], gSprite_[2][3], gPart_[2][3];
    gpu::Pipe gSkyLow_[3], gSkyCopy_[2];
    int wv_ = 2;            // the world of this frame
    u32 skip_ = 0;
    gpu::Pipe gDown_, gUp_, gComp_, gPresent_[2], gUi_;  // (light tiers: gComp_ grades at the scene's size, gPresent_ fills the screen, [1] smoothing the edges)
    // Per frame.
    struct Range { u32 off; int n; };
    Range meshR_[3][3][kModels];  // by world, by pass
    u32 meshOff_ = 0;
    u32 beamOff_ = 0, floorOff_ = 0, spriteOff_ = 0, barsOff_ = 0;
    u32 head_ = 0;  // the next particle's slot
    int born_ = 0, triangles_ = 0;
};

}  // namespace rv
