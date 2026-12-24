#pragma once
// LACQUER's Vulkan layer: one device, one queue, two frames in flight, one descriptor layout for every pipeline.
//
// The layout (set 0): binding 0 the Frame uniforms and binding 1 this draw's records (both slices of the frame's ring, picked
// by dynamic offsets), 2..9 sampled images, 10..13 storage images, 14..17 storage buffers; 128 bytes of push constants. A
// shader declares the ones it uses. Sets are cached by their contents, so a frame writes none once it has settled.

#include <volk.h>

#include <initializer_list>
#include <vector>

#include "core/base.h"

struct SDL_Window;

namespace rv::gpu {

constexpr int kFrames = 2;
constexpr int kTex = 8, kImg = 4, kBuf = 4;

struct Buffer {
    VkBuffer h = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkDeviceSize size = 0;
    u8* map = nullptr;
};

struct Image {
    VkImage h = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;  // every mip
    VkImageView mip[12] = {};           // one mip each
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    u32 w = 0, hgt = 0, mips = 1, layers = 1;
    VkImageLayout read = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;  // the layout it is sampled in
    u32 id = 0;                         // unique, for the descriptor cache
};

enum ImageUse : u32 { kSampled = 1, kStorage = 2, kColor = 4, kDepth = 8, kTransient = 16, kUpload = 32, kReadback = 64 };

enum class Samp : u8 { Clamp, Repeat, Nearest, Mirror, Count };

struct Pass {
    VkRenderPass rp = VK_NULL_HANDLE;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    int colors = 0;
    bool depth = false;
};
struct Fb {
    VkFramebuffer h = VK_NULL_HANDLE;
    u32 w = 0, hgt = 0;
};

enum class Blend : u8 { None, Alpha, Premul, Add, Mul };

struct Pipe {
    VkPipeline h = VK_NULL_HANDLE;
    bool compute = false;
};
struct GfxDesc {
    const char *vs = nullptr, *fs = nullptr;
    const Pass* pass = nullptr;
    Blend blend = Blend::None;
    bool depthTest = false, depthWrite = false;
    int cull = 0;            // 0 none, 1 back faces, 2 front faces (the mirrored pass)
    bool strip = false;      // triangle strip instead of a list
    bool mesh = false;       // MeshVertex input at binding 0
    u32 attrs = 7;           // which of its attributes the shader reads: 1 position, 2 normal, 4 material
    bool a2c = false;        // alpha to coverage (needs a multisampled pass)
    u32 spec[3] = {};        // specialization constants 0..2
    u32 world = 2;           // constant 3: which sides it draws (0 A, 1 B, 2 both)
};

struct Tex {
    const Image* img = nullptr;
    Samp samp = Samp::Clamp;
};
struct Binds {
    Tex tex[kTex] = {};
    const Image* img[kImg] = {};
    int imgMip[kImg] = {-1, -1, -1, -1};
    const Buffer* buf[kBuf] = {};
};

struct Slice {
    void* p = nullptr;
    u32 off = 0;
};

struct Init {
    SDL_Window* window = nullptr;  // null: no window and no swapchain, frames go to an image (pictures, tests)
    int width = 0, height = 0;     // without a window
    bool validation = false;
    const char* cachePath = "";    // the pipeline cache's file
    bool wide = false;             // ask for a 10-bit swapchain
    const char* shaders = "";      // tests: a folder of compiled shaders that replace the embedded ones
};

struct Caps {
    char name[256] = "";
    u32 api = 0, vendor = 0;
    float timestampNs = 0;
    VkSampleCountFlags msaa = 1;
    bool lazyMemory = false;
    bool mobile = false;
};

bool init(const Init& d);
void shutdown();
const Caps& caps();
int validationErrors();

// Resources. Everything is created at start-up, on a resize or on a change of tier; never in a frame.
Buffer makeBuffer(VkDeviceSize size, VkBufferUsageFlags use, bool host, const void* data = nullptr);
Image makeImage(u32 w, u32 h, VkFormat fmt, u32 use, u32 mips = 1, VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT);
void uploadImage(Image& img, const void* pixels, size_t bytes);  // mip 0; the others are made by blits
void destroy(Buffer& b);
void destroy(Image& i);
void destroy(Fb& f);
void destroy(Pipe& p);

struct PassDesc {
    VkFormat color = VK_FORMAT_UNDEFINED, depth = VK_FORMAT_UNDEFINED;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;  // above 1: resolves into a single-sampled image
    bool clear = true;        // else the contents are kept (`load`) or undefined
    bool load = false;
    VkImageLayout final = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
};
Pass makePass(const PassDesc& d);
Fb makeFb(const Pass& p, const VkImageView* views, int n, u32 w, u32 h);
void destroy(Pass& p);

Pipe makeGfx(const GfxDesc& d);
Pipe makeCompute(const char* cs, u32 spec0 = 0);
void savePipelineCache();

// A frame.
bool beginFrame();        // false: nothing to draw into now
VkCommandBuffer cmd();
Slice ring(size_t bytes);  // this frame's memory, for uniforms and records; valid until the frame ends
void setFrameUniforms(const void* data, size_t bytes);
void beginPass(const Pass& p, const Fb& f, const VkClearColorValue* clear = nullptr, u32 w = 0, u32 h = 0);  // w, h: only this corner of it
void beginPresent();      // the swapchain's pass (or the headless image's)
const Pass& presentPass();
void endPass();
void bind(const Pipe& p, const Binds& b, u32 records = 0, const void* push = nullptr, u32 pushBytes = 0);
void dispatch(u32 x, u32 y, u32 z = 1);
void draw(u32 verts, u32 instances = 1, u32 first = 0);
void bindMesh(const Buffer& vb, const Buffer& ib);
void drawIndexed(u32 count, u32 instances, u32 firstIndex, i32 baseVertex, u32 firstInstance = 0);
void computeBarrier();    // everything written by compute so far is visible to compute, vertex and fragment shaders
void fragmentToCompute(); // images written by passes are visible to compute
void mark(const char* name);  // a timestamp: the GPU time since the last mark belongs to `name`
void endFrame(bool vsync = true);
void pictureOf(double when);  // the picture about to be made shows the game as it was at this time (nowSeconds)
float displayDelay();         // seconds from there to the glass, measured where the driver tells (VK_GOOGLE_display_timing), else 0
#if defined(RV_DEV)
void tag(double v);           // a number that belongs to the picture just made
struct OnGlass { double v, at; };
const std::vector<OnGlass>& onGlass();  // the numbers of the pictures shown, and when each was (seconds)
#endif

// The picture just presented (headless, or `wantCapture` before the frame): RGBA8, top row first.
void wantCapture();
bool capture(u8* rgba);   // after endFrame of the frame wanted

struct Timing {
    const char* name;
    float ms;
};
int timings(const Timing** out);  // of the last finished frame

u32 width();              // the picture's logical size (as the player holds it)
u32 height();
void rotation(float m[4]);  // the display's pre-rotation as a 2x2 matrix on clip space
bool takeResized();       // true once after the size changed
void releaseSurface();    // the app goes to the background: the surface may not be touched after this returns
void waitIdle();
VkFormat pickFormat(std::initializer_list<VkFormat> wanted, VkFormatFeatureFlags need);

}  // namespace rv::gpu
