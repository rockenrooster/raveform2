#include "core/args.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace rv {

bool parseArgs(int argc, char** argv, Args& a) {
    auto str = [](char* d, size_t n, const char* s) { std::snprintf(d, n, "%s", s); };
    for (int i = 1; i < argc; ++i) {
        const char* k = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : "";
        auto is = [&](const char* n) { return !std::strcmp(k, n); };
        if (is("--offscreen")) a.offscreen = true;
        else if (is("--silent")) a.silent = true;
        else if (is("--no-audio")) a.noAudio = true;
        else if (is("--validate")) a.validate = true;
        else if (is("--fixed")) a.fixed = true;
        else if (is("--fresh")) a.fresh = true;
        else if (is("--no-hud")) a.noHud = true;
        else if (is("--taught")) a.taught = true;
        else if (is("--flow")) a.flow = true;
        else if (is("--scene")) str(a.scene, sizeof a.scene, v), ++i;
        else if (is("--shot")) str(a.shot, sizeof a.shot, v), ++i;
        else if (is("--frames")) a.frames = std::atoi(v), ++i;
        else if (is("--strip")) a.strip = std::atoi(v), ++i;
        else if (is("--strip-step")) a.stripStep = std::atoi(v), ++i;
        else if (is("--res")) {
            if (std::sscanf(v, "%dx%d", &a.w, &a.h) != 2) return false;
            ++i;
        } else if (is("--record")) a.record = std::atoi(v) - 1, ++i;
        else if (is("--side")) a.side = (*v == 'B' || *v == 'b' || *v == '1') ? 1 : (*v == 's' ? 2 : (*v == 'w' ? 3 : 0)), ++i;
        else if (is("--tier")) a.tier = std::atoi(v), ++i;
        else if (is("--speed")) a.speed = float(std::atof(v)), ++i;
        else if (is("--seconds")) a.seconds = float(std::atof(v)), ++i;
        else if (is("--bot")) str(a.bot, sizeof a.bot, v), ++i;
        else if (is("--pick")) str(a.pick, sizeof a.pick, v), ++i;
        else if (is("--seed")) a.seed = std::atoll(v), ++i;
        else if (is("--film")) std::snprintf(a.film, sizeof a.film, "%s", v), ++i;
        else if (is("--stage")) a.stage = std::atoi(v), ++i;
        else if (is("--at")) a.at = float(std::atof(v)), ++i;
        else if (is("--net")) str(a.net, sizeof a.net, v), ++i;
        else if (is("--without")) str(a.without, sizeof a.without, v), ++i;
        else if (is("--music")) a.music = std::atoi(v), ++i;
        else if (is("--effects")) a.effects = std::atoi(v), ++i;
        else if (is("--newest")) a.newest = std::atoi(v), ++i;
        else if (is("--smooth")) a.smooth = std::atoi(v), ++i;
        else if (is("--msaa")) a.msaa = std::atoi(v), ++i;
        else if (is("--mirror")) a.mirror = float(std::atof(v)), ++i;
        else if (is("--full")) a.full = 1;
        else if (is("--spv")) str(a.spv, sizeof a.spv, v), ++i;
        else if (is("--lite")) a.full = -1;
        else if (is("--breath")) a.breath = float(std::atof(v)), ++i;
        else if (is("--net-wrong")) a.netWrong = std::atoi(v), ++i;
        else if (is("--net-freeze")) a.netFreeze = std::atoi(v), ++i;
        else if (is("--net-lag")) a.netLag = std::atoi(v), ++i;
        else if (is("--phase")) str(a.phase, sizeof a.phase, v), ++i;
        else if (is("--screen")) str(a.screen, sizeof a.screen, v), ++i;
        else if (is("--cuts")) str(a.cuts, sizeof a.cuts, v), ++i;
        else {
            RV_ERR("args: %s?", k);
            return false;
        }
    }
    if (a.shot[0]) {
        a.fixed = !a.net[0];
        if (!a.frames) a.frames = 120;
    }
    return true;
}

}  // namespace rv
