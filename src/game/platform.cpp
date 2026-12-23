#include "game/platform.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <mutex>

#if defined(__ANDROID__)
#include <fcntl.h>
#include <jni.h>
#include <sched.h>
#include <unistd.h>
#endif

namespace rv::platform {

namespace {
std::mutex g_mutex;
std::condition_variable g_cond;
bool g_held = false;
std::atomic<int> g_newest{0};
std::atomic<float> g_loaded{-1};
}  // namespace

int updateFound() { return g_newest.load(); }
void newest(int build) { g_newest = build; }
float updateProgress() { return g_loaded.load(); }

void surfaceHeld() {
    std::lock_guard<std::mutex> l(g_mutex);
    g_held = true;
}
void surfaceReleased() {
    {
        std::lock_guard<std::mutex> l(g_mutex);
        g_held = false;
    }
    g_cond.notify_all();
}

void dataPath(const char* name, char* out, size_t n) {
    static char dir[512] = "";
    if (!dir[0]) {
        char* p = SDL_GetPrefPath("raveform", "raveform2");
        std::snprintf(dir, sizeof dir, "%s", p ? p : "");
        SDL_free(p);
    }
    std::snprintf(out, n, "%s%s", dir, name);
}

#if defined(__ANDROID__)

namespace {
jclass g_class = nullptr;
jmethodID g_haptic = nullptr, g_rate = nullptr, g_ask = nullptr, g_cutout = nullptr, g_wifi = nullptr, g_check = nullptr, g_update = nullptr;
JNIEnv* env() { return static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv()); }
void clear(JNIEnv* e) {
    if (e->ExceptionCheck()) e->ExceptionClear();
}
long readNumber(const char* path) {
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    char b[32];
    const ssize_t n = read(fd, b, sizeof b - 1);
    close(fd);
    if (n <= 0) return 0;
    long v = 0;
    for (int i = 0; i < int(n) && b[i] >= '0' && b[i] <= '9'; ++i) v = v * 10 + (b[i] - '0');
    return v;
}
}  // namespace

bool android() { return true; }

void init(SDL_Window*) {
    JNIEnv* e = env();
    jobject a = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!e || !a) return;
    jclass c = e->GetObjectClass(a);
    g_class = static_cast<jclass>(e->NewGlobalRef(c));
    g_haptic = e->GetStaticMethodID(g_class, "haptic", "(I)V");
    g_rate = e->GetStaticMethodID(g_class, "refreshRate", "()F");
    g_ask = e->GetStaticMethodID(g_class, "requestRefreshRate", "(F)V");
    g_cutout = e->GetStaticMethodID(g_class, "cutout", "()[I");
    g_wifi = e->GetStaticMethodID(g_class, "wifi", "(Z)V");
    g_check = e->GetStaticMethodID(g_class, "checkForUpdate", "()V");
    g_update = e->GetStaticMethodID(g_class, "startUpdate", "()V");
    clear(e);
    e->DeleteLocalRef(c);
    e->DeleteLocalRef(a);
}
void haptic(int kind) {
    if (JNIEnv* e = env(); e && g_haptic) e->CallStaticVoidMethod(g_class, g_haptic, jint(kind)), clear(e);
}
void wifi(bool on) {
    if (JNIEnv* e = env(); e && g_wifi) e->CallStaticVoidMethod(g_class, g_wifi, jboolean(on)), clear(e);
}
void checkForUpdate() {
    if (JNIEnv* e = env(); e && g_check) e->CallStaticVoidMethod(g_class, g_check), clear(e);
}
void startUpdate() {
    if (JNIEnv* e = env(); e && g_update) e->CallStaticVoidMethod(g_class, g_update), clear(e);
}
void cutout(float out[4]) {
    out[0] = out[1] = out[2] = out[3] = 0;
    JNIEnv* e = env();
    if (!e || !g_cutout) return;
    jintArray a = static_cast<jintArray>(e->CallStaticObjectMethod(g_class, g_cutout));
    clear(e);
    if (!a) return;
    jint v[4] = {};
    if (e->GetArrayLength(a) == 4) e->GetIntArrayRegion(a, 0, 4, v);
    clear(e);
    e->DeleteLocalRef(a);
    for (int i = 0; i < 4; ++i) out[i] = float(v[i]);
}
float refreshRate(SDL_Window*) {
    if (JNIEnv* e = env(); e && g_rate) {
        const float hz = e->CallStaticFloatMethod(g_class, g_rate);
        clear(e);
        if (hz > 1) return hz;
    }
    return 60;
}
void requestRefreshRate(float hz) {
    if (JNIEnv* e = env(); e && g_ask) e->CallStaticVoidMethod(g_class, g_ask, jfloat(hz)), clear(e);
}
int pinToFastCores() {
    long cap[32] = {}, lo = 1L << 40, hi = 0;
    const int n = int(minv<long>(sysconf(_SC_NPROCESSORS_CONF), 32));
    for (int i = 0; i < n; ++i) {
        char p[96];
        std::snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpu_capacity", i);
        cap[i] = readNumber(p);
        if (!cap[i]) {
            std::snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", i);
            cap[i] = readNumber(p);
        }
        lo = minv(lo, cap[i]), hi = maxv(hi, cap[i]);
    }
    if (hi == 0 || lo == hi) return 0;
    cpu_set_t set;
    CPU_ZERO(&set);
    int k = 0;
    for (int i = 0; i < n; ++i)
        if (cap[i] > lo) {
            CPU_SET(i, &set);
            ++k;
        }
    return sched_setaffinity(0, sizeof set, &set) == 0 ? k : 0;
}
void outputPath(const char* name, char* out, size_t n) {
    const char* d = SDL_GetAndroidExternalStoragePath();
    std::snprintf(out, n, "%s/%s", d ? d : ".", name);
}

extern "C" JNIEXPORT jboolean JNICALL Java_dev_raveform2_game_RaveformActivity_nativeWaitSurfaceReleased(JNIEnv*, jclass, jint ms) {
    std::unique_lock<std::mutex> l(g_mutex);
    return g_cond.wait_for(l, std::chrono::milliseconds(ms), [] { return !g_held; });
}
extern "C" JNIEXPORT void JNICALL Java_dev_raveform2_game_RaveformActivity_nativeUpdateFound(JNIEnv*, jclass, jint build) { newest(int(build)); }
extern "C" JNIEXPORT void JNICALL Java_dev_raveform2_game_RaveformActivity_nativeUpdateProgress(JNIEnv*, jclass, jfloat share) { g_loaded = float(share); }

#else

bool android() { return false; }
void init(SDL_Window*) {}
void haptic(int) {}
float refreshRate(SDL_Window* w) {
    const SDL_DisplayMode* m = w ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(w)) : nullptr;
    return m && m->refresh_rate > 1 ? m->refresh_rate : 60;
}
void requestRefreshRate(float) {}
void wifi(bool) {}
void checkForUpdate() {}
void startUpdate() {}
void cutout(float out[4]) { out[0] = out[1] = out[2] = out[3] = 0; }
int pinToFastCores() { return 0; }
void outputPath(const char* name, char* out, size_t n) { std::snprintf(out, n, "%s", name); }

#endif

}  // namespace rv::platform
