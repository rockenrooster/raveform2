// Tools without a window: songs into files, the mix measured into place.
//   raveform2_headless song <n> <A|B|drop> <level> <seconds> <out.wav>     one state held
//   raveform2_headless demo <n> <out.wav>                                  a record as it is played: levels, flips, a drop, a rewind
//   raveform2_headless levels <trims.inc>                                  every part alone, set to its role's loudness
//   raveform2_headless parts <n>                                           what plays where, and how loud
//   raveform2_headless shots <out.wav>                                     every one-shot in a row
//   raveform2_headless sim [--record n] [--seeds n] [--skill 0..2] [--level 0..2] [--set] [--trace]   bots play
//   raveform2_headless same                                                determinism
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include <algorithm>

#include "audio/engine.h"
#include "audio/patches.h"
#include "sim/world.h"

using namespace rv;
using namespace rv::snd;

static bool wav(const char* path, const std::vector<float>& x) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    const u32 n = u32(x.size()), data = n * 2;
    u8 h[44];
    auto u32at = [&](int o, u32 v) { std::memcpy(h + o, &v, 4); };
    auto u16at = [&](int o, u16 v) { std::memcpy(h + o, &v, 2); };
    std::memcpy(h, "RIFF", 4), u32at(4, 36 + data), std::memcpy(h + 8, "WAVEfmt ", 8), u32at(16, 16), u16at(20, 1), u16at(22, 2), u32at(24, 48000), u32at(28, 192000);
    u16at(32, 4), u16at(34, 16), std::memcpy(h + 36, "data", 4), u32at(40, data);
    std::fwrite(h, 1, 44, f);
    std::vector<i16> o(n);
    for (u32 i = 0; i < n; ++i) o[i] = i16(clampv(x[i], -1.0f, 1.0f) * 32767);
    std::fwrite(o.data(), 2, n, f);
    return std::fclose(f) == 0;
}

struct K {  // loudness weighting (ITU-R BS.1770)
    double a1 = 0, a2 = 0, b1 = 0, b2 = 0;
    double run(double x) {
        double y = 1.53512485958697 * x + a1;
        a1 = -2.69169618940638 * x + 1.69065929318241 * y + a2;
        a2 = 1.19839281085285 * x - 0.73248077421585 * y;
        const double z = y + b1;
        b1 = -2 * y + 1.99004745483398 * z + b2;
        b2 = y - 0.99007225036621 * z;
        return z;
    }
};
// The loudness of the louder moments: the 90th percentile of 400 ms windows.
static float loudness(const std::vector<float>& x, float pct = 0.9f) {
    K l, r;
    std::vector<double> e(x.size() / 2);
    for (size_t i = 0; i < e.size(); ++i) {
        const double a = l.run(double(x[2 * i])), b = r.run(double(x[2 * i + 1]));
        e[i] = a * a + b * b;
    }
    std::vector<float> w;
    const size_t win = 19200, hop = 4800;
    for (size_t at = 0; at + win <= e.size(); at += hop) {
        double s = 0;
        for (size_t i = 0; i < win; ++i) s += e[at + i];
        w.push_back(float(-0.691 + 10 * std::log10(s / double(win) + 1e-12)));
    }
    if (w.empty()) return -120;
    std::sort(w.begin(), w.end());
    return w[size_t(pct * float(w.size() - 1))];
}

static int g_ask = 256;  // samples asked for at a time (phones ask for 96, 192, 240, ...); 0: any number between 1 and 1000
static std::vector<float> render(Engine& e, float seconds) {
    std::vector<float> x(size_t(seconds * 48000) * 2);
    if (g_ask != 256) {
        u32 r = 7;
        for (size_t i = 0; i < x.size();) {
            r = r * 1664525u + 1013904223u;
            const size_t n = minv(size_t(g_ask ? g_ask : 1 + int((r >> 12) % 1000)), (x.size() - i) / 2);
            e.mix(&x[i], int(n));
            i += n * 2;
        }
        return x;
    }
    for (size_t i = 0; i < x.size(); i += 2 * 256) e.mix(&x[i], int(minv<size_t>(256, (x.size() - i) / 2)));
    return x;
}

static sim::Setup setupFor(int record, u64 seed, int level) {
    sim::Setup st;
    st.record = record, st.seed = seed, st.level = level;
    const Song& s = song(record + 1);
    st.bpm = s.bpm;
    snd::HookNote h[80];
    st.hooks = hookNotes(s, h, 80);
    for (int i = 0; i < st.hooks; ++i) st.hook[i] = {h[i].beat, h[i].midi, h[i].len};
    const Score sc = scoreOf(s);
    std::memcpy(st.tune, sc.tune, sizeof st.tune), std::memcpy(st.strong, sc.strong, sizeof st.strong), std::memcpy(st.kick, sc.kick, sizeof st.kick);
    return st;
}

// Bots play records: how far they come, what hurts them, how long the headliners stand.

