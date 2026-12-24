#include "game/app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "build_stamp.h"
#include "core/png.h"
#include "game/platform.h"
#include "game/save.h"
#include "game/ui.h"

extern "C" {
extern const unsigned char rv_models[], rv_models_end[], rv_font[], rv_font_end[];
}

namespace rv {

// Where to begin on a GPU never seen here before; the game goes lower by itself when frames come late.
static int tierFor(const gpu::Caps& c) {
    if (!c.mobile) return 3;
    auto number = [&](const char* after) {
        const char* p = std::strstr(c.name, after);
        while (p && *p && (*p < '0' || *p > '9')) ++p;
        return p ? std::atoi(p) : 0;
    };
    if (std::strstr(c.name, "Adreno")) {
        const int n = number("Adreno");
        return n >= 830 ? 3 : (n >= 730 && n != 810 ? 2 : (n >= 640 ? 1 : 0));
    }
    if (std::strstr(c.name, "Mali-G") || std::strstr(c.name, "Immortalis")) {
        const int n = number("-G");
        return n >= 700 ? 2 : ((n >= 76 && n < 100) || n >= 610 ? 1 : 0);
    }
    if (std::strstr(c.name, "Xclipse")) return 2;
    return 1;
}

int App::run(int argc, char** argv) {
    if (!parseArgs(argc, argv, args_)) return 2;
    begun_ = nowSeconds();
    RV_LOG("RAVEFORM 2 %s (%s, %s), scene %s", RV_VERSION, RV_COMMIT, RV_DATE, args_.scene);
    windowed_ = !args_.offscreen;
    if (!start()) {
        RV_ERR("start-up failed");
        return 1;
    }
    while (running_) frame();
    finish();
    return code_;
}

bool App::start() {
    if (!readModels(rv_models, size_t(rv_models_end - rv_models), models_)) return false;
    if (!readFont(rv_font, size_t(rv_font_end - rv_font), font_)) return false;
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_APP_NAME, "RAVEFORM 2");
    if (windowed_) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
            RV_ERR("SDL: %s", SDL_GetError());
            return false;
        }
        win_ = platform::android() ? SDL_CreateWindow("RAVEFORM 2", 0, 0, SDL_WINDOW_VULKAN | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY)
                                   : SDL_CreateWindow("RAVEFORM 2", args_.w * 2 / 3, args_.h * 2 / 3, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!win_) {
            RV_ERR("window: %s", SDL_GetError());
            return false;
        }
        platform::init(win_);
        SDL_AddEventWatch(watch, this);
    }
    if (const int n = platform::pinToFastCores()) RV_LOG("cpu: the main thread runs on the %d fast cores", n);
    static char cache[600];
    platform::dataPath("pipelines.bin", cache, sizeof cache);
    gpu::Init gi;
    gi.shaders = args_.spv;
    gi.window = win_;
    gi.width = args_.w, gi.height = args_.h;
    gi.validation = args_.validate;
    gi.cachePath = cache;
    if (!gpu::init(gi)) return false;
    gpu::takeResized();  // (the first size is not a change)
    if (windowed_) platform::surfaceHeld();
    geometry();
    // Which effects: asked for, else by the kind of machine (the game may change it later).
    int tier = args_.tier;
    Save kept;
    kept.load();
    char flag[600];
    platform::dataPath("starting", flag, sizeof flag);
    if (FILE* f = std::fopen(flag, "rb"); f && tier < 0) {  // the last start never got through its first seconds
        std::fclose(f);
        const int had = kept.quality >= 0 ? kept.quality : (kept.autoTier >= 0 ? kept.autoTier : tierFor(gpu::caps()));
        if (!kept.noMsaa) kept.noMsaa = 1;
        else kept.quality = -1, kept.autoTier = maxv(0, had - 1);
        RV_WARN("the last start died early: %s", kept.noMsaa && kept.autoTier < 0 ? "without smoothed edges now" : "a step lighter now");
        kept.store();
    } else if (f) {
        std::fclose(f);
    }
    if (tier < 0) tier = kept.quality >= 0 ? kept.quality : (kept.autoTier >= 0 ? kept.autoTier : tierFor(gpu::caps()));
    env_.tier = tier;
    pic_.d.init();
    const double t0 = nowSeconds();
    if (windowed_) {
        Ui ui;
        ui.init(&font_);
        render_.whileLoading([this, ui, t0](float done) mutable {
            SDL_PumpEvents();
            const float t = float(nowSeconds() - t0), w = float(env_.w), h = float(env_.h), r = h * 0.16f, a = smooth(0.15f, 0.7f, t);
            pic_.d.clear();
            ui.begin(&pic_.d);
            ui.box(w * 0.5f, h * 0.5f, w * 1.2f, h * 1.2f, 0, rgba(0x06050d));
            ui.record(w * 0.5f, h * 0.46f, r, t * 3.5f, rgba(0x14121f, a), rgba(0x7d4dff, a), 0.36f, 0.1f, 0.7f * a);
            ui.arc(w * 0.5f, h * 0.46f, r + 10 * env_.dp, 0, 1, 3 * env_.dp, rgba(0xffffff, 0.12f * a));
            ui.arc(w * 0.5f, h * 0.46f, r + 10 * env_.dp, 0, maxv(done, 0.01f), 3 * env_.dp, rgba(0x22e0ff, a));
            ui.text("RAVEFORM 2", w * 0.5f, h * 0.46f + r + 42 * env_.dp, 13 * env_.dp, kGroove, rgba(0xffffff, 0.9f * a));
            if (!render_.splash(pic_.d, t)) SDL_Delay(8);
        });
    }
    noMsaa_ = kept.noMsaa || std::strstr(gpu::caps().name, "Adreno");  // (the 619's driver hangs in every multisampled pass; edges are smoothed at the end instead)
    guard(true);
    render_.without(args_.without);
    if (!render_.init(how(tier), models_, font_.px.data(), FontPack::kSize, FontPack::kSize)) return false;
    render_.whileLoading(nullptr);
    render_.breathe(args_.breath);
    gpu::savePipelineCache();
    RV_LOG("lacquer: ready in %.0f ms", (nowSeconds() - t0) * 1000);
    if (args_.newest) platform::newest(args_.newest);
    else if (windowed_ && RV_BUILD_NUMBER > 0) platform::checkForUpdate();
    const bool look = !std::strcmp(args_.scene, "look") || !std::strcmp(args_.scene, "low") || !std::strcmp(args_.scene, "sheet");
    content_ = look ? makeLook() : makeGame();
    if (!content_->init(args_, env_, models_, font_)) return false;
    if (windowed_ && !args_.noAudio && sound_.open(fill, this)) content_->latency(sound_.latency());
    last_ = nowSeconds();
    return true;
}

