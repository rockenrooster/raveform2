#pragma once
// The app: window, clock, input, sound device, life cycle, pictures, measurements.
#include <SDL3/SDL.h>

#include <vector>

#include "game/content.h"
#include "game/render.h"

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
    static void SDLCALL fill(void* self, SDL_AudioStream* s, int more, int total);
    void openSound();
    void picture();
    void measure(double t0, double cpu0, float gpuMs);

    Args args_;
    SDL_Window* win_ = nullptr;
    SDL_AudioStream* sound_ = nullptr;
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
    float winScaleX_ = 1, winScaleY_ = 1;
    std::vector<u8> px_;
    float buf_[2 * 4096];
    // Measurements.
    std::vector<float> ms_, cpu_;
    std::vector<float> gpu_[16];
    const char* gpuName_[16] = {};
    int gpuN_ = 0;
    double measureFrom_ = 0;
};

}  // namespace rv
