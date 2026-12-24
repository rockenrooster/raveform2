#include "gpu/gpu.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "gpu/mesh_vertex.h"

struct ShaderBlob {
    const char* name;
    const unsigned char *data, *end;
};
#include "shader_table.inc"

namespace rv::gpu {

namespace {

#define VK(call)                                                             \
    do {                                                                     \
        const VkResult r_ = (call);                                          \
        if (r_ != VK_SUCCESS) fatal("vulkan: %s failed (%d)", #call, int(r_)); \
    } while (0)

constexpr VkDeviceSize kRing = 20u << 20;     // a frame's uniforms and records
constexpr VkDeviceSize kRecords = 8u << 20;   // what one draw may see of them
constexpr VkDeviceSize kUniforms = 16u << 10;

struct FrameCtx {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cb = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    Buffer ring;
    VkDeviceSize used = 0;
    VkQueryPool queries = VK_NULL_HANDLE;
    const char* names[64] = {};
    int marks = 0;
    bool submitted = false;
};

Init g_init;
Caps g_caps;
VkInstance g_inst = VK_NULL_HANDLE;
VkDebugUtilsMessengerEXT g_messenger = VK_NULL_HANDLE;
VkPhysicalDevice g_phys = VK_NULL_HANDLE;
VkPhysicalDeviceMemoryProperties g_memProps{};
VkDevice g_dev = VK_NULL_HANDLE;
VkQueue g_queue = VK_NULL_HANDLE;
u32 g_family = 0;
VkPipelineCache g_cache = VK_NULL_HANDLE;
VkDescriptorSetLayout g_setLayout = VK_NULL_HANDLE;
VkPipelineLayout g_layout = VK_NULL_HANDLE;
VkDescriptorPool g_pool = VK_NULL_HANDLE;
VkSampler g_samplers[int(Samp::Count)] = {};
std::unordered_map<u64, VkDescriptorSet>* g_sets = nullptr;
int g_validationErrors = 0;
u32 g_nextId = 1;

FrameCtx g_frames[kFrames];
int g_frame = 0;
u32 g_uniformOff = 0;
bool g_inFrame = false;
VkCommandPool g_onePool = VK_NULL_HANDLE;

// The swapchain (or, headless, one image).
VkSurfaceKHR g_surface = VK_NULL_HANDLE;
VkSwapchainKHR g_swap = VK_NULL_HANDLE;
VkFormat g_swapFormat = VK_FORMAT_R8G8B8A8_UNORM;
VkColorSpaceKHR g_swapSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
VkSurfaceTransformFlagBitsKHR g_transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
VkExtent2D g_swapExtent{};
bool g_timed = false;          // the driver tells when a picture reached the glass
u32 g_shown = 0;               // its number
double g_madeAt[64] = {}, g_pictureOf = 0;
#if defined(RV_DEV)
double g_tag = 0, g_tagAt[64] = {};
std::vector<OnGlass> g_glass;
#endif
float g_display = 0;
std::vector<VkImageView>* g_swapViews = nullptr;
std::vector<Fb>* g_swapFbs = nullptr;
std::vector<VkSemaphore>* g_rendered = nullptr;
u32 g_imageIndex = 0;
u32 g_w = 0, g_h = 0;
bool g_resized = false, g_swapStale = false;
Pass g_present;
Image g_headless;
Fb g_headlessFb;
Buffer g_captureBuf;
bool g_captureWanted = false;
int g_captureFrame = -1;

Timing g_timings[64];
int g_timingCount = 0;

VKAPI_ATTR VkBool32 VKAPI_CALL onMessage(VkDebugUtilsMessageSeverityFlagBitsEXT sev, VkDebugUtilsMessageTypeFlagsEXT,
                                         const VkDebugUtilsMessengerCallbackDataEXT* d, void*) {
    if (sev >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        // The loader's own remarks about stale layers on this PC are not ours.
        if (d->pMessageIdName && !std::strcmp(d->pMessageIdName, "Loader Message")) return VK_FALSE;
        if (++g_validationErrors <= 24) RV_ERR("validation: %s", d->pMessage);
    }
    return VK_FALSE;
}

u32 memoryType(u32 bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags prefer = 0) {
    for (int pass = 0; pass < 2; ++pass)
        for (u32 i = 0; i < g_memProps.memoryTypeCount; ++i) {
            const VkMemoryPropertyFlags f = g_memProps.memoryTypes[i].propertyFlags;
            const VkMemoryPropertyFlags need = pass == 0 ? want | prefer : want;
            if ((bits >> i & 1) && (f & need) == need) return i;
        }
    return ~0u;
}

VkDeviceMemory allocate(const VkMemoryRequirements& r, VkMemoryPropertyFlags want, VkMemoryPropertyFlags prefer, u32* type = nullptr) {
    VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    a.allocationSize = r.size;
    a.memoryTypeIndex = memoryType(r.memoryTypeBits, want, prefer);
    if (a.memoryTypeIndex == ~0u) fatal("vulkan: no memory type for flags 0x%x", want);
    if (type) *type = a.memoryTypeIndex;
    VkDeviceMemory m = VK_NULL_HANDLE;
    VK(vkAllocateMemory(g_dev, &a, nullptr, &m));
    return m;
}

VkCommandBuffer beginOnce() {
    VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    a.commandPool = g_onePool;
    a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    a.commandBufferCount = 1;
    VkCommandBuffer cb;
    VK(vkAllocateCommandBuffers(g_dev, &a, &cb));
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK(vkBeginCommandBuffer(cb, &b));
    return cb;
}
void endOnce(VkCommandBuffer cb) {
    VK(vkEndCommandBuffer(cb));
    VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    s.commandBufferCount = 1;
    s.pCommandBuffers = &cb;
    VK(vkQueueSubmit(g_queue, 1, &s, VK_NULL_HANDLE));
    VK(vkQueueWaitIdle(g_queue));
    vkFreeCommandBuffers(g_dev, g_onePool, 1, &cb);
}

void imageBarrier(VkCommandBuffer cb, VkImage img, VkImageAspectFlags aspect, u32 mip0, u32 mips, VkImageLayout from, VkImageLayout to,
                  VkPipelineStageFlags ss, VkAccessFlags sa, VkPipelineStageFlags ds, VkAccessFlags da) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask = sa;
    b.dstAccessMask = da;
    b.oldLayout = from;
    b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img;
    b.subresourceRange = {aspect, mip0, mips, 0, 1};
    vkCmdPipelineBarrier(cb, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &b);
}

char g_shaderDir[260] = "";
const ShaderBlob* findShader(const char* name) {
    for (const ShaderBlob& s : kShaders)
        if (!std::strcmp(s.name, name)) return &s;
    return nullptr;
}
VkShaderModule makeModule(const char* name) {
    const ShaderBlob* s = findShader(name);
    if (!s) fatal("shader %s is not embedded", name);
    size_t n = size_t(s->end - s->data);
    std::vector<u32> words(n / 4);
    std::memcpy(words.data(), s->data, n);
    if (g_shaderDir[0]) {
        char path[400];
        std::snprintf(path, sizeof path, "%s/%s.spv", g_shaderDir, name);
        if (FILE* f = std::fopen(path, "rb")) {
            std::vector<u32> other(1 << 16);
            const size_t k = std::fread(other.data(), 4, other.size(), f);
            std::fclose(f);
            if (k > 5 && other[0] == 0x07230203u) other.resize(k), words = other, n = k * 4, RV_LOG("vulkan: %s from %s", name, g_shaderDir);
        }
    }
    VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    c.codeSize = n;
    c.pCode = words.data();
    VkShaderModule m;
    VK(vkCreateShaderModule(g_dev, &c, nullptr, &m));
    return m;
}

void createInstance(const Init& d) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "RAVEFORM 2";
    app.pEngineName = "LACQUER";
    app.apiVersion = VK_API_VERSION_1_1;
    std::vector<const char*> ext, layers;
    if (d.window) {
        u32 n = 0;
        const char* const* names = SDL_Vulkan_GetInstanceExtensions(&n);
        for (u32 i = 0; i < n; ++i) ext.push_back(names[i]);
    }
    bool debug = false;
    if (d.validation) {
        u32 n = 0;
        vkEnumerateInstanceLayerProperties(&n, nullptr);
        std::vector<VkLayerProperties> have(n);
        vkEnumerateInstanceLayerProperties(&n, have.data());
        for (const auto& l : have)
            if (!std::strcmp(l.layerName, "VK_LAYER_KHRONOS_validation")) debug = true;
        if (debug) {
            layers.push_back("VK_LAYER_KHRONOS_validation");
            ext.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        } else {
            RV_WARN("vulkan: the validation layer is not installed");
        }
    }
    VkValidationFeatureEnableEXT feats[] = {VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
    VkValidationFeaturesEXT vf{VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT};
    vf.enabledValidationFeatureCount = 1;
    vf.pEnabledValidationFeatures = feats;
    VkInstanceCreateInfo c{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    if (debug) c.pNext = &vf;
    c.pApplicationInfo = &app;
    c.enabledExtensionCount = u32(ext.size());
    c.ppEnabledExtensionNames = ext.data();
    c.enabledLayerCount = u32(layers.size());
    c.ppEnabledLayerNames = layers.data();
    VK(vkCreateInstance(&c, nullptr, &g_inst));
    volkLoadInstance(g_inst);
    if (debug) {
        VkDebugUtilsMessengerCreateInfoEXT m{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        m.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        m.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        m.pfnUserCallback = onMessage;
        vkCreateDebugUtilsMessengerEXT(g_inst, &m, nullptr, &g_messenger);
    }
}

void createDevice(const Init& d) {
    u32 n = 0;
    vkEnumeratePhysicalDevices(g_inst, &n, nullptr);
    if (!n) fatal("vulkan: no device");
    std::vector<VkPhysicalDevice> devs(n);
    vkEnumeratePhysicalDevices(g_inst, &n, devs.data());
    int best = -1;
    for (VkPhysicalDevice p : devs) {
        VkPhysicalDeviceProperties pr;
        vkGetPhysicalDeviceProperties(p, &pr);
        const int score = pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : (pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1);
        if (score > best) best = score, g_phys = p;
    }
    VkPhysicalDeviceProperties pr;
    vkGetPhysicalDeviceProperties(g_phys, &pr);
    vkGetPhysicalDeviceMemoryProperties(g_phys, &g_memProps);
    std::snprintf(g_caps.name, sizeof g_caps.name, "%s", pr.deviceName);
    g_caps.api = pr.apiVersion;
    g_caps.vendor = pr.vendorID;
    g_caps.timestampNs = pr.limits.timestampPeriod;
    g_caps.msaa = pr.limits.framebufferColorSampleCounts & pr.limits.framebufferDepthSampleCounts;
#if defined(__ANDROID__)
    g_caps.mobile = true;
#endif
    for (u32 i = 0; i < g_memProps.memoryTypeCount; ++i)
        if (g_memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) g_caps.lazyMemory = true;
    RV_LOG("vulkan: %s, API %u.%u.%u, lazy memory %s", pr.deviceName, VK_API_VERSION_MAJOR(pr.apiVersion), VK_API_VERSION_MINOR(pr.apiVersion),
           VK_API_VERSION_PATCH(pr.apiVersion), g_caps.lazyMemory ? "yes" : "no");

    vkGetPhysicalDeviceQueueFamilyProperties(g_phys, &n, nullptr);
    std::vector<VkQueueFamilyProperties> fam(n);
    vkGetPhysicalDeviceQueueFamilyProperties(g_phys, &n, fam.data());
    bool found = false;
    for (u32 i = 0; i < n && !found; ++i)
        if ((fam[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) == (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT))
            g_family = i, found = true;
    if (!found) fatal("vulkan: no queue with graphics and compute");
    if (!fam[g_family].timestampValidBits) g_caps.timestampNs = 0;

    const float prio = 1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex = g_family;
    q.queueCount = 1;
    q.pQueuePriorities = &prio;
    VkPhysicalDeviceFeatures have, want{};
    vkGetPhysicalDeviceFeatures(g_phys, &have);
    want.shaderStorageImageExtendedFormats = have.shaderStorageImageExtendedFormats;
    want.samplerAnisotropy = have.samplerAnisotropy;
    want.fullDrawIndexUint32 = have.fullDrawIndexUint32;
    if (!have.shaderStorageImageExtendedFormats) RV_WARN("vulkan: no extended storage formats");
    const char* ext[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME};
    u32 count = 0;
    vkEnumerateDeviceExtensionProperties(g_phys, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> all(count);
    vkEnumerateDeviceExtensionProperties(g_phys, nullptr, &count, all.data());
    g_timed = false;
    for (const VkExtensionProperties& x : all) g_timed = g_timed || !std::strcmp(x.extensionName, ext[1]);
    VkDeviceCreateInfo c{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    c.queueCreateInfoCount = 1;
    c.pQueueCreateInfos = &q;
    c.enabledExtensionCount = d.window ? (g_timed ? 2 : 1) : 0;
    c.ppEnabledExtensionNames = ext;
    c.pEnabledFeatures = &want;
    VK(vkCreateDevice(g_phys, &c, nullptr, &g_dev));
    volkLoadDevice(g_dev);
    vkGetDeviceQueue(g_dev, g_family, 0, &g_queue);
}

void createLayouts() {
    VkDescriptorSetLayoutBinding b[2 + kTex + kImg + kBuf];
    int n = 0;
    auto add = [&](u32 slot, VkDescriptorType t, VkShaderStageFlags st) { b[n++] = {slot, t, 1, st, nullptr}; };
    const VkShaderStageFlags all = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;
    add(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, all);
    add(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, all);
    for (int i = 0; i < kTex; ++i) add(u32(2 + i), VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, all);
    for (int i = 0; i < kImg; ++i) add(u32(10 + i), VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_SHADER_STAGE_COMPUTE_BIT);
    for (int i = 0; i < kBuf; ++i) add(u32(14 + i), VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, all);
    VkDescriptorSetLayoutCreateInfo c{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    c.bindingCount = u32(n);
    c.pBindings = b;
    VK(vkCreateDescriptorSetLayout(g_dev, &c, nullptr, &g_setLayout));
    VkPushConstantRange pr{all, 0, 128};
    VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    l.setLayoutCount = 1;
    l.pSetLayouts = &g_setLayout;
    l.pushConstantRangeCount = 1;
    l.pPushConstantRanges = &pr;
    VK(vkCreatePipelineLayout(g_dev, &l, nullptr, &g_layout));

    constexpr u32 kSets = 512;
    VkDescriptorPoolSize ps[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, kSets},
                                 {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, kSets},
                                 {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, kSets * kTex},
                                 {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, kSets * kImg},
                                 {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, kSets * kBuf}};
    VkDescriptorPoolCreateInfo p{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    p.maxSets = kSets;
    p.poolSizeCount = countOf(ps);
    p.pPoolSizes = ps;
    VK(vkCreateDescriptorPool(g_dev, &p, nullptr, &g_pool));
    g_sets = new std::unordered_map<u64, VkDescriptorSet>();
    g_sets->reserve(1024);

    for (int i = 0; i < int(Samp::Count); ++i) {
        VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        const bool nearest = Samp(i) == Samp::Nearest;
        s.magFilter = s.minFilter = nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
        s.mipmapMode = nearest ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
        const VkSamplerAddressMode m = Samp(i) == Samp::Repeat   ? VK_SAMPLER_ADDRESS_MODE_REPEAT
                                       : Samp(i) == Samp::Mirror ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT
                                                                 : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        s.addressModeU = s.addressModeV = s.addressModeW = m;
        s.maxLod = VK_LOD_CLAMP_NONE;
        VK(vkCreateSampler(g_dev, &s, nullptr, &g_samplers[i]));
    }
}

void loadPipelineCache() {
    std::vector<u8> data;
    if (g_init.cachePath && g_init.cachePath[0])
        if (FILE* f = std::fopen(g_init.cachePath, "rb")) {
            std::fseek(f, 0, SEEK_END);
            const long n = std::ftell(f);
            std::fseek(f, 0, SEEK_SET);
            if (n > 32 && n < (32 << 20)) {
                data.resize(size_t(n));
                if (std::fread(data.data(), 1, data.size(), f) != data.size()) data.clear();
            }
            std::fclose(f);
        }
    VkPipelineCacheCreateInfo c{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    c.initialDataSize = data.size();
    c.pInitialData = data.data();
    if (vkCreatePipelineCache(g_dev, &c, nullptr, &g_cache) != VK_SUCCESS) {  // another driver's: start again
        c.initialDataSize = 0;
        VK(vkCreatePipelineCache(g_dev, &c, nullptr, &g_cache));
    }
    RV_LOG("vulkan: pipeline cache %zu KB", data.size() >> 10);
}

void destroySwapViews() {
    if (!g_swapFbs) return;
    for (Fb& f : *g_swapFbs) destroy(f);
    for (VkImageView v : *g_swapViews) vkDestroyImageView(g_dev, v, nullptr);
    for (VkSemaphore s : *g_rendered) vkDestroySemaphore(g_dev, s, nullptr);
    g_swapFbs->clear();
    g_swapViews->clear();
    g_rendered->clear();
}

void setLogicalSize(u32 w, u32 h) {
    if (w != g_w || h != g_h) {
        g_w = w;
        g_h = h;
        g_resized = true;
    }
}

bool createSwapchain() {
    if (!g_surface && !SDL_Vulkan_CreateSurface(g_init.window, g_inst, nullptr, &g_surface)) {
        RV_WARN("surface: %s", SDL_GetError());
        g_surface = VK_NULL_HANDLE;
        return false;
    }
    VkSurfaceCapabilitiesKHR cap;
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_phys, g_surface, &cap) != VK_SUCCESS) return false;
    VkExtent2D ext = cap.currentExtent;
    if (ext.width == ~0u) {
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(g_init.window, &w, &h);
        ext = {u32(w), u32(h)};
    }
    if (ext.width == 0 || ext.height == 0) return false;
    g_transform = cap.currentTransform;
    const bool turned = g_transform & (VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR | VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR);
    if (!g_caps.mobile) g_transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    setLogicalSize(ext.width, ext.height);
    if (turned && g_caps.mobile) std::swap(ext.width, ext.height);

    u32 n = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(g_phys, g_surface, &n, nullptr);
    std::vector<VkSurfaceFormatKHR> fmts(n);
    vkGetPhysicalDeviceSurfaceFormatsKHR(g_phys, g_surface, &n, fmts.data());
    VkSurfaceFormatKHR pick = fmts[0];
    int bestScore = -1;
    for (const auto& f : fmts) {
        int s = -1;
        if (f.format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) s = g_init.wide ? 5 : 1;
        if (f.format == VK_FORMAT_R8G8B8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) s = 4;
        if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) s = 3;
        if (s > bestScore) bestScore = s, pick = f;
    }
    const bool newFormat = pick.format != g_swapFormat;
    g_swapFormat = pick.format;
    g_swapSpace = pick.colorSpace;
    u32 count = maxv(cap.minImageCount, 3u);
    if (cap.maxImageCount) count = minv(count, cap.maxImageCount);
    VkSwapchainCreateInfoKHR c{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    c.surface = g_surface;
    c.minImageCount = count;
    c.imageFormat = g_swapFormat;
    c.imageColorSpace = g_swapSpace;
    c.imageExtent = ext;
    c.imageArrayLayers = 1;
    c.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    c.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    c.preTransform = g_transform;
    c.compositeAlpha = (cap.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                                                                                         : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    c.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    c.clipped = VK_TRUE;
    c.oldSwapchain = g_swap;
    VkSwapchainKHR old = g_swap;
    VkSwapchainKHR made = VK_NULL_HANDLE;
    if (vkCreateSwapchainKHR(g_dev, &c, nullptr, &made) != VK_SUCCESS) {
        RV_WARN("swapchain: not created");
        return false;
    }
    destroySwapViews();
    if (old) vkDestroySwapchainKHR(g_dev, old, nullptr);
    g_swap = made;
    g_swapExtent = ext;
    if (!g_present.rp || newFormat) {
        if (g_present.rp) RV_WARN("swapchain: the format changed; the present pass is rebuilt");
        PassDesc p;
        p.color = g_swapFormat;
        p.clear = false;
        p.final = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        g_present = makePass(p);
    }
    vkGetSwapchainImagesKHR(g_dev, g_swap, &n, nullptr);
    std::vector<VkImage> imgs(n);
    vkGetSwapchainImagesKHR(g_dev, g_swap, &n, imgs.data());
    for (VkImage im : imgs) {
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = im;
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        v.format = g_swapFormat;
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageView view;
        VK(vkCreateImageView(g_dev, &v, nullptr, &view));
        g_swapViews->push_back(view);
        g_swapFbs->push_back(makeFb(g_present, &view, 1, ext.width, ext.height));
        VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore sem;
        VK(vkCreateSemaphore(g_dev, &s, nullptr, &sem));
        g_rendered->push_back(sem);
    }
    g_swapStale = false;
    RV_LOG("swapchain: %ux%u, %u images, format %d, transform 0x%x (the player sees %ux%u)", ext.width, ext.height, n, int(g_swapFormat),
           int(g_transform), g_w, g_h);
    return true;
}

void readTimings(FrameCtx& f) {
    if (!f.submitted || f.marks < 2 || g_caps.timestampNs <= 0) return;
    u64 t[64];
    if (vkGetQueryPoolResults(g_dev, f.queries, 0, u32(f.marks), sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) return;
    g_timingCount = 0;
    for (int i = 1; i < f.marks; ++i) {
        const double ms = t[i] > t[i - 1] ? double(t[i] - t[i - 1]) * double(g_caps.timestampNs) * 1e-6 : 0;
        g_timings[g_timingCount++] = {f.names[i], float(ms)};
    }
}

}  // namespace

const Caps& caps() { return g_caps; }
int validationErrors() { return g_validationErrors; }

VkFormat pickFormat(std::initializer_list<VkFormat> wanted, VkFormatFeatureFlags need) {
    for (VkFormat f : wanted) {
        VkFormatProperties p;
        vkGetPhysicalDeviceFormatProperties(g_phys, f, &p);
        if ((p.optimalTilingFeatures & need) == need) return f;
    }
    return VK_FORMAT_UNDEFINED;
}

bool init(const Init& d) {
    g_init = d;
    std::snprintf(g_shaderDir, sizeof g_shaderDir, "%s", d.shaders);
    if (volkInitialize() != VK_SUCCESS) {
        RV_ERR("vulkan: no loader");
        return false;
    }
    createInstance(d);
    createDevice(d);
    loadPipelineCache();
    createLayouts();
    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pc.queueFamilyIndex = g_family;
    pc.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    VK(vkCreateCommandPool(g_dev, &pc, nullptr, &g_onePool));
    for (FrameCtx& f : g_frames) {
        VK(vkCreateCommandPool(g_dev, &pc, nullptr, &f.pool));
        VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        a.commandPool = f.pool;
        a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        a.commandBufferCount = 1;
        VK(vkAllocateCommandBuffers(g_dev, &a, &f.cb));
        VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fc.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VK(vkCreateFence(g_dev, &fc, nullptr, &f.fence));
        VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK(vkCreateSemaphore(g_dev, &s, nullptr, &f.acquired));
        VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        q.queryType = VK_QUERY_TYPE_TIMESTAMP;
        q.queryCount = 64;
        VK(vkCreateQueryPool(g_dev, &q, nullptr, &f.queries));
        f.ring = makeBuffer(kRing + kRecords, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true);
    }
    g_swapViews = new std::vector<VkImageView>();
    g_swapFbs = new std::vector<Fb>();
    g_rendered = new std::vector<VkSemaphore>();
    if (d.window) return createSwapchain();
    g_headless = makeImage(u32(d.width), u32(d.height), VK_FORMAT_R8G8B8A8_UNORM, kColor | kReadback);
    PassDesc p;
    p.color = VK_FORMAT_R8G8B8A8_UNORM;
    p.clear = false;
    p.final = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    g_present = makePass(p);
    g_headlessFb = makeFb(g_present, &g_headless.view, 1, u32(d.width), u32(d.height));
    g_swapExtent = {u32(d.width), u32(d.height)};
    setLogicalSize(u32(d.width), u32(d.height));
    return true;
}

void shutdown() {
    if (!g_dev) return;
    vkDeviceWaitIdle(g_dev);
    savePipelineCache();
    destroySwapViews();
    if (g_swap) vkDestroySwapchainKHR(g_dev, g_swap, nullptr);
    if (g_surface) vkDestroySurfaceKHR(g_inst, g_surface, nullptr);
    destroy(g_headlessFb);
    destroy(g_headless);
    destroy(g_captureBuf);
    destroy(g_present);
    for (FrameCtx& f : g_frames) {
        destroy(f.ring);
        vkDestroyQueryPool(g_dev, f.queries, nullptr);
        vkDestroySemaphore(g_dev, f.acquired, nullptr);
        vkDestroyFence(g_dev, f.fence, nullptr);
        vkDestroyCommandPool(g_dev, f.pool, nullptr);
    }
    vkDestroyCommandPool(g_dev, g_onePool, nullptr);
    for (VkSampler s : g_samplers) vkDestroySampler(g_dev, s, nullptr);
    vkDestroyDescriptorPool(g_dev, g_pool, nullptr);
    vkDestroyPipelineLayout(g_dev, g_layout, nullptr);
    vkDestroyDescriptorSetLayout(g_dev, g_setLayout, nullptr);
    vkDestroyPipelineCache(g_dev, g_cache, nullptr);
    vkDestroyDevice(g_dev, nullptr);
    if (g_messenger) vkDestroyDebugUtilsMessengerEXT(g_inst, g_messenger, nullptr);
    vkDestroyInstance(g_inst, nullptr);
    g_dev = VK_NULL_HANDLE;
}

void savePipelineCache() {
    if (!g_init.cachePath || !g_init.cachePath[0] || !g_cache) return;
    size_t n = 0;
    if (vkGetPipelineCacheData(g_dev, g_cache, &n, nullptr) != VK_SUCCESS || !n) return;
    std::vector<u8> d(n);
    if (vkGetPipelineCacheData(g_dev, g_cache, &n, d.data()) != VK_SUCCESS) return;
    if (FILE* f = std::fopen(g_init.cachePath, "wb")) {
        std::fwrite(d.data(), 1, n, f);
        std::fclose(f);
    }
}

Buffer makeBuffer(VkDeviceSize size, VkBufferUsageFlags use, bool host, const void* data) {
    Buffer b;
    b.size = size;
    VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    c.size = size;
    c.usage = use | (host ? 0 : VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    VK(vkCreateBuffer(g_dev, &c, nullptr, &b.h));
    VkMemoryRequirements r;
    vkGetBufferMemoryRequirements(g_dev, b.h, &r);
    // What the CPU writes lies best on the card; what it only reads back (pictures) must be cached: the other way round takes 0.3 s.
    const bool back = use == VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (host) b.mem = allocate(r, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, back ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    else b.mem = allocate(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    VK(vkBindBufferMemory(g_dev, b.h, b.mem, 0));
    if (host) {
        VK(vkMapMemory(g_dev, b.mem, 0, VK_WHOLE_SIZE, 0, reinterpret_cast<void**>(&b.map)));
        if (data) std::memcpy(b.map, data, size);
        else std::memset(b.map, 0, size);
    } else {
        VkCommandBuffer cb = beginOnce();
        Buffer st;
        if (data) {
            st = makeBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, data);
            VkBufferCopy k{0, 0, size};
            vkCmdCopyBuffer(cb, st.h, b.h, 1, &k);
        } else {
            vkCmdFillBuffer(cb, b.h, 0, VK_WHOLE_SIZE, 0);
        }
        endOnce(cb);
        if (st.h) destroy(st);
    }
    return b;
}

void destroy(Buffer& b) {
    if (b.map) vkUnmapMemory(g_dev, b.mem);
    if (b.h) vkDestroyBuffer(g_dev, b.h, nullptr);
    if (b.mem) vkFreeMemory(g_dev, b.mem, nullptr);
    b = Buffer{};
}

Image makeImage(u32 w, u32 h, VkFormat fmt, u32 use, u32 mips, VkSampleCountFlagBits samples) {
    Image i;
    i.fmt = fmt;
    i.w = w;
    i.hgt = h;
    i.mips = mips;
    i.id = g_nextId++;
    const VkImageAspectFlags aspect = (use & kDepth) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    VkImageCreateInfo c{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    c.imageType = VK_IMAGE_TYPE_2D;
    c.format = fmt;
    c.extent = {w, h, 1};
    c.mipLevels = mips;
    c.arrayLayers = 1;
    c.samples = samples;
    c.tiling = VK_IMAGE_TILING_OPTIMAL;
    if (use & kSampled) c.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (use & kStorage) c.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    if (use & kColor) c.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (use & kDepth) c.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if (use & kTransient) c.usage |= VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    if (use & kUpload) c.usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (use & kReadback) c.usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if ((use & kStorage) && !(use & kTransient)) c.usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;  // cleared at birth
    VK(vkCreateImage(g_dev, &c, nullptr, &i.h));
    VkMemoryRequirements r;
    vkGetImageMemoryRequirements(g_dev, i.h, &r);
    i.mem = allocate(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, (use & kTransient) && g_caps.lazyMemory ? VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT : 0);
    VK(vkBindImageMemory(g_dev, i.h, i.mem, 0));
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = i.h;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.format = fmt;
    v.subresourceRange = {aspect, 0, mips, 0, 1};
    VK(vkCreateImageView(g_dev, &v, nullptr, &i.view));
    if (mips > 1)
        for (u32 m = 0; m < mips && m < 12; ++m) {
            v.subresourceRange = {aspect, m, 1, 0, 1};
            VK(vkCreateImageView(g_dev, &v, nullptr, &i.mip[m]));
        }
    if (use & kStorage) {  // storage images live in the general layout, cleared to zero
        i.read = VK_IMAGE_LAYOUT_GENERAL;
        VkCommandBuffer cb = beginOnce();
        imageBarrier(cb, i.h, aspect, 0, mips, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
                     VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkClearColorValue zero{};
        VkImageSubresourceRange range{aspect, 0, mips, 0, 1};
        vkCmdClearColorImage(cb, i.h, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &range);
        endOnce(cb);
    }
    return i;
}

void uploadImage(Image& img, const void* pixels, size_t bytes) {
    Buffer st = makeBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, pixels);
    VkCommandBuffer cb = beginOnce();
    const VkImageAspectFlags c = VK_IMAGE_ASPECT_COLOR_BIT;
    imageBarrier(cb, img.h, c, 0, img.mips, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
                 VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    VkBufferImageCopy k{};
    k.imageSubresource = {c, 0, 0, 1};
    k.imageExtent = {img.w, img.hgt, 1};
    vkCmdCopyBufferToImage(cb, st.h, img.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &k);
    i32 w = i32(img.w), h = i32(img.hgt);
    for (u32 m = 1; m < img.mips; ++m) {
        imageBarrier(cb, img.h, c, m - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT,
                     VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        const i32 nw = maxv(1, w / 2), nh = maxv(1, h / 2);
        VkImageBlit b{};
        b.srcSubresource = {c, m - 1, 0, 1};
        b.srcOffsets[1] = {w, h, 1};
        b.dstSubresource = {c, m, 0, 1};
        b.dstOffsets[1] = {nw, nh, 1};
        vkCmdBlitImage(cb, img.h, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, img.h, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b, VK_FILTER_LINEAR);
        w = nw, h = nh;
    }
    if (img.mips > 1)
        imageBarrier(cb, img.h, c, 0, img.mips - 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, img.read, VK_PIPELINE_STAGE_TRANSFER_BIT,
                     VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_SHADER_READ_BIT);
    imageBarrier(cb, img.h, c, img.mips - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, img.read, VK_PIPELINE_STAGE_TRANSFER_BIT,
                 VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_SHADER_READ_BIT);
    endOnce(cb);
    destroy(st);
}

void destroy(Image& i) {
    for (VkImageView& v : i.mip)
        if (v) vkDestroyImageView(g_dev, v, nullptr);
    if (i.view) vkDestroyImageView(g_dev, i.view, nullptr);
    if (i.h) vkDestroyImage(g_dev, i.h, nullptr);
    if (i.mem) vkFreeMemory(g_dev, i.mem, nullptr);
    i = Image{};
    if (g_sets && g_dev && !g_sets->empty()) {  // sets may name the image: all of them go (only outside a frame)
        vkResetDescriptorPool(g_dev, g_pool, 0);
        g_sets->clear();
    }
}
void destroy(Fb& f) {
    if (f.h) vkDestroyFramebuffer(g_dev, f.h, nullptr);
    f = Fb{};
}
void destroy(Pipe& p) {
    if (p.h) vkDestroyPipeline(g_dev, p.h, nullptr);
    p = Pipe{};
}
void destroy(Pass& p) {
    if (p.rp) vkDestroyRenderPass(g_dev, p.rp, nullptr);
    p = Pass{};
}

Pass makePass(const PassDesc& d) {
    Pass out;
    out.samples = d.samples;
    out.colors = d.color != VK_FORMAT_UNDEFINED ? 1 : 0;
    out.depth = d.depth != VK_FORMAT_UNDEFINED;
    const bool ms = d.samples != VK_SAMPLE_COUNT_1_BIT;
    VkAttachmentDescription at[3]{};
    u32 n = 0;
    VkAttachmentReference color{VK_ATTACHMENT_UNUSED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, resolve = color,
                          depth{VK_ATTACHMENT_UNUSED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    if (out.colors) {
        VkAttachmentDescription& a = at[n];
        a.format = d.color;
        a.samples = d.samples;
        a.loadOp = d.clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : (d.load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE);
        a.storeOp = ms ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
        a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a.initialLayout = d.load ? d.final : VK_IMAGE_LAYOUT_UNDEFINED;
        a.finalLayout = ms ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : d.final;
        color.attachment = n++;
        if (ms) {
            VkAttachmentDescription& r = at[n];
            r = a;
            r.samples = VK_SAMPLE_COUNT_1_BIT;
            r.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            r.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            r.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            r.finalLayout = d.final;
            resolve.attachment = n++;
        }
    }
    if (out.depth) {
        VkAttachmentDescription& a = at[n];
        a.format = d.depth;
        a.samples = d.samples;
        a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        a.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        a.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        depth.attachment = n++;
    }
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = u32(out.colors);
    sp.pColorAttachments = &color;
    if (ms) sp.pResolveAttachments = &resolve;
    if (out.depth) sp.pDepthStencilAttachment = &depth;
    VkSubpassDependency dep[2]{};
    dep[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dep[0].dstSubpass = 0;
    dep[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    dep[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    dep[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                           VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT;
    dep[1].srcSubpass = 0;
    dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dep[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT |
                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                           VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo c{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    c.attachmentCount = n;
    c.pAttachments = at;
    c.subpassCount = 1;
    c.pSubpasses = &sp;
    c.dependencyCount = 2;
    c.pDependencies = dep;
    VK(vkCreateRenderPass(g_dev, &c, nullptr, &out.rp));
    return out;
}

Fb makeFb(const Pass& p, const VkImageView* views, int n, u32 w, u32 h) {
    Fb f;
    f.w = w;
    f.hgt = h;
    VkFramebufferCreateInfo c{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    c.renderPass = p.rp;
    c.attachmentCount = u32(n);
    c.pAttachments = views;
    c.width = w;
    c.height = h;
    c.layers = 1;
    VK(vkCreateFramebuffer(g_dev, &c, nullptr, &f.h));
    return f;
}

Pipe makeGfx(const GfxDesc& d) {
    const u32 vals[4] = {d.spec[0], d.spec[1], d.spec[2], d.world};
    const VkSpecializationMapEntry ent[4] = {{0, 0, 4}, {1, 4, 4}, {2, 8, 4}, {3, 12, 4}};
    const VkSpecializationInfo si{4, ent, sizeof vals, vals};
    VkPipelineShaderStageCreateInfo st[2]{};
    st[0].sType = st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    st[0].module = makeModule(d.vs);
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    st[1].module = makeModule(d.fs);
    st[0].pName = st[1].pName = "main";
    st[0].pSpecializationInfo = st[1].pSpecializationInfo = &si;
    const VkVertexInputBindingDescription vb{0, sizeof(MeshVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription every[3] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(MeshVertex, p)},
                                                        {1, 0, VK_FORMAT_R8G8B8A8_SNORM, offsetof(MeshVertex, n)},
                                                        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(MeshVertex, mat)}};
    VkVertexInputAttributeDescription va[3];
    u32 vas = 0;
    for (u32 i = 0; i < 3; ++i)
        if (d.attrs & (1u << i)) va[vas++] = every[i];
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    if (d.mesh) {
        vi.vertexBindingDescriptionCount = 1;
        vi.pVertexBindingDescriptions = &vb;
        vi.vertexAttributeDescriptionCount = vas;
        vi.pVertexAttributeDescriptions = va;
    }
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = d.strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = d.cull == 0 ? VK_CULL_MODE_NONE : (d.cull == 1 ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_FRONT_BIT);
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = d.pass->samples;
    ms.alphaToCoverageEnable = d.a2c && d.pass->samples != VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = d.depthTest;
    ds.depthWriteEnable = d.depthWrite;
    ds.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    VkPipelineColorBlendAttachmentState ba{};
    ba.colorWriteMask = 15;
    ba.blendEnable = d.blend != Blend::None;
    ba.colorBlendOp = ba.alphaBlendOp = VK_BLEND_OP_ADD;
    ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    switch (d.blend) {
        case Blend::Alpha: ba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
        case Blend::Premul: ba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE, ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
        case Blend::Add: ba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE, ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE, ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE; break;
        case Blend::Mul: ba.srcColorBlendFactor = VK_BLEND_FACTOR_ZERO, ba.dstColorBlendFactor = VK_BLEND_FACTOR_SRC_COLOR; break;
        default: break;
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = u32(d.pass->colors);
    cb.pAttachments = &ba;
    const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dy.dynamicStateCount = 2;
    dy.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo c{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    c.stageCount = 2;
    c.pStages = st;
    c.pVertexInputState = &vi;
    c.pInputAssemblyState = &ia;
    c.pViewportState = &vp;
    c.pRasterizationState = &rs;
    c.pMultisampleState = &ms;
    c.pDepthStencilState = &ds;
    c.pColorBlendState = &cb;
    c.pDynamicState = &dy;
    c.layout = g_layout;
    c.renderPass = d.pass->rp;
    Pipe p;
    const VkResult r = vkCreateGraphicsPipelines(g_dev, g_cache, 1, &c, nullptr, &p.h);
    vkDestroyShaderModule(g_dev, st[0].module, nullptr);
    vkDestroyShaderModule(g_dev, st[1].module, nullptr);
    if (r != VK_SUCCESS) fatal("pipeline %s + %s failed (%d)", d.vs, d.fs, int(r));
    return p;
}

Pipe makeCompute(const char* cs, u32 spec0) {
    const VkSpecializationMapEntry ent{0, 0, 4};
    const VkSpecializationInfo si{1, &ent, 4, &spec0};
    VkComputePipelineCreateInfo c{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    c.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    c.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    c.stage.module = makeModule(cs);
    c.stage.pName = "main";
    c.stage.pSpecializationInfo = &si;
    c.layout = g_layout;
    Pipe p;
    p.compute = true;
    const VkResult r = vkCreateComputePipelines(g_dev, g_cache, 1, &c, nullptr, &p.h);
    vkDestroyShaderModule(g_dev, c.stage.module, nullptr);
    if (r != VK_SUCCESS) fatal("pipeline %s failed (%d)", cs, int(r));
    return p;
}

bool beginFrame() {
    FrameCtx& f = g_frames[g_frame];
    if (g_init.window && (!g_swap || g_swapStale)) {
        vkDeviceWaitIdle(g_dev);
        if (!createSwapchain()) return false;
    }
    VK(vkWaitForFences(g_dev, 1, &f.fence, VK_TRUE, ~0ull));
    readTimings(f);
    if (g_init.window) {
        VkResult r = vkAcquireNextImageKHR(g_dev, g_swap, ~0ull, f.acquired, VK_NULL_HANDLE, &g_imageIndex);
        if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR) {
            vkDeviceWaitIdle(g_dev);
            if (r == VK_ERROR_SURFACE_LOST_KHR) releaseSurface();
            if (!createSwapchain()) return false;
            r = vkAcquireNextImageKHR(g_dev, g_swap, ~0ull, f.acquired, VK_NULL_HANDLE, &g_imageIndex);
        }
        if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) return false;
    }
    VK(vkResetFences(g_dev, 1, &f.fence));
    VK(vkResetCommandPool(g_dev, f.pool, 0));
    VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK(vkBeginCommandBuffer(f.cb, &b));
    vkCmdResetQueryPool(f.cb, f.queries, 0, 64);
    f.used = 0;
    f.marks = 0;
    f.submitted = false;
    g_inFrame = true;
    g_uniformOff = 0;
    mark("begin");
    return true;
}

VkCommandBuffer cmd() { return g_frames[g_frame].cb; }

Slice ring(size_t bytes) {
    FrameCtx& f = g_frames[g_frame];
    const VkDeviceSize at = (f.used + 255) & ~VkDeviceSize(255);
    if (at + bytes > kRing) {
        static int warned = 0;
        if (warned++ < 4) RV_ERR("gpu: the frame's ring is full (%zu bytes asked)", bytes);
        return {f.ring.map, 0};
    }
    f.used = at + bytes;
    return {f.ring.map + at, u32(at)};
}

void setFrameUniforms(const void* data, size_t bytes) {
    const Slice s = ring(kUniforms);
    std::memcpy(s.p, data, bytes);
    g_uniformOff = s.off;
}

static void beginPassImpl(const Pass& p, const Fb& f, const VkClearColorValue* clear, u32 w = 0, u32 h = 0) {
    if (!w) w = f.w, h = f.hgt;
    VkClearValue cv[3]{};
    int n = 0;
    if (p.colors) {
        if (clear) cv[0].color = *clear;
        n = p.samples != VK_SAMPLE_COUNT_1_BIT ? 2 : 1;
    }
    if (p.depth) cv[n++].depthStencil = {0.0f, 0};
    VkRenderPassBeginInfo b{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    b.renderPass = p.rp;
    b.framebuffer = f.h;
    b.renderArea.extent = {w, h};
    b.clearValueCount = u32(n);
    b.pClearValues = cv;
    vkCmdBeginRenderPass(cmd(), &b, VK_SUBPASS_CONTENTS_INLINE);
    const VkViewport v{0, 0, float(w), float(h), 0, 1};
    const VkRect2D s{{0, 0}, {w, h}};
    vkCmdSetViewport(cmd(), 0, 1, &v);
    vkCmdSetScissor(cmd(), 0, 1, &s);
}
void beginPass(const Pass& p, const Fb& f, const VkClearColorValue* clear, u32 w, u32 h) { beginPassImpl(p, f, clear, w, h); }
void beginPresent() { beginPassImpl(g_present, g_init.window ? (*g_swapFbs)[g_imageIndex] : g_headlessFb, nullptr); }
const Pass& presentPass() { return g_present; }
void endPass() { vkCmdEndRenderPass(cmd()); }

static u64 mix(u64 h, u64 v) {
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h * 0xff51afd7ed558ccdull;
}

void bind(const Pipe& p, const Binds& b, u32 records, const void* push, u32 pushBytes) {
    const VkPipelineBindPoint point = p.compute ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    vkCmdBindPipeline(cmd(), point, p.h);
    u64 h = u64(g_frame) + 1;
    for (const Tex& t : b.tex) h = mix(h, t.img ? u64(t.img->id) << 8 | u64(t.samp) : 0);
    for (int i = 0; i < kImg; ++i) h = mix(h, b.img[i] ? u64(b.img[i]->id) << 8 | u64(b.imgMip[i] + 1) : 0);
    for (const Buffer* x : b.buf) h = mix(h, x ? u64(x->h) : 0);
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (auto it = g_sets->find(h); it != g_sets->end()) {
        set = it->second;
    } else {
        VkDescriptorSetAllocateInfo a{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        a.descriptorPool = g_pool;
        a.descriptorSetCount = 1;
        a.pSetLayouts = &g_setLayout;
        VK(vkAllocateDescriptorSets(g_dev, &a, &set));
        VkWriteDescriptorSet w[2 + kTex + kImg + kBuf];
        VkDescriptorImageInfo ii[kTex + kImg];
        VkDescriptorBufferInfo bi[2 + kBuf];
        int n = 0, ni = 0, nb = 0;
        auto add = [&](u32 slot, VkDescriptorType t) -> VkWriteDescriptorSet& {
            VkWriteDescriptorSet& x = w[n++];
            x = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            x.dstSet = set;
            x.dstBinding = slot;
            x.descriptorCount = 1;
            x.descriptorType = t;
            return x;
        };
        const Buffer& rb = g_frames[g_frame].ring;
        bi[nb] = {rb.h, 0, kUniforms};
        add(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC).pBufferInfo = &bi[nb++];
        bi[nb] = {rb.h, 0, kRecords};
        add(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC).pBufferInfo = &bi[nb++];
        for (int i = 0; i < kTex; ++i)
            if (b.tex[i].img) {
                ii[ni] = {g_samplers[int(b.tex[i].samp)], b.tex[i].img->view, b.tex[i].img->read};
                add(u32(2 + i), VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER).pImageInfo = &ii[ni++];
            }
        for (int i = 0; i < kImg; ++i)
            if (b.img[i]) {
                ii[ni] = {VK_NULL_HANDLE, b.imgMip[i] >= 0 ? b.img[i]->mip[b.imgMip[i]] : b.img[i]->view, VK_IMAGE_LAYOUT_GENERAL};
                add(u32(10 + i), VK_DESCRIPTOR_TYPE_STORAGE_IMAGE).pImageInfo = &ii[ni++];
            }
        for (int i = 0; i < kBuf; ++i)
            if (b.buf[i]) {
                bi[nb] = {b.buf[i]->h, 0, VK_WHOLE_SIZE};
                add(u32(14 + i), VK_DESCRIPTOR_TYPE_STORAGE_BUFFER).pBufferInfo = &bi[nb++];
            }
        vkUpdateDescriptorSets(g_dev, u32(n), w, 0, nullptr);
        g_sets->emplace(h, set);
    }
    const u32 dyn[2] = {g_uniformOff, records};
    vkCmdBindDescriptorSets(cmd(), point, g_layout, 0, 1, &set, 2, dyn);
    if (pushBytes)
        vkCmdPushConstants(cmd(), g_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, 0, pushBytes, push);
}

void dispatch(u32 x, u32 y, u32 z) { vkCmdDispatch(cmd(), x, y, z); }
void draw(u32 verts, u32 instances, u32 first) { vkCmdDraw(cmd(), verts, instances, first, 0); }
void bindMesh(const Buffer& vb, const Buffer& ib) {
    const VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(cmd(), 0, 1, &vb.h, &zero);
    vkCmdBindIndexBuffer(cmd(), ib.h, 0, VK_INDEX_TYPE_UINT16);
}
void drawIndexed(u32 count, u32 instances, u32 firstIndex, i32 baseVertex, u32 firstInstance) {
    vkCmdDrawIndexed(cmd(), count, instances, firstIndex, baseVertex, firstInstance);
}

void computeBarrier() {
    VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    b.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd(), VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &b, 0,
                         nullptr, 0, nullptr);
}
void fragmentToCompute() {
    VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    b.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT;
    b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd(), VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &b, 0, nullptr, 0, nullptr);
}

void mark(const char* name) {
    FrameCtx& f = g_frames[g_frame];
    if (f.marks >= 64 || g_caps.timestampNs <= 0) return;
    vkCmdWriteTimestamp(f.cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, f.queries, u32(f.marks));
    f.names[f.marks++] = name;
}

void wantCapture() { g_captureWanted = true; }

void endFrame(bool) {
    FrameCtx& f = g_frames[g_frame];
    if (g_captureWanted && !g_init.window) {
        const VkDeviceSize need = VkDeviceSize(g_headless.w) * g_headless.hgt * 4;
        if (g_captureBuf.size != need) {
            destroy(g_captureBuf);
            g_captureBuf = makeBuffer(need, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
        }
        VkBufferImageCopy k{};
        k.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        k.imageExtent = {g_headless.w, g_headless.hgt, 1};
        vkCmdCopyImageToBuffer(f.cb, g_headless.h, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_captureBuf.h, 1, &k);
        g_captureFrame = g_frame;
        g_captureWanted = false;
    }
    VK(vkEndCommandBuffer(f.cb));
    const VkPipelineStageFlags wait = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    s.commandBufferCount = 1;
    s.pCommandBuffers = &f.cb;
    if (g_init.window) {
        s.waitSemaphoreCount = 1;
        s.pWaitSemaphores = &f.acquired;
        s.pWaitDstStageMask = &wait;
        s.signalSemaphoreCount = 1;
        s.pSignalSemaphores = &(*g_rendered)[g_imageIndex];
    }
    VK(vkQueueSubmit(g_queue, 1, &s, f.fence));
    f.submitted = true;
    if (g_init.window) {
        VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        p.waitSemaphoreCount = 1;
        p.pWaitSemaphores = &(*g_rendered)[g_imageIndex];
        p.swapchainCount = 1;
        p.pSwapchains = &g_swap;
        p.pImageIndices = &g_imageIndex;
        VkPresentTimeGOOGLE when{++g_shown, 0};
        VkPresentTimesInfoGOOGLE times{VK_STRUCTURE_TYPE_PRESENT_TIMES_INFO_GOOGLE};
        times.swapchainCount = 1, times.pTimes = &when;
        g_madeAt[g_shown & 63] = g_pictureOf;
#if defined(RV_DEV)
        g_tagAt[g_shown & 63] = g_tag;
#endif
        if (g_timed) p.pNext = &times;
        const VkResult r = vkQueuePresentKHR(g_queue, &p);
        if (g_timed && r == VK_SUCCESS) {
            VkPastPresentationTimingGOOGLE past[8];
            u32 n = 8;
            const VkResult got = vkGetPastPresentationTimingGOOGLE(g_dev, g_swap, &n, past);
            for (u32 i = 0; (got == VK_SUCCESS || got == VK_INCOMPLETE) && i < n; ++i) {
                if (g_shown - past[i].presentID >= 60 || g_madeAt[past[i].presentID & 63] <= 0) continue;
                const float late = float(double(past[i].actualPresentTime) * 1e-9 - g_madeAt[past[i].presentID & 63]);
                if (late > 0.004f && late < 0.25f) g_display = g_display > 0 ? g_display + (late - g_display) * 0.04f : late;
#if defined(RV_DEV)
                if (g_glass.size() < 20000) g_glass.push_back({g_tagAt[past[i].presentID & 63], double(past[i].actualPresentTime) * 1e-9});
#endif
            }
        }
        if (r == VK_ERROR_OUT_OF_DATE_KHR) g_swapStale = true;
        else if (r == VK_SUBOPTIMAL_KHR) {  // Android says so whenever the transform differs from ours: only a real change counts
            VkSurfaceCapabilitiesKHR cap;
            if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_phys, g_surface, &cap) == VK_SUCCESS &&
                (cap.currentExtent.width != g_w || cap.currentExtent.height != g_h || (g_caps.mobile && cap.currentTransform != g_transform)))
                g_swapStale = true;
        } else if (r != VK_SUCCESS) {
            g_swapStale = true;
        }
    }
    g_inFrame = false;
    g_frame = (g_frame + 1) % kFrames;
}

void pictureOf(double when) { g_pictureOf = when; }
float displayDelay() { return g_display; }
#if defined(RV_DEV)
void tag(double v) { g_tag = v; }
const std::vector<OnGlass>& onGlass() { return g_glass; }
#endif

bool capture(u8* rgba) {
    if (g_captureFrame < 0) return false;
    VK(vkWaitForFences(g_dev, 1, &g_frames[g_captureFrame].fence, VK_TRUE, ~0ull));
    std::memcpy(rgba, g_captureBuf.map, size_t(g_captureBuf.size));
    g_captureFrame = -1;
    return true;
}

int timings(const Timing** out) {
    *out = g_timings;
    return g_timingCount;
}

u32 width() { return g_w; }
u32 height() { return g_h; }
void rotation(float m[4]) {
    m[0] = 1, m[1] = 0, m[2] = 0, m[3] = 1;  // x' = m0 x + m1 y, y' = m2 x + m3 y
    if (!g_init.window) return;
    if (g_transform & VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR) m[0] = 0, m[1] = -1, m[2] = 1, m[3] = 0;
    else if (g_transform & VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR) m[0] = -1, m[3] = -1;
    else if (g_transform & VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) m[0] = 0, m[1] = 1, m[2] = -1, m[3] = 0;
}
bool takeResized() {
    const bool r = g_resized;
    g_resized = false;
    return r;
}

void releaseSurface() {
    if (!g_dev || !g_init.window) return;
    vkDeviceWaitIdle(g_dev);
    destroySwapViews();
    if (g_swap) vkDestroySwapchainKHR(g_dev, g_swap, nullptr);
    if (g_surface) vkDestroySurfaceKHR(g_inst, g_surface, nullptr);
    g_swap = VK_NULL_HANDLE;
    g_surface = VK_NULL_HANDLE;
}

void waitIdle() {
    if (g_dev) vkDeviceWaitIdle(g_dev);
}

}  // namespace rv::gpu