void App::fill(void* self, float* o, int frames) {  // the sound thread
    App* a = static_cast<App*>(self);
    a->content_->mix(o, frames);
    if (a->args_.silent) std::memset(o, 0, size_t(frames) * 8);
}

void App::geometry() {
    env_.w = int(gpu::width()), env_.h = int(gpu::height());
    env_.touch = platform::android();
    env_.hz = platform::refreshRate(win_);
    env_.dp = float(minv(env_.w, env_.h)) / 411.0f;
    env_.left = env_.right = env_.top = env_.bottom = 0;
    if (win_) {
        int ww = 1, wh = 1;
        SDL_GetWindowSize(win_, &ww, &wh);
        winScaleX_ = float(env_.w) / float(maxv(ww, 1)), winScaleY_ = float(env_.h) / float(maxv(wh, 1));
        if (platform::android()) {
            const float s = SDL_GetDisplayContentScale(SDL_GetDisplayForWindow(win_));
            if (s > 0.5f) env_.dp = s;
            float cut[4];
            platform::cutout(cut);
            // The same on both sides, so the picture stays centred whichever way round it is held.
            env_.left = env_.right = maxv(cut[0], cut[2]), env_.top = cut[1], env_.bottom = cut[3];
        }
    }
    RV_LOG("screen: %dx%d, %.2f px a dp, unsafe %.0f %.0f %.0f %.0f, %.0f Hz", env_.w, env_.h, double(env_.dp), double(env_.left), double(env_.right), double(env_.top),
           double(env_.bottom), double(env_.hz));
}

