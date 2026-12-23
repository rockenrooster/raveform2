#include "game/sound_out.h"

#include <SDL3/SDL.h>

#include "game/platform.h"

#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#include <time.h>
#endif

namespace rv {

#ifdef __ANDROID__

struct SoundOut::Native {
    AAudioStream* s = nullptr;
    SoundOut* out = nullptr;
    int burst = 192, rate = 48000, size = 0, xruns = 0, settle = 30;  // (starting up does not count as late)
    bool told = false, placed = false;  // a first measurement of the delay; the thread sits on a fast core
    std::atomic<bool> broken{false};
    static aaudio_data_callback_result_t data(AAudioStream* s, void* user, void* to, int32_t frames) {
        Native* n = static_cast<Native*>(user);
        if (!n->placed) n->placed = true, platform::pinToFastCores();
        n->measure(s);
        n->out->fill_(n->out->self_, static_cast<float*>(to), frames);
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    static void error(AAudioStream*, void* user, aaudio_result_t) { static_cast<Native*>(user)->broken = true; }
    // When the first frame of the buffer about to be filled will be heard: AAudio says when an earlier one was.
    void measure(AAudioStream* st) {
        int64_t frame = 0, ns = 0;
        if (AAudioStream_getTimestamp(st, CLOCK_MONOTONIC, &frame, &ns) != AAUDIO_OK) return;
        timespec t{};
        clock_gettime(CLOCK_MONOTONIC, &t);
        const double now = double(t.tv_sec) + double(t.tv_nsec) * 1e-9;
        const float l = float(double(ns) * 1e-9 + double(AAudioStream_getFramesWritten(st) - frame) / double(rate) - now);
        if (l < 0.001f || l > 0.6f) return;
        const float old = out->latency_.load(std::memory_order_relaxed), off = l > old ? l - old : old - l;
        out->latency_.store(told ? old + (l - old) * (off > 0.05f ? 0.10f : 0.01f) : l, std::memory_order_relaxed);
        told = true;
    }
};

bool SoundOut::openNative() {
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    Native* n = new Native();
    n->out = this;
    AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_EXCLUSIVE);
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, 48000);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_MUSIC);
    AAudioStreamBuilder_setDataCallback(b, Native::data, n);
    AAudioStreamBuilder_setErrorCallback(b, Native::error, n);
    const aaudio_result_t r = AAudioStreamBuilder_openStream(b, &n->s);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) {
        RV_WARN("sound: AAudio: %s", AAudio_convertResultToText(r));
        delete n;
        return false;
    }
    n->rate = AAudioStream_getSampleRate(n->s);
    n->burst = maxv(AAudioStream_getFramesPerBurst(n->s), 32);
    // About fifteen milliseconds to start with; more when the machine cannot keep up (tick). The picture follows whatever it is.
    n->size = AAudioStream_setBufferSizeInFrames(n->s, maxv(n->burst * 2, (720 + n->burst - 1) / n->burst * n->burst));
    latency_ = float(n->size) / float(n->rate) + 0.020f;
    n_ = n;
    if (AAudioStream_requestStart(n->s) != AAUDIO_OK) {
        closeNative();
        return false;
    }
    RV_LOG("sound: AAudio, %d Hz, bursts of %d, buffer %d of %d, %s", n->rate, n->burst, n->size, AAudioStream_getBufferCapacityInFrames(n->s),
           AAudioStream_getSharingMode(n->s) == AAUDIO_SHARING_MODE_EXCLUSIVE ? "exclusive" : "shared");
    return true;
}

void SoundOut::closeNative() {
    if (!n_) return;
    AAudioStream_requestStop(n_->s);
    AAudioStream_close(n_->s);
    delete n_;
    n_ = nullptr;
}

void SoundOut::tick() {
    if (!n_) {
        if (retry_ > 0 && --retry_ == 0 && !held_ && !openNative()) retry_ = 60;
        return;
    }
    if (n_->broken) {
        RV_LOG("sound: the output changed");
        closeNative();
        if (held_ || !openNative()) retry_ = 30;
        return;
    }
    const int x = AAudioStream_getXRunCount(n_->s);
    if (n_->settle > 0) --n_->settle, n_->xruns = x;
    if (x > n_->xruns) {
        late_ += x - n_->xruns;
        n_->xruns = x;
        const int cap = AAudioStream_getBufferCapacityInFrames(n_->s);
        if (n_->size + n_->burst <= cap && n_->size < n_->rate / 12) {
            n_->size = AAudioStream_setBufferSizeInFrames(n_->s, n_->size + n_->burst);
            RV_LOG("sound: %d late buffers, now %d frames", x, n_->size);
        }
    }
}

void SoundOut::hold(bool away) {
    if (held_ == away) return;
    held_ = away;
    if (n_) {
        if (away) {
            AAudioStream_requestPause(n_->s);
        } else {
            n_->told = false, n_->settle = 60;
            if (AAudioStream_requestStart(n_->s) != AAUDIO_OK) n_->broken = true;
        }
    }
    if (sdl_) away ? SDL_PauseAudioStreamDevice(sdl_) : SDL_ResumeAudioStreamDevice(sdl_);
}

#else

struct SoundOut::Native {};
bool SoundOut::openNative() { return false; }
void SoundOut::closeNative() {}
void SoundOut::tick() {}
void SoundOut::hold(bool away) {
    if (held_ == away) return;
    held_ = away;
    if (sdl_) away ? SDL_PauseAudioStreamDevice(sdl_) : SDL_ResumeAudioStreamDevice(sdl_);
}

#endif

bool SoundOut::open(Fill f, void* self) {
    fill_ = f, self_ = self;
    return openNative() || openSdl();
}

bool SoundOut::openSdl() {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
    sdl_ = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
        [](void* me, SDL_AudioStream* s, int more, int) {
            SoundOut* o = static_cast<SoundOut*>(me);
            float b[2 * 1024];
            for (int left = more / 8; left > 0;) {
                const int n = minv(left, 1024);
                o->fill_(o->self_, b, n);
                SDL_PutAudioStreamData(s, b, n * 8);
                left -= n;
            }
        },
        this);
    if (!sdl_) {
        RV_WARN("sound: %s", SDL_GetError());
        return false;
    }
    SDL_AudioSpec dev{};
    int frames = 0;
    SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(sdl_), &dev, &frames);
    latency_ = (dev.freq > 0 ? float(frames) / float(dev.freq) : 0.01f) * 2 + 0.012f;
    RV_LOG("sound: %d Hz, %d frames a buffer", dev.freq, frames);
    SDL_ResumeAudioStreamDevice(sdl_);
    return true;
}

void SoundOut::close() {
    closeNative();
    if (sdl_) SDL_DestroyAudioStream(sdl_), sdl_ = nullptr;
}

}  // namespace rv
