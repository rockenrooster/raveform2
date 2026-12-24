#pragma once
// The game's models. All are sculpted in code (sculpt.cpp) on the PC and packed into assets/models.bin; the game reads them.
#include <vector>

#include "core/math.h"
#include "gpu/mesh_vertex.h"

namespace rv {

enum class Mdl : u8 {
    Ship, Tick, Note, Kick, Hat, Snare, Wobble, Echo, Chord, Loop, Siren, SirenHead, Clap, Sub, Glitch, ArpHead, ArpBody, Peak, Drone, Phaser,
    Stereo, Mute,
    Spindle, Cell, Shard, Bomb, Quill,
    PropSpeaker, PropArch, PropPalm, PropDune, PropCoral, PropGear, PropColumn, PropTree, PropCandy, PropIce, PropRing, PropObelisk,
    HandPalm, HandFinger, Mask, Cone, WhaleHead, WhaleBody, WhaleTail, PendArm, PendBob, MirrorBall, SpeakerFace, SpeakerLeg, Machine, Reel, HarpFrame,
    ChoirHead, Void,
    Stylus, ToneArm,
    ShipCore, ShipBladeR, ShipBladeL, ShipClawR, ShipClawL,
    Dancer,
    Crackle,
    Count
};
constexpr int kModels = int(Mdl::Count);

struct ModelInfo {
    u32 firstIndex = 0, indices = 0;
    i32 baseVertex = 0;
    u32 vertices = 0;
    float radius = 1;  // of the bounding sphere round the origin
};
struct ModelPack {
    ModelInfo info[kModels];
    std::vector<MeshVertex> verts;
    std::vector<u16> idx;
};
bool readModels(const u8* data, size_t n, ModelPack& out);
bool writeModels(const char* path, const ModelPack& p);
void sculptAll(ModelPack& out, const char* only, const ModelPack* old = nullptr);  // the tool's; not linked into the game (`old`: only the named ones are made again)

}  // namespace rv