#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall QueryThreadCycleTime(void*, unsigned long long*);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentThread();
static double threadCycles() {
    unsigned long long c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    return double(c);
}
#else
static double threadCycles() { return threadCpuSeconds() * 2e9; }
#endif

// How full the screen is: enemies and bullets of this side (in a drop of both) that the game's camera shows (Game::camera, a 20:9 phone).
struct Seen { double foes = 0, bullets = 0, n = 0, most = 0; };
static void lookAround(const sim::World& w, Seen& s) {
    const sim::Player& q = w.p[0];
    V2 want = q.pos * 0.80f + q.vel * 0.13f + q.aimAt * 0.5f;
    const float zoom = w.dropping ? 1.12f : (w.boss.on ? 1.12f : 1.0f);
    if (w.boss.on && !w.boss.dead) want = lerp(want, w.boss.pos, 0.20f);
    const V3 at = ground(want, 0), eye = at + V3{0, 13.2f, 15.4f} * zoom;
    const M4 vp = perspective(0.86f, 2400.0f / 1080, 0.3f, 420.0f, 0.20f) * lookAt(eye, at, {0, 1, 0});
    auto shown = [&](V2 g) {
        const V4 c = mul(vp, v4(ground(g, 0.4f), 1));
        return c.w > 0 && c.x > -c.w && c.x < c.w && c.y > -c.w && c.y < c.w;
    };
    int n = 0, b = 0;
    for (int i = 0; i < w.enemies; ++i) n += w.e[i].on && w.e[i].birth < 0.5f && (w.dropping || w.e[i].side == 2 || w.e[i].side == q.side) && shown(w.e[i].pos);
    for (int i = 0; i < w.bullets; ++i) b += w.b[i].on && (w.b[i].side == 2 || w.b[i].side == q.side) && shown(w.b[i].pos);
    s.foes += n, s.bullets += b, s.n += 1, s.most = maxv(s.most, double(n));
}

