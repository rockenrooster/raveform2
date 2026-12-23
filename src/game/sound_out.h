#pragma once
// The way to the speaker. On Android its own AAudio stream, because AAudio tells when a frame is really heard and the picture
// has to land on that; SDL's stream elsewhere, or when AAudio will not open.
#include <atomic>

#include "core/base.h"

struct SDL_AudioStream;

namespace rv {

class SoundOut {
public:
    using Fill = void (*)(void* self, float* stereo, int frames);
    bool open(Fill f, void* self);
    void tick();           // the main thread, once a frame: a new output (headphones in or out) means opening again
    void hold(bool away);  // the app is not in front: nothing runs
    void close();
    int late() const { return late_; }  // buffers that came too late (heard as a gap)
    float latency() const { return latency_.load(std::memory_order_relaxed); }  // seconds from filling a buffer to hearing its first frame
    ~SoundOut() { close(); }

private:
    struct Native;
    bool openNative();
    void closeNative();
    bool openSdl();
    Fill fill_ = nullptr;
    void* self_ = nullptr;
    [[maybe_unused]] Native* n_ = nullptr;
    SDL_AudioStream* sdl_ = nullptr;
    bool held_ = false;
    [[maybe_unused]] int retry_ = 0;
    std::atomic<float> latency_{0.05f};
    int late_ = 0;
};

}  // namespace rv