bool SDLCALL App::watch(void* self, SDL_Event* e) {
    App* a = static_cast<App*>(self);
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND && !a->away_) {
        a->away_ = true;
        a->guard(false);
        if (a->content_) a->content_->background(true);
        a->sound_.hold(true);
        gpu::releaseSurface();
        platform::surfaceReleased();
        RV_LOG("life: background");
    } else if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND && a->away_) {
        a->away_ = false;
        platform::surfaceHeld();
        platform::pinToFastCores();  // Android forgets it
        a->sound_.hold(false);
        if (a->content_) a->content_->background(false);
        a->last_ = nowSeconds();
        RV_LOG("life: foreground");
    }
    return true;
}

void App::event(const SDL_Event& e) {
    Input i;
    switch (e.type) {
        case SDL_EVENT_QUIT: running_ = false; return;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
            geometry();
            content_->resize(env_);
            return;
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED:
            i.type = e.type == SDL_EVENT_FINGER_DOWN ? Input::Down : (e.type == SDL_EVENT_FINGER_MOTION ? Input::Move : Input::Up);
            i.id = i64(e.tfinger.fingerID);
            i.x = e.tfinger.x * float(env_.w), i.y = e.tfinger.y * float(env_.h);
            content_->input(i);
            return;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.which == SDL_TOUCH_MOUSEID) return;
            i.type = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? Input::Down : Input::Up;
            i.id = -int(e.button.button);
            i.x = e.button.x * winScaleX_, i.y = e.button.y * winScaleY_;
            content_->input(i);
            return;
        case SDL_EVENT_MOUSE_MOTION:
            if (e.motion.which == SDL_TOUCH_MOUSEID) return;
            i.type = Input::Mouse, i.id = -1;
            i.x = e.motion.x * winScaleX_, i.y = e.motion.y * winScaleY_;
            content_->input(i);
            return;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (e.key.repeat) return;
            i.type = e.type == SDL_EVENT_KEY_DOWN ? Input::Key : Input::KeyUp;
            i.key = int(e.key.key);
            content_->input(i);
            return;
        case SDL_EVENT_GAMEPAD_ADDED:
            if (!pad_) pad_ = SDL_OpenGamepad(e.gdevice.which);
            return;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (pad_ && SDL_GetGamepadID(pad_) == e.gdevice.which) SDL_CloseGamepad(pad_), pad_ = nullptr;
            return;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            i.type = Input::PadAxis, i.key = e.gaxis.axis, i.v = float(e.gaxis.value) / 32767.0f;
            content_->input(i);
            return;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            i.type = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? Input::PadDown : Input::PadUp, i.key = e.gbutton.button;
            content_->input(i);
            return;
        default: return;
    }
}

Tier App::how(int level) const {
    Tier t = Tier::of(level);
    // On a phone HIGH and ULTRA are the light path at a high resolution with everything that lives on it. (The full path costs two
    // and a half times as much there for the same picture: 100 ms against 40 on an Adreno 619.)
    if (gpu::caps().mobile && level >= 2) {
        t.lite = true, t.half = false, t.skyDiv = 2, t.taps = 3;
        if (level == 3) t.flow = 192, t.press = 14, t.dye = 768, t.crowd = 2400, t.reflect = 0.5f;
    }
    if (noMsaa_) t.msaa = 1;
    if (args_.msaa) t.msaa = args_.msaa;
    if (args_.smooth >= 0) t.smooth = args_.smooth;
    if (args_.mirror >= 0) t.reflect = args_.mirror;
    if (args_.full) t.lite = args_.full < 0, t.skyDiv = t.lite ? maxv(t.skyDiv, 2) : 1;
    return t;
}