static int simulate(int argc, char** argv) {
    int from = 1, to = 10, first = 0, only = -1, onlyLv = 0, seeds = 6, skill = 1, level = 1, two = 1;
    bool carry = false, trace = false, causes = false;
    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--record")) from = to = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--seeds")) seeds = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--cut")) only = std::atoi(argv[++i]), onlyLv = std::atoi(argv[++i]);  // this cut at this level, nobody earns others (scripts/worth.ps1)
        else if (!std::strcmp(argv[i], "--first")) first = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--skill")) skill = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--level")) level = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--set")) carry = true;
        else if (!std::strcmp(argv[i], "--two")) two = 2;
        else if (!std::strcmp(argv[i], "--trace")) trace = true;
        else if (!std::strcmp(argv[i], "--why")) causes = true;
    }
    static sim::World w;
    static const char* kPh[] = {"lead-in", "part 1", "pick", "part 2", "pick", "boss in", "boss", "run-out", "over"};
    std::printf("record          runs won   minutes  hits  boss s  kills   cuts  drops  flips  score      most alive  worst step us\n");
    std::vector<sim::Player> kept(size_t(seeds), sim::Player{});
    std::vector<char> gone(size_t(seeds), 0);
    for (int r = from; r <= to; ++r) {
        double mins = 0, cuts = 0, hits = 0, boss = 0, kills = 0, drops = 0, flips = 0, score = 0;
        int won = 0, runs = 0, most = 0, bosses = 0, mostB = 0;
        int why[2][int(sim::Why::Count)] = {};
        Seen seen[4];  // part 1, part 2, the drops, the headliner
        double firstDrop = 0, noDrop = 0;
        double worst = 0, lost[3] = {}, spent[3] = {};  // what the headliner loses and in how many beats: by itself, while a drop builds, in the drop
        for (int sd = 0; sd < seeds; ++sd) {
            if (carry && gone[size_t(sd)]) continue;
            ++runs;
            sim::Player start = carry ? kept[size_t(sd)] : sim::Player{};
            if (!carry) w.pack(start, sim::cutsBy(r - 1), u64(sd * 100 + r));  // about what a run brings here
            if (only >= 0) {
                if (only < sim::kCuts) start.cut[only] = u8(onlyLv);
                else {  // a mashup: its two halves are worn in either way
                    const sim::MashDef& m = sim::kMash[only - sim::kCuts];
                    start.cut[int(m.a)] = start.cut[int(m.b)] = 3;
                    start.mash = u16(onlyLv ? start.mash | 1 << (only - sim::kCuts) : start.mash & ~(1 << (only - sim::kCuts)));
                }
                start.level = 60;  // (so far from the next one that the kit stays as it is)
            }
            sim::Player pair[2] = {start, two > 1 ? start : sim::Player{}};
            const int hits0 = start.hits, kills0 = start.kills, drops0 = start.drops, flips0 = start.flips;
            w.begin(setupFor(r - 1, u64(sd + first) + 1, level), pair, two, 0);
            sim::Bot bot, mate;
            bot.skill = mate.skill = skill, bot.rng.reseed(u64(sd + first) * 7 + 5), mate.rng.reseed(u64(sd + first) * 13 + 11);
            i64 n = 0;
            bool dropped = false;
            double bossFrom = 0;
            sim::Phase last = sim::Phase::Over;
            while (!w.over && n < 120 * 60 * 12) {
                sim::In in[2];
                in[0] = bot.play(w, 0);
                if (two > 1) in[1] = mate.play(w, 1);
                w.evs = 0;
                const double t0 = nowSeconds();
                const int mood = w.dropping ? 2 : (w.building ? 1 : 0);
                const float hpWas = w.boss.on ? w.boss.hp : 0;
                w.step(in);
                worst = maxv(worst, nowSeconds() - t0);
                if (causes && n % 30 == 0 && w.phase >= sim::Phase::Part1 && w.phase <= sim::Phase::Boss) {
                    if (w.dropping) lookAround(w, seen[2]);
                    else if (w.phase == sim::Phase::Part1) lookAround(w, seen[0]);
                    else if (w.phase == sim::Phase::Part2) lookAround(w, seen[1]);
                    else if (w.phase == sim::Phase::Boss) lookAround(w, seen[3]);
                }
                if (w.dropping && w.p[0].drops == drops0 + 1 && !dropped) dropped = true, firstDrop += double(n) / 120;
                if (w.phase == sim::Phase::Boss && w.boss.on && !w.boss.dead) lost[mood] += double(hpWas - w.boss.hp), spent[mood] += double(w.dBeat);
                ++n;
                for (int i = 0; i < w.evs; ++i) {
                    if (w.ev[i].type == sim::Ev::RewindUse) w.p[0].cells = 3, w.p[0].safe = 3;
                    if (w.ev[i].type == sim::Ev::Hurt || w.ev[i].type == sim::Ev::RewindUse) ++why[w.boss.on][w.ev[i].b % int(sim::Why::Count)];
                    if (trace && w.ev[i].type == sim::Ev::Hurt) std::printf("    hit at %5.1f s (%s), %d cells left, side %c, %d + %d about, %d bullets\n", double(n) / 120, kPh[int(w.phase)], w.p[0].cells, "AB"[w.p[0].side], w.alive[0], w.alive[1], w.bullets);
                }
                if (trace && std::floor(w.beat / 4) != std::floor((w.beat - double(w.dBeat)) / 4)) {
                    int figs = 0;
                    for (const sim::Flock& f : w.flock) figs += f.on;
                    std::printf("    bar %3.0f %s%s%s  swarm %3d + %3d in %2d figures, others %2d + %2d, side %c, hype %.2f, chain of cuts %d\n", w.beat / 4, w.rising ? "climbs " : "", w.building ? "holds " : "", w.dropping ? "DROP" : "", w.dust[0], w.dust[1], figs, w.alive[0], w.alive[1], "AB"[w.p[0].side], double(w.p[0].hype), w.p[0].level);
                }
                if (w.phase != last) {
                    if (w.phase == sim::Phase::Boss) bossFrom = double(n) / 120;
                    if (w.phase == sim::Phase::RunOut) boss += double(n) / 120 - bossFrom, ++bosses;
                    if (trace) std::printf("  %-8s at %5.1f s, beat %.0f\n", kPh[int(w.phase)], double(n) / 120, w.beat);
                    last = w.phase;
                }
                most = maxv(most, w.alive[0] + w.alive[1]), mostB = maxv(mostB, w.bullets);
            }
            won += w.won, noDrop += !dropped;
            mins += double(n) / 7200, hits += w.p[0].hits - hits0, kills += w.p[0].kills - kills0, drops += w.p[0].drops - drops0, flips += w.p[0].flips - flips0, score += double(w.p[0].mark);
            for (int c = 0; c < sim::kCuts; ++c) cuts += w.p[0].cut[c] - start.cut[c];
            kept[size_t(sd)] = w.p[0];
            gone[size_t(sd)] = !w.won;
        }
        if (!runs) break;
        const double k = 1.0 / runs;
        std::printf("%-15s %4d %3d  %7.2f %5.1f %7.1f %6.0f %6.1f %6.1f %6.1f %10.0f  %3d + %3d b   %6.0f\n", song(r).title, runs, won, mins * k, hits * k, bosses ? boss / bosses : 0, kills * k, cuts * k, drops * k, flips * k, score * k, most, mostB,
                    worst * 1e6);
        if (causes) {
            std::printf("    on the screen: enemies (most) / bullets  part 1 %.0f (%.0f) / %.0f,  part 2 %.0f (%.0f) / %.0f,  drop %.0f (%.0f),  headliner %.0f / %.0f\n", seen[0].foes / maxv(seen[0].n, 1.0), seen[0].most, seen[0].bullets / maxv(seen[0].n, 1.0),
                        seen[1].foes / maxv(seen[1].n, 1.0), seen[1].most, seen[1].bullets / maxv(seen[1].n, 1.0), seen[2].foes / maxv(seen[2].n, 1.0), seen[2].most, seen[3].foes / maxv(seen[3].n, 1.0), seen[3].bullets / maxv(seen[3].n, 1.0));
            std::printf("    %.0f kills a minute; first drop after %.0f s; records without a drop: %.0f of %d\n", kills / maxv(mins, 0.01), firstDrop / maxv(double(runs) - noDrop, 1.0), noDrop, runs);
        }
        if (causes) std::printf("    the headliner loses a beat: %.1f, in a build %.1f, in a drop %.1f (it has %.0f)\n", lost[0] / maxv(spent[0], 1.0), lost[1] / maxv(spent[1], 1.0), lost[2] / maxv(spent[2], 1.0), double(w.boss.hpMax));
        if (causes)
            for (int b = 0; b < 2; ++b)
                std::printf("    %-9s body %4.1f  bullet %4.1f  beam %4.1f  blast %4.1f  ring %4.1f  boss %4.1f  flood %4.1f  swarm %4.1f\n", b ? "headliner" : "record", why[b][0] * k, why[b][1] * k, why[b][2] * k, why[b][3] * k, why[b][4] * k, why[b][5] * k, why[b][6] * k, why[b][7] * k);
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const char* op = argv[1];
    if (!std::strcmp(op, "sim")) return simulate(argc, argv);
    if (!std::strcmp(op, "same")) {  // the same inputs, the same run: twice here; and between machines, when they print the same
        static sim::World a, b;
        const int only = argc > 2 ? std::atoi(argv[2]) : 0;  // one record: every second's number
        for (int k = 0; k < 20; ++k) {
            const int r = k / 2, n = k % 2 + 1;
            if (only && r + 1 != only) continue;
            sim::Setup st = setupFor(r, 5, 1);
            st.players = n;
            a.begin(st, nullptr, n, 0), b.begin(st, nullptr, n, 0);
            sim::Bot x[2], y[2];
            u64 h = 0;
            int t = 0;
            for (; t < 120 * 60 * 9 && !a.over; ++t) {
                sim::In i[2], j[2];
                for (int q = 0; q < n; ++q) i[q] = x[q].play(a, q), j[q] = y[q].play(b, q), a.p[q].cells = maxv(a.p[q].cells, 2), b.p[q].cells = maxv(b.p[q].cells, 2);
                a.evs = b.evs = 0;
                a.step(i), b.step(j);
                if (t % 120) continue;
                const u64 now = a.hash();
                if (now != b.hash()) return std::printf("record %d differs at step %d\n", r + 1, t), 1;
                h = (h ^ now) * 1099511628211ull;
                if (only) std::printf("%d %d %016llx\n", n, t, (unsigned long long)now);
            }
            std::printf("record %2d, %d playing, %3d s: %016llx\n", r + 1, n, t / 120, (unsigned long long)h);
        }
        return 0;
    }
    static Engine e;
    const double t0 = nowSeconds();
    e.init(true);
    std::printf("one-shots drawn in %.2f s\n", nowSeconds() - t0);
    if (argc >= 3 && !std::strcmp(argv[argc - 2], "ask")) g_ask = std::atoi(argv[argc - 1]), argc -= 2;
    if (argc >= 3 && !std::strcmp(argv[argc - 2], "shots")) {  // as in play: the ship fires so many a beat and has the tune (0: nobody fires)
        const int n = std::atoi(argv[argc - 1]);
        e.byShots(true), e.gun(n > 0), e.gunSteps(maxv(n, 1)), argc -= 2;
    }
    if (argc >= 3 && !std::strcmp(argv[argc - 2], "band")) {  // with the player's own band at this level, all of it
        const int l = std::atoi(argv[argc - 1]);
        for (int k = 0; k < kRiffs; ++k) e.band(k, l);
        e.gunSound(l, l, l, l), e.byShots(true), e.gun(true), e.gunSteps(l >= 4 ? 16 : 4 * l), argc -= 2;
    }
    if (!std::strcmp(op, "levels") || !std::strcmp(op, "parts"))
        for (int k = 0; k < kRiffs; ++k) e.band(k, 3);
    if (!std::strcmp(op, "asks")) {  // whatever number of samples a phone asks for at a time, it must be the same sound
        std::vector<float> was;
        int bad = 0;
        for (int ask : {256, 240, 192, 96, 480, 441, 1, 0}) {
            auto one = std::make_unique<Engine>();
            one->init(true);
            one->play(5, 0, 4, 0);
            one->gun(true);
            g_ask = ask;
            const std::vector<float> x = render(*one, ask == 1 ? 0.5f : 4.0f);
            if (was.empty()) was = x;
            const bool same = !std::memcmp(x.data(), was.data(), x.size() * sizeof(float));
            std::printf("asked for %3d at a time%s: %s\n", ask, ask ? "" : " (any number)", same ? "the same" : "DIFFERENT");
            bad += !same;
        }
        return bad ? 1 : 0;
    }
    if (!std::strcmp(op, "song") && argc >= 7) {
        const int n = std::atoi(argv[2]), lv = std::atoi(argv[4]);
        const bool drop = !std::strcmp(argv[3], "drop");
        e.play(n, 0, drop ? 4 : lv, argv[3][0] == 'B');
        const double t1 = nowSeconds();
        const std::vector<float> x = render(e, float(std::atof(argv[5])));
        std::printf("%s: %.1f LUFS (90%%), %.1f (median), rendered %.1fx faster than it plays, worst buffer %.0f%%\n", song(n).title, double(loudness(x)), double(loudness(x, 0.5f)),
                    std::atof(argv[5]) / (nowSeconds() - t1), double(e.worstMs()) * 100);
        return wav(argv[6], x) ? 0 : 1;
    }
    if (!std::strcmp(op, "played")) {  // in play the shots are the tune: does every shot of every gear play the note that stands there, and does nobody play one without shots?
        int bad = 0;
        std::printf("%-19s%s\n", "notes (8 or 2 bars)", "A: none  2     4     6     8    12    16      B: none   2     4     8    drop: none   4     8    16");
        for (int n = 1; n <= 10; ++n) {
            if (argc >= 3 && std::atoi(argv[2]) != n) continue;  // (one song: scripts run four at a time)
            const Song& sg = song(n);
            std::printf("%-15s", sg.title);
            struct Gear { int side, lv, shots; };
            static const Gear kGears[] = {{0, 2, 0}, {0, 2, 2}, {0, 2, 4}, {0, 2, 6}, {0, 2, 8}, {0, 2, 12}, {0, 2, 16}, {1, 2, 0}, {1, 2, 2}, {1, 2, 4}, {1, 2, 8}, {0, 4, 0}, {0, 4, 4}, {0, 4, 8}, {0, 4, 16}};
            for (const Gear& g : kGears) {
                auto one = std::make_unique<Engine>();
                one->init(true);
                one->byShots(true), one->gun(g.shots > 0), one->gunSteps(maxv(g.shots, 1));
                one->play(n, 0, g.lv, g.side);
                const int heard = g.shots > 8 ? g.shots / 2 : g.shots, beats = g.shots == 2 || g.shots == 4 ? 32 : 8;  // (the two gears everybody plays: the whole tune; the others: two bars)
                std::vector<int> got(size_t(beats * heard + 1), 0);
                int wrong = 0, have = 0;
                float x[512];
                for (double b = 0; b < beats + 1; b += 256.0 / 48000 * double(sg.bpm) / 60) {
                    one->mix(x, 256);
                    Cue c;
                    while (one->cue(1e9, c)) {
                        if (c.role != Role::Lead || c.beat > beats - 0.03) continue;  // (the next round's)
                        const int k = heard ? int(std::floor(c.beat * heard + 0.02)) : 0;  // the shot it belongs to (a swung one comes a little late)
                        const TuneAt t = heard ? tuneAt(k, heard) : TuneAt{};
                        if (heard && k < beats * heard && !got[size_t(k)] && int(c.pitch) == (t.again ? tuneAgain(sg.line[t.step]) : int(sg.line[t.step]))) got[size_t(k)] = 1, ++have;
                        else ++wrong;
                    }
                }
                const bool fine = have == beats * heard && !wrong;
                bad += !fine;
                std::printf("%s%5d%s", &g == &kGears[0] ? "    " : (g.shots == 0 ? "       " : ""), have, fine ? " " : "!");
            }
            std::printf("\n");
        }
        std::printf(bad ? "%d gears lose notes or add some\n" : "every shot is a note of the tune, and every note a shot\n", bad);
        return bad ? 1 : 0;
    }
    if (!std::strcmp(op, "lines")) {  // the tunes, bar by bar: what the ship plays by itself (' the strong ones), and what a thumb adds
        static const char* kN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
        for (int n = 1; n <= 10; ++n) {
            if (argc >= 3 && std::atoi(argv[2]) != n) continue;
            const Song& sg = song(n);
            std::printf("%s\n", sg.title);
            for (int bar = 0; bar < 8; ++bar) {
                std::printf("  %d  ", bar + 1);
                for (int k = bar * 16; k < bar * 16 + 16; ++k) {
                    char t[8];
                    std::snprintf(t, sizeof t, "%s%d%s", kN[sg.line[k] % 12], sg.line[k] / 12 - 1, sg.strong[k] ? "'" : "");
                    std::printf(k & 1 ? "(%s) " : "%s ", t);
                }
                std::printf("\n");
            }
        }
        return 0;
    }
    if (!std::strcmp(op, "cost") && argc >= 5) {  // cost n A|B|drop level [band l]: what every part takes, alone, and the dearest 20 ms of all together
        const int n = std::atoi(argv[2]), lv = std::strcmp(argv[3], "drop") ? std::atoi(argv[4]) : 4;
        auto take = [&](int solo, double& peak) {
            e.solo = solo;
            e.play(n, 0, lv, argv[3][0] == 'B');
            static float x[2 * 960];
            for (int i = 0; i < 25; ++i) e.mix(x, 960);  // half a second to settle
            double sum = 0;
            peak = 0;
            for (int i = 0; i < 400; ++i) {
                const double c0 = threadCycles();
                e.mix(x, 960);
                const double c = threadCycles() - c0;
                sum += c, peak = maxv(peak, c);
            }
            return sum / 400;
        };
        double peak = 0, p0 = 0;
        const double rest = take(9999, p0), all = take(-1, peak);
        std::printf("%s: all together %.2f Mcycles in 20 ms, at most %.2f; with nothing playing %.2f\n", song(n).title, all * 1e-6, peak * 1e-6, rest * 1e-6);
        for (int i = 0; i < int(song(n).parts.size()); ++i) {
            double p1 = 0;
            const double c = take(i, p1) - rest;
            if (c > 0.02e6) std::printf("  %-14s %6.2f\n", song(n).parts[size_t(i)].name, c * 1e-6);
        }
        return 0;
    }
    if (!std::strcmp(op, "demo") && argc >= 4) {
        const int n = std::atoi(argv[2]);
        const double spb = 60 / double(song(n).bpm);
        std::vector<float> all;
        double beat = 0;
        auto until = [&](double b) {
            const std::vector<float> x = render(e, float((b - beat) * spb));
            all.insert(all.end(), x.begin(), x.end());
            beat = b;
        };
        e.crackle(0.5f);
        e.shot(NeedleDrop, 0.9f);
        e.muffle(500, 0.01f);
        e.play(n, 0, 0, 0);
        until(8);
        e.muffle(20000, 1.2f);
        e.crackle(0.05f);
        e.level(1, 16);
        until(24);
        e.level(2, 32);
        until(48);
        e.shot(Whoosh, 0.9f), e.shot(Scratch1, 0.5f), e.side(1);
        until(64);
        e.shot(Whoosh, 0.9f), e.shot(Scratch1, 0.5f), e.side(0);
        e.level(3, 64);
        until(72);
        e.gun(true);
        until(80);
        e.shot(Whoosh, 0.9f), e.side(1);
        until(88);
        e.gun(false);
        e.build(88, 96);
        until(96);
        until(128);
        e.dropEnds(128, 3);
        until(136);
        e.shot(Hurt, 0.9f);
        e.rewind(1.4f, 136);
        all.reserve(all.size() + 96000 * 12);
        const std::vector<float> x = render(e, 6);
        all.insert(all.end(), x.begin(), x.end());
        e.speed(0, 0.7f);
        const std::vector<float> y = render(e, 1.4f);
        all.insert(all.end(), y.begin(), y.end());
        std::printf("%s demo: %.1f s, %.1f LUFS\n", song(n).title, double(all.size()) / 96000, double(loudness(all)));
        return wav(argv[3], all) ? 0 : 1;
    }
    if ((!std::strcmp(op, "levels") || !std::strcmp(op, "parts")) && argc >= 3) {  // one song (scripts/levels.ps1 runs all ten at once)
        const bool row = op[0] == 'l';
        const int n = std::atoi(argv[2]);
        // Where each role should sit when it plays alone (LUFS of its louder moments): the tune and the chords in front, as in the first
        // game's approved tracks (tools/pleasant.py).
        static const float kWant[int(Role::Count)] = {-17.5f, -21.5f, -30.5f, -30.0f, -21.0f, -20.0f, -21.5f, -18.5f, -17.0f, -17.0f, -23.0f, -20.0f};
        static const char* kNames[int(Role::Count)] = {"kick", "snare", "hat", "perc", "bass", "chord", "pad", "arp", "lead", "gun", "needle", "fx"};
        e.raw = true;
        const Song& s = song(n);
        if (row) std::printf("        {");
        for (int i = 0; i < int(s.parts.size()); ++i) {
            const Part& p = s.parts[size_t(i)];
            e.solo = i;
            e.play(n, 0, p.side == 2 ? 4 : maxv(p.lo, 0), p.side == 1 ? 1 : 0);
            e.gun(p.role == Role::Gun);
            const float now = loudness(render(e, float((p.role == Role::Gun ? 32 : 16) * 60 / s.bpm)));
            const float off = now - p.db - kWant[int(p.role)];
            if (!row) std::printf("  %-14s %-6s side %c levels %d-%d%s  %6.1f LUFS, %+5.1f from its role\n", p.name, kNames[int(p.role)], "AB*"[p.side], p.lo, p.hi, p.drop ? " drop" : "     ", double(now), double(off));
            // (what is in the table now is part of the measurement)
            else std::printf("%s%.1ff", i ? ", " : "", double(clampv(-off + snd::Engine::trimNow(n, i), -30.0f, 30.0f)));
        }
        if (row) std::printf("},\n");
        return 0;
    }
    if (!std::strcmp(op, "even") && argc >= 3) {  // one song: how loud every pitch of the ship's instruments strikes (the first 120 ms, as the ear weighs it), as the row of even.inc
        const Song& s = song(std::atoi(argv[2]));
        static Line line;
        line.init(2048);
        std::printf("        {");
        for (int side = 0; side < 3; ++side) {
            const Part* g = nullptr;
            for (const Part& p : s.parts)
                if (p.role == Role::Gun && p.side == side) g = &p;
            float e[52];
            for (int m = 48; m < 100; ++m) {
                double sum = 0;
                for (u32 seed = 1; seed < 7; ++seed) {
                    static Voice v;
                    v = Voice{};
                    v.seed = seed * 7919u;
                    v.start(g->patch, float(m), 0.85f, 0, 0.5f, -1, &line);
                    K l, r;
                    for (int i = 0; i < int(0.12f * kSr); i += kBlock) {
                        St b;
                        b.clear();
                        v.run(b.l, b.r, 0, 1, 0);
                        for (int j = 0; j < kBlock; ++j) sum += sq(l.run(double(b.l[j]))) + sq(r.run(double(b.r[j])));
                    }
                }
                e[m - 48] = float(10 * std::log10(sum + 1e-12));
            }
            std::vector<float> used;  // the tune's own notes keep their loudness on the whole
            for (u8 n : s.line) used.push_back(e[clampv(int(n), 48, 99) - 48]);
            std::sort(used.begin(), used.end());
            std::printf("%s{", side ? ", " : "");
            for (int m = 0; m < 52; ++m) std::printf("%s%d", m ? ", " : "", int(std::lround(double(clampv(used[used.size() / 2] - e[m], -9.0f, 9.0f)) * 10)));
            std::printf("}");
        }
        std::printf("},\n");
        return 0;
    }
    if (!std::strcmp(op, "stems") && argc >= 5) {  // stems n A|B|drop dir: every part that plays at the peak, alone
        const Song& s = song(std::atoi(argv[2]));
        const int lv = !std::strcmp(argv[3], "drop") ? 4 : 3, side = argv[3][0] == 'B';
        for (int i = 0; i < int(s.parts.size()); ++i) {
            const Part& p = s.parts[size_t(i)];
            if (lv == 4 ? !p.drop : (p.side != side && p.side != 2) || p.lo > 3 || p.hi < 3) continue;
            e.solo = i;
            e.play(std::atoi(argv[2]), 0, lv, side);
            e.gun(p.role == Role::Gun);
            std::string f = std::string(argv[4]) + "/" + p.name + ".wav";
            wav(f.c_str(), render(e, 8));
        }
        return 0;
    }
    if (!std::strcmp(op, "check")) {  // are the scores right, and do the tunes sit in their chords?
        int wrong = 0;
        for (int n = 1; n <= 10; ++n) {
            const Song& s = song(n);
            for (const Part& p : s.parts)
                if (const int l = patternSteps(p.pat); l % 16 || l == 0) std::printf("%s: '%s' is %d sixteenths long\n", s.title, p.name, l), ++wrong;
            std::vector<Step> h;  // the eighths: what everybody hears
            for (int k = 0; k < kTune; k += 2) {
                Step x;
                x.at = k, x.vel = s.strong[k] ? 2.0f : 1.0f;
                h.push_back(x);
                if (!s.line[k] || !s.line[k + 1]) std::printf("%s: no note on sixteenth %d\n", s.title, k), ++wrong;
            }
            // Weight of a note: its length, more on the beat. In the chord; a sweet colour (9th, 6th, 7th); or rubbing against a chord tone.
            float in = 0, sweet = 0, rub = 0, all = 0, leap = 0;
            int low = 127, high = 0, was = -1;
            std::string rubs;
            for (const Step& x : h) {
                const ChordDef& c = s.chords[size_t(x.at / 16) % s.chords.size()];
                const int m = s.line[x.at], pc = m % 12;
                const float w = x.vel * (x.at % 8 == 0 ? 2.0f : (x.at % 4 == 0 ? 1.4f : 1.0f));
                bool chord = false, clash = false;
                for (int i = 0; i < c.n; ++i) {
                    const int d = ((pc - c.root - c.iv[i]) % 12 + 12) % 12;
                    chord = chord || d == 0, clash = clash || d == 1;
                }
                all += w, low = minv(low, m), high = maxv(high, m);
                if (chord) in += w;
                else if (clash) rub += w, rubs += " " + std::to_string(x.at / 16 + 1) + "." + std::to_string(x.at % 16 / 4 + 1);
                else sweet += w;
                if (was >= 0) leap += float(std::abs(m - was));
                was = m;
            }
            std::printf("%-14s tune: %3.0f%% in the chord, %3.0f%% colour, %3.0f%% rubbing%s%s%s; %d-%d, %.1f semitones a step, %zu notes\n", s.title, double(100 * in / all), double(100 * sweet / all),
                        double(100 * rub / all), rubs.empty() ? "" : " (bar.beat", rubs.c_str(), rubs.empty() ? "" : ")", low, high, double(leap / float(maxv(int(h.size()) - 1, 1))), h.size());
        }
        return wrong ? 1 : 0;
    }
    if (!std::strcmp(op, "medley") && argc >= 3) {  // every record: side A, flip, side B, build, drop
        std::vector<float> all;
        for (int n = 1; n <= 10; ++n) {
            const double spb = 60 / double(song(n).bpm);
            double beat = 0;
            auto until = [&](double b) {
                const std::vector<float> x = render(e, float((b - beat) * spb));
                all.insert(all.end(), x.begin(), x.end());
                beat = b;
            };
            const int bars = song(n).bpm > 135 ? 6 : 4;
            e.play(n, 0, 3, 0);
            e.shot(Crash, 0.4f);
            until(bars * 4);
            e.shot(Whoosh, 0.9f), e.shot(Scratch1, 0.5f), e.side(1);
            until(bars * 8 - 4);
            e.build(bars * 8 - 4, bars * 8);
            until(bars * 12);
        }
        e.speed(0, 0.9f);
        const std::vector<float> y = render(e, 1.6f);
        all.insert(all.end(), y.begin(), y.end());
        return wav(argv[2], all) ? 0 : 1;
    }
    if (!std::strcmp(op, "tune")) {  // how far each instrument is from the note asked (cents), by its strongest partial near it
        struct { const char* n; Patch p; } t[] = {{"supersaw", lib::supersaw()}, {"pluck", lib::pluck()}, {"organ bass", lib::organBass()}, {"rhodes", lib::rhodes()}, {"piano", lib::piano()},
            {"bell", lib::bell(0)}, {"marimba", lib::bell(1)}, {"glass", lib::bell(3)}, {"steel pan", lib::bell(4)}, {"harp", lib::harp()}, {"clav", lib::clav()}, {"slap bass", lib::slapBass()},
            {"vox", lib::voxChop(4, 5)}, {"choir", lib::choir()}, {"flute", lib::flute()}, {"fm pluck", lib::fmPluck()}, {"brass", lib::brass()}};
        static Line line;
        line.init(2048);
        for (auto& k : t) {
            std::printf("  %-11s", k.n);
            for (int m : {45, 57, 69, 81}) {
                static Voice v;
                v = Voice{};
                v.seed = 5;
                v.start(k.p, float(m), 1, 0, 3, -1, &line);
                const int n = 48000;
                std::vector<float> x(size_t(n + 4800) + 64);
                for (int i = 0; i + kBlock <= n + 4800; i += kBlock) {
                    St b;
                    b.clear();
                    v.run(b.l, b.r, 0, 1, 0);
                    for (int j = 0; j < kBlock; ++j) x[size_t(i + j)] = b.l[j] + b.r[j];
                }
                // Search the note's neighbourhood with a sliding sine.
                const double f0 = double(midiHz(float(m)));
                double best = 0, at = 0;
                for (int c = -60; c <= 60; ++c) {
                    const double f = f0 * std::exp2(c / 1200.0);
                    double re = 0, im = 0;
                    for (int i = 0; i < 24000; ++i) {
                        const double w = 0.5 - 0.5 * std::cos(6.283185307 * i / 24000), a = 6.283185307 * f * i / 48000;
                        re += double(x[size_t(i + 2400)]) * w * std::cos(a), im += double(x[size_t(i + 2400)]) * w * std::sin(a);
                    }
                    const double e = re * re + im * im;
                    if (e > best) best = e, at = c;
                }
                std::printf("  %4d Hz %+4.0f c", int(f0 + 0.5), at);
            }
            std::printf("\n");
        }
        return 0;
    }
    if (!std::strcmp(op, "shots") && argc >= 4 && !std::strcmp(argv[2], "each")) {  // shots each dir: one file for each, numbered as in shots.h
        for (int i = 0; i < kShots; ++i) {
            if (i == Crackle) continue;
            e.shot(i, 0.8f);
            char f[400];
            std::snprintf(f, sizeof f, "%s/shot%02d.wav", argv[3], i);
            wav(f, render(e, i >= CheerS ? 2.5f : 1.0f));
            render(e, 3);  // (let it die away before the next)
        }
        return 0;
    }
    if (!std::strcmp(op, "shots") && argc >= 3) {
        std::vector<float> x;
        for (int i = 0; i < kShots; ++i) {
            if (i == Crackle) continue;
            e.shot(i, 0.8f);
            const std::vector<float> y = render(e, i >= CheerS ? 2.5f : 0.8f);
            x.insert(x.end(), y.begin(), y.end());
        }
        return wav(argv[2], x) ? 0 : 1;
    }
    return 2;
}
