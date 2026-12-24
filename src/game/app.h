#pragma once
#include <cstdio>
// The app: window, clock, input, sound device, life cycle, pictures, measurements.
#include <SDL3/SDL.h>

#include <vector>

#include "game/content.h"
#include "game/render.h"
#include "game/sound_out.h"

namespace rv {

class App {
public:
    int run(int argc, char** argv);

private:
    bool start();
    void frame();
    void finish();
    void geometry();
    void event(const SDL_Event& e);
    static bool SDLCALL watch(void* self, SDL_Event* e);
    static void fill(void* self, float* stereo, int frames);
    void breathe(double now, float interval);
    void guard(bool up);
    Tier how(int level) const;      // a tier as this machine can have it
    void picture();
    void film();
    void measure(double t0, double cpu0, float gpuMs);
    void glide();

    Args args_;
    SDL_Window* win_ = nullptr;
    SoundOut sound_;
    [[maybe_unused]] std::FILE* film_ = nullptr;  // (desktop only)
    SDL_Gamepad* pad_ = nullptr;
    ModelPack models_;
    FontPack font_;
    Renderer render_;
    Picture pic_;
    Content* content_ = nullptr;
    Env env_;
    bool running_ = true, away_ = false, windowed_ = true;
    int code_ = 0, frame_ = 0;
    double last_ = 0, begun_ = 0;
    double paceFrom_ = 0, paceLast_ = 0;  // a line in the log every twenty seconds: how a release does on a phone nobody measures
    int paceN_ = 0, paceLate_ = 0;
    float winScaleX_ = 1, winScaleY_ = 1;
    std::vector<u8> px_;
    // Measurements.
    std::vector<float> ms_, cpu_;
    std::vector<float> gpu_[16];
    const char* gpuName_[16] = {};
    int gpuN_ = 0;
    double measureFrom_ = 0;
    // The load: late frames in the last window, when it last grew, where it could not hold.
    bool guarded_ = false, noMsaa_ = false;
    int seen_ = 0, late_ = 0, lost_ = 0;
    double calmFrom_ = 0, grewAt_ = 0, ceilingTo_ = 0;
    float ceiling_ = 1;
};

}  // namespace rv