// A file that stands while the first seconds run: found at the next start, it says that this one died.
void App::guard(bool up) {
    if (!windowed_ || !platform::android() || up == guarded_) return;
    guarded_ = up;
    char flag[600];
    platform::dataPath("starting", flag, sizeof flag);
    if (!up) {
        std::remove(flag);
    } else if (FILE* f = std::fopen(flag, "wb")) {
        std::fclose(f);
    }
}

// The scene's size follows the load. Not the GPU's own times (they stretch when the phone lowers its clock), but whether frames
// come in time: late ones make it smaller at once, quiet seconds let it grow a little; where it fails to hold it stays below for a while.
void App::breathe(double now, float interval) {
    if (!windowed_ || args_.tier >= 0 || args_.fixed || now - begun_ < 4) return;
    constexpr float kLeast = 0.64f;
    ++seen_, late_ += interval > 1.45f / env_.hz;
    if (seen_ < 40) return;
    const bool bad = late_ >= 5;
    seen_ = late_ = 0;
    const float k = render_.breath();
    if (bad) {
        if (now - grewAt_ < 5) ceiling_ = k - 0.02f, ceilingTo_ = now + 45;
        if (k <= kLeast + 0.001f) {
            if (++lost_ >= 6) lost_ = 0, content_->tooSlow(), render_.breathe(0.85f);
        } else {
            render_.breathe(maxv(kLeast, k * 0.90f));
        }
        calmFrom_ = now;
        return;
    }
    lost_ = 0;
    if (now > ceilingTo_) ceiling_ = 1;
    if (now - calmFrom_ > 5 && k + 0.045f <= ceiling_ + 0.04f && k < 1) render_.breathe(minv(1.0f, k + 0.045f)), grewAt_ = calmFrom_ = now;
}

void App::frame() {
    const double t0 = nowSeconds(), cpu0 = threadCpuSeconds();
    if (windowed_) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) event(e);
        if (away_) {
            SDL_Delay(20);
            return;
        }
    }
    if (!windowed_ && !args_.fixed) SDL_Delay(6);
    if (windowed_ && !args_.noAudio) sound_.tick(), content_->latency(sound_.latency());
    float dt = args_.fixed ? 1.0f / 60 : float(clampv(t0 - last_, 0.0, 0.1));
    if (guarded_ && frame_ > 240) guard(false);
    breathe(t0, float(t0 - last_));
    dt *= args_.speed;
    last_ = t0;
    if (const int t = content_->wantTier(); t >= 0 && t != render_.tier().level) render_.setTier(how(t)), env_.tier = t, content_->resize(env_);
    if (content_->wantCalm()) render_.calm();
    pic_.d.clear();
    pic_.post = Post{};
    pic_.ground = Ground{};
    if (windowed_) {
        const float d = gpu::displayDelay();
        content_->display(d > 0 ? d : 2.5f / maxv(env_.hz, 30.0f));
        gpu::pictureOf(nowSeconds());
    }
    content_->frame(dt, pic_);
#if defined(RV_DEV)
    gpu::tag(content_->gliding());
