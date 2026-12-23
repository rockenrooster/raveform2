#include "core/base.h"

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

#if defined(__ANDROID__)
#include <android/log.h>
#endif
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <ctime>
#endif

namespace rv {

static std::atomic<int> g_errors{0};

static void emit(Log level, const char* text) {
#if defined(__ANDROID__)
    const int p = level == Log::Info ? ANDROID_LOG_INFO : (level == Log::Warn ? ANDROID_LOG_WARN : ANDROID_LOG_ERROR);
    __android_log_write(p, "RAVEFORM2", text);
#else
    std::fprintf(level == Log::Info ? stdout : stderr, "%s%s\n", level == Log::Info ? "" : (level == Log::Warn ? "WARN " : "ERROR "), text);
    std::fflush(level == Log::Info ? stdout : stderr);
#endif
}

void logf(Log level, const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (level == Log::Error) g_errors.fetch_add(1);
    emit(level, buf);
}

int logErrorCount() { return g_errors.load(); }

void fatal(const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    emit(Log::Error, buf);
#if defined(__ANDROID__)
    std::abort();
#else
    std::_Exit(1);
#endif
}

double nowSeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

double threadCpuSeconds() {
#if defined(_WIN32)
    FILETIME c, e, k, u;
    if (!GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u)) return 0;
    const unsigned long long kt = (unsigned long long)k.dwHighDateTime << 32 | k.dwLowDateTime;
    const unsigned long long ut = (unsigned long long)u.dwHighDateTime << 32 | u.dwLowDateTime;
    return double(kt + ut) * 1e-7;
#else
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return double(ts.tv_sec) + double(ts.tv_nsec) * 1e-9;
#endif
}

}  // namespace rv
