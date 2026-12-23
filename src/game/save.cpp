#include "game/save.h"

#include <cstdio>
#include <cstring>

#include "game/platform.h"

namespace rv {

namespace {
struct Field { const char* name; int Save::*p; };
const Field kInts[] = {{"music", &Save::music}, {"effects", &Save::effects}, {"haptics", &Save::haptics}, {"quality", &Save::quality}, {"calm", &Save::calm}, {"level", &Save::level},
                       {"swap", &Save::swap}, {"delay", &Save::delay}, {"autotier", &Save::autoTier}, {"nomsaa", &Save::noMsaa}, {"reached", &Save::reached}, {"stage", &Save::bestStage}, {"plays", &Save::plays}, {"flips", &Save::flips}, {"mixes", &Save::mixes},
                       {"drops", &Save::drops}, {"kills", &Save::kills}, {"taught", &Save::taught}, {"last", &Save::last}};
}  // namespace

void Save::load() {
    char path[600], line[128];
    platform::dataPath("save.txt", path, sizeof path);
    FILE* f = std::fopen(path, "rb");
    if (!f) return;
    while (std::fgets(line, sizeof line, f)) {
        char key[32];
        long long v;
        if (std::sscanf(line, "%31s %lld", key, &v) != 2) continue;
        for (const Field& k : kInts)
            if (!std::strcmp(k.name, key)) this->*k.p = int(v);
        int i;
        if (std::sscanf(key, "best%d", &i) == 1 && i >= 0 && i < 10) best[i] = v;
        if (std::sscanf(key, "cert%d", &i) == 1 && i >= 0 && i < 10) cert[i] = int(clampv(v, 0ll, 4ll));
        if (std::sscanf(key, "kit%d", &i) == 1 && i >= 0 && i < 10) kit[i] = v;
        if (!std::strcmp(key, "set")) bestSet = v;
    }
    std::fclose(f);
    reached = clampv(reached, 2, 9), last = clampv(last, 0, 9), level = clampv(level, 0, 2);
    delay = clampv(delay, -200, 400), autoTier = clampv(autoTier, -1, 3), music = clampv(music, 0, 100), effects = clampv(effects, 0, 100), quality = clampv(quality, -1, 3);
}

void Save::store() const {
    char path[600], tmp[620];
    platform::dataPath("save.txt", path, sizeof path);
    std::snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE* f = std::fopen(tmp, "wb");
    if (!f) return;
    for (const Field& k : kInts) std::fprintf(f, "%s %d\n", k.name, this->*k.p);
    for (int i = 0; i < 10; ++i) std::fprintf(f, "best%d %lld\ncert%d %d\nkit%d %lld\n", i, (long long)best[i], i, cert[i], i, (long long)kit[i]);
    std::fprintf(f, "set %lld\n", (long long)bestSet);
    if (std::fclose(f) == 0) std::remove(path), std::rename(tmp, path);  // whole or not at all
}

}  // namespace rv
