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
    void meshes(const DrawList& d, int pass, bool mirror);
    void world(FrameU& f, DrawList& d, bool mirror);

    Tier tier_;
    bool ready_ = false;
    // Still things.
    gpu::Buffer vb_, ib_, discV_, discI_, crowdB_, parts_;
    u32 discIdx_ = 0;
    ModelInfo info_[kModels];
    gpu::Image noise_, font_;
    // The ground.
    gpu::Image ripple_[2], vel_[2], curl_, div_, press_[2], dye_[2], rad_, env_;
    int rip_ = 0, vi_ = 0, pi_ = 0, di_ = 0;
    gpu::Pass pVel_, pDye_, pRad_, pEnv_;
    gpu::Fb fVel_[2], fDye_[2], fRip_[2], fRad_, fEnv_;
    // The picture.
    VkFormat hdr_ = VK_FORMAT_UNDEFINED, depthFmt_ = VK_FORMAT_UNDEFINED;
    u32 sceneW_ = 0, sceneH_ = 0;
    gpu::Image msColor_, msDepth_, scene_, refl_, reflDepth_, down_[6], up_[5];
    gpu::Pass pScene_, pRefl_, pBloom_;
    gpu::Fb fScene_, fRefl_, fDown_[6], fUp_[5];
    // Pipelines.
    std::function<void(float)> loading_;
    gpu::Pipe cRipple_, cCurl_, cVort_, cDiv_, cPress_, cFlow_, cDye_, cEmit_, cParts_, cEnvMip_;
    gpu::Pipe gSplatV_, gSplatD_, gSplatR_, gSplatL_, gEnv_;
    gpu::Pipe gMesh_[2], gMeshCut_[2], gGhost_, gCrowd_[2], gBars_[2], gDisc_, gSky_[2], gBeam_[2], gSprite_[2], gPart_[2], gGhostR_;
    gpu::Pipe gDown_, gUp_, gComp_, gUi_;
    // Per frame.
    struct Range { u32 off; int n; };
    Range meshR_[4][kModels];
    u32 beamOff_ = 0, floorOff_ = 0, spriteOff_ = 0;
    u32 head_ = 0;  // the next particle's slot
    int born_ = 0, triangles_ = 0;
};

}  // namespace rv