#endif
    ++frame_;
    const bool want = args_.shot[0] && (frame_ == args_.frames || (args_.strip > 1 && (args_.frames - frame_) % args_.stripStep == 0 &&
                                                                   (args_.frames - frame_) / args_.stripStep < args_.strip));
    if (want || args_.film[0]) gpu::wantCapture();
    const bool drawn = render_.render(pic_.f, pic_.d, pic_.post, pic_.ground);
    if (!drawn) SDL_Delay(8);
    if (want) picture();
    else if (args_.film[0]) film();
    if (gpu::width() != u32(env_.w) || gpu::height() != u32(env_.h)) {
        geometry();
        content_->resize(env_);
    }
    measure(t0, cpu0, 0);
    if (windowed_) {
        if (paceLast_ > 0 && t0 - paceLast_ > 1.6 / maxv(env_.hz, 30.0f)) ++paceLate_;
        paceLast_ = t0, ++paceN_;
        if (paceFrom_ <= 0) paceFrom_ = t0, paceN_ = paceLate_ = 0;
        if (t0 - paceFrom_ > 20) {
            RV_LOG("pace: %.1f of %.0f fps, %d late; tier %d; sound %.0f%% of its time, %d dropouts, %.0f ms to the ear, picture %.0f ms to the glass", paceN_ / (t0 - paceFrom_), double(env_.hz), paceLate_,
                   render_.tier().level, double(content_->soundLoad()) * 100, sound_.late(), double(sound_.latency()) * 1000, double(gpu::displayDelay()) * 1000);
            paceFrom_ = t0, paceN_ = paceLate_ = 0;
        }
    }
    if (args_.frames && frame_ >= args_.frames) running_ = false;
    if (content_->done()) running_ = false;
}

// Every frame goes to ffmpeg (which has to be on the PATH); the sound is written by Game::hear. scripts/film.ps1 joins them.
void App::film() {
#ifdef _WIN32
    px_.resize(size_t(env_.w) * size_t(env_.h) * 4);
    if (!gpu::capture(px_.data())) return;
    if (!film_) {
        char cmd[800];
        std::snprintf(cmd, sizeof cmd, "ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgba -s %dx%d -r 60 -i - -c:v libx264 -preset medium -crf 15 -pix_fmt yuv420p \"%s.video.mp4\"", env_.w,
                      env_.h, args_.film);
        film_ = _popen(cmd, "wb");
        if (!film_) RV_ERR("film: ffmpeg does not start"), args_.film[0] = 0;
    }
    if (film_) std::fwrite(px_.data(), 1, px_.size(), film_);
#endif
}

void App::picture() {
    px_.resize(size_t(env_.w) * size_t(env_.h) * 4);
    if (!gpu::capture(px_.data())) return;
    char name[320], path[600];
    if (frame_ == args_.frames) std::snprintf(name, sizeof name, "%s", args_.shot);
    else std::snprintf(name, sizeof name, "%.*s_%d.png", int(std::strlen(args_.shot)) - 4, args_.shot, args_.strip - 1 - (args_.frames - frame_) / args_.stripStep);
    platform::outputPath(name, path, sizeof path);
    if (writePng(path, px_.data(), env_.w, env_.h)) RV_LOG("picture: %s", path);
}

void App::measure(double t0, double cpu0, float) {
    if (args_.seconds <= 0) return;
    const double now = nowSeconds();
    if (measureFrom_ == 0) {
        if (now - begun_ > 4.0) measureFrom_ = now;  // warm up first
        return;
    }
    ms_.push_back(float((now - t0) * 1000));
    cpu_.push_back(float((threadCpuSeconds() - cpu0) * 1000));
    const gpu::Timing* t;
    gpuN_ = minv(gpu::timings(&t), 16);
    for (int i = 0; i < gpuN_; ++i) gpu_[i].push_back(t[i].ms), gpuName_[i] = t[i].name;
    if (now - measureFrom_ < double(args_.seconds)) return;
    auto pct = [](std::vector<float>& v, float p) {
        std::sort(v.begin(), v.end());
        return v.empty() ? 0.0f : v[size_t(p * float(v.size() - 1))];
    };
    char line[1024];
    int o = 0;
    float sum = 0;
    for (int i = 0; i < gpuN_; ++i) {
        const float p = pct(gpu_[i], 0.5f);
        sum += p;
        o += std::snprintf(line + o, sizeof line - size_t(o), "\"%s\":%.2f,", gpuName_[i], double(p));
    }
    int late = 0;
    for (float m : ms_) late += m > 1500.0f / env_.hz;
    const double fps = double(ms_.size()) / (now - measureFrom_);
    RV_LOG("RVBENCH {\"scene\":\"%s\",\"tier\":%d,\"size\":\"%dx%d\",\"display\":\"%dx%d\",\"fps\":%.1f,\"hz\":%.0f,\"frame_ms\":[%.2f,%.2f,%.2f],\"late\":%d,\"frames\":%zu,"
           "\"cpu_ms\":[%.2f,%.2f],%s\"gpu_ms\":%.2f,\"triangles\":%d}",
           args_.scene, render_.tier().level, render_.sceneW(), render_.sceneH(), env_.w, env_.h, fps, double(env_.hz), double(pct(ms_, 0.5f)), double(pct(ms_, 0.95f)),
           double(pct(ms_, 1.0f)), late, ms_.size(), double(pct(cpu_, 0.5f)), double(pct(cpu_, 0.95f)), line, double(sum), render_.triangles());
    content_->report();
    glide();
    if (windowed_ && !args_.noAudio) RV_LOG("RVBENCH {\"sound_late\":%d}", sound_.late());
    running_ = false;
}

// Does what glides glide? How far the needle went between two pictures on the glass, against how far it should have gone in that time.
void App::glide() {
#if defined(RV_DEV)
    const std::vector<gpu::OnGlass>& g = gpu::onGlass();
    const size_t from = g.size() > 900 ? g.size() - 900 : 0;  // the last quarter of a minute
    if (g.size() - from < 200) return;
    const double pace = (g.back().v - g[from].v) / (g.back().at - g[from].at);
    if (pace <= 0) return;
    std::vector<float> off, gaps;
    int still = 0, leaps = 0;
    for (size_t i = from + 1; i < g.size(); ++i) {
        const double t = g[i].at - g[i - 1].at, v = (g[i].v - g[i - 1].v) / pace;
        off.push_back(float(std::fabs(v - t) * 1000)), gaps.push_back(float(t * 1000));
        still += v < 0.2 * t, leaps += v > 1.8 * t;
    }
    std::sort(off.begin(), off.end()), std::sort(gaps.begin(), gaps.end());
    auto at = [](const std::vector<float>& v, float p) { return double(v[size_t(p * float(v.size() - 1))]); };
    RV_LOG("RVBENCH {\"glide\":\"off by [%.2f,%.2f,%.2f] ms a picture\",\"stands_still\":\"%.0f%%\",\"leaps\":\"%.0f%%\",\"pictures\":%zu,\"apart_ms\":[%.2f,%.2f,%.2f]}", at(off, 0.5f), at(off, 0.95f), at(off, 1),
           100.0 * still / double(off.size()), 100.0 * leaps / double(off.size()), off.size(), at(gaps, 0.05f), at(gaps, 0.5f), at(gaps, 0.95f));
#endif
}

void App::finish() {
#ifdef _WIN32
    if (film_) _pclose(film_), film_ = nullptr;
#endif
    guard(false);
    sound_.close();
    if (windowed_) SDL_RemoveEventWatch(watch, this);
    if (!windowed_) {
        const gpu::Timing* t;
        const int n = gpu::timings(&t);
        char line[512];
        int o = 0;
        float sum = 0;
        for (int i = 0; i < n; ++i) sum += t[i].ms, o += std::snprintf(line + o, sizeof line - size_t(o), "%s %.2f  ", t[i].name, double(t[i].ms));
        RV_LOG("gpu: %s= %.2f ms; %d triangles", line, double(sum), render_.triangles());
    }
    delete content_;
    render_.close();
    gpu::shutdown();
    platform::surfaceReleased();
    if (gpu::validationErrors()) RV_ERR("%d validation messages", gpu::validationErrors()), code_ = 3;
    if (win_) SDL_DestroyWindow(win_);
    SDL_Quit();
    RV_LOG("exit %d after %d frames", code_, frame_);
}

}  // namespace rv
