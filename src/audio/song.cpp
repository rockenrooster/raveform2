#include "audio/song.h"

#include <cstring>

namespace rv::snd {

int patternSteps(const char* p) {
    int n = 0;
    for (; *p; ++p)
        if (!std::strchr("| ^_#b',", *p)) ++n;
    return n;
}

void readPattern(const char* p, bool drum, std::vector<Step>& out) {
    out.clear();
    int at = 0, oct = 0, alt = 0;
    for (; *p; ++p) {
        const char c = *p;
        if (c == '|' || c == ' ') continue;
        if (c == '^') { ++oct; continue; }
        if (c == '_') { --oct; continue; }
        if (c == '#') { ++alt; continue; }
        if (c == 'b' && !drum) { --alt; continue; }
        if (c == '\'') { if (!out.empty()) out.back().vel = 1.25f; continue; }
        if (c == ',') { if (!out.empty()) out.back().vel = 0.62f; continue; }
        if (c == '-') {
            if (!out.empty()) out.back().len = at - out.back().at + 1;
            ++at;
            continue;
        }
        if (c != '.') {
            Step s;
            s.at = at;
            s.oct = i8(oct), s.alter = i8(alt);
            if (c >= '1' && c <= '9') s.note = i8(c - '0');
            else s.note = 1;
            if (c == 'X') s.kind = 1, s.vel = 1.2f;
            else if (c == 'o') s.kind = 2, s.vel = 0.45f;
            else if (c == 'r') s.kind = 3, s.vel = 0.8f;
            out.push_back(s);
        }
        oct = alt = 0;
        ++at;
    }
}

int scaleNote(const Song& s, int step, int alter, int oct) {
    const int i = step - 1;
    return s.key + s.scale[((i % 7) + 7) % 7] + 12 * ((i >= 0 ? i / 7 : -1) + oct) + alter;
}

ChordDef parseChord(const char* t) {
    static const int kPc[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    ChordDef c;
    c.root = kPc[*t++ - 'A'];
    if (*t == '#') c.root = (c.root + 1) % 12, ++t;
    else if (*t == 'b') c.root = (c.root + 11) % 12, ++t;
    char q[16] = "";
    int n = 0;
    while (*t && *t != '/' && n < 15) q[n++] = *t++;
    q[n] = 0;
    auto set = [&](std::initializer_list<int> l) {
        c.n = 0;
        for (int v : l) c.iv[c.n++] = v;
    };
    if (!std::strcmp(q, "")) set({0, 4, 7});
    else if (!std::strcmp(q, "m")) set({0, 3, 7});
    else if (!std::strcmp(q, "maj7")) set({0, 4, 7, 11});
    else if (!std::strcmp(q, "m7")) set({0, 3, 7, 10});
    else if (!std::strcmp(q, "7")) set({0, 4, 7, 10});
    else if (!std::strcmp(q, "6")) set({0, 4, 7, 9});
    else if (!std::strcmp(q, "m6")) set({0, 3, 7, 9});
    else if (!std::strcmp(q, "add9")) set({0, 4, 7, 14});
    else if (!std::strcmp(q, "madd9")) set({0, 3, 7, 14});
    else if (!std::strcmp(q, "m9")) set({0, 3, 7, 10, 14});
    else if (!std::strcmp(q, "maj9")) set({0, 4, 7, 11, 14});
    else if (!std::strcmp(q, "sus2")) set({0, 2, 7});
    else if (!std::strcmp(q, "sus4")) set({0, 5, 7});
    else if (!std::strcmp(q, "7sus4")) set({0, 5, 7, 10});
    else if (!std::strcmp(q, "dim")) set({0, 3, 6});
    else if (!std::strcmp(q, "5")) set({0, 7, 12});
    else {
        RV_ERR("chord quality '%s'?", q);
        set({0, 4, 7});
    }
    if (*t == '/') {
        ++t;
        c.bass = kPc[*t++ - 'A'];
        if (*t == '#') c.bass = (c.bass + 1) % 12;
        else if (*t == 'b') c.bass = (c.bass + 11) % 12;
    }
    return c;
}

int chordNotes(const ChordDef& c, int centre, int count, int* out) {
    // Every voice sits as near the centre as it can, so chords move by small steps; more voices double upward.
    int n = 0;
    for (int i = 0; i < c.n && n < count; ++i) {
        int m = (c.root + c.iv[i]) % 12;
        while (m < centre - 5) m += 12;
        out[n++] = m;
    }
    for (int i = 0; n < count; ++i) out[n] = out[i] + 12, ++n;
    for (int i = 1; i < n; ++i)
        for (int k = i; k > 0 && out[k] < out[k - 1]; --k) std::swap(out[k], out[k - 1]);
    return n;
}

bool writeLine(Song& s) {
    const char* p = s.tune;
    int low[8];
    for (int bar = 0; bar < 8; ++bar) {
        const char* e = p;
        int n = 0;
        while (*e && *e != '|') n += *e >= '1' && *e <= '9', ++e;
        if (n != 8 && n != 16) return false;
        int at = bar * 16, oct = 0, alt = 0;
        low[bar] = 127;
        for (; p < e; ++p) {
            const char c = *p;
            if (c == '^') ++oct;
            else if (c == '_') --oct;
            else if (c == '#') ++alt;
            else if (c == 'b') --alt;
            else if (c == '\'') s.strong[at - 16 / n] = true;
            else if (c >= '1' && c <= '9') {
                s.line[at] = u8(scaleNote(s, c - '0', alt, oct + 1));
                low[bar] = minv(low[bar], int(s.line[at]));
                at += 16 / n, oct = alt = 0;
            }
        }
        if (*p == '|') ++p;
    }
    // The sixteenths between them.
    for (int k = 1; k < kTune; k += 2) {
        if (s.line[k]) continue;
        const ChordDef& c = s.chords[size_t(k / 16) % s.chords.size()];
        const int a = s.line[k - 1], b = s.line[(k + 1) % kTune], lo = minv(a, b), hi = maxv(a, b);
        auto in = [&](int m, int voices) {
            for (int i = 0; i < minv(c.n, voices); ++i)
                if (c.iv[i] < 12 && ((m - c.root - c.iv[i]) % 12 + 12) % 12 == 0) return true;
            return false;
        };
        int m = 0;
        switch (s.fill) {
            case Fill::Deep:
                for (int d = low[k / 16] - 2; d > low[k / 16] - 14 && !m; --d)
                    if ((d - c.root + 120) % 12 == 0 || (d - c.root + 120) % 12 == 7) m = d;
                break;
            case Fill::Octave: m = a - 12 >= 53 ? a - 12 : a + 12; break;
            case Fill::Between:
                for (int d = 0; d < 12 && !m; ++d)
                    for (int g = -1; g <= 1 && !m; g += 2)
                        if (const int x = (lo + hi) / 2 + g * d; x > lo + 1 && x < hi - 1 && in(x, 4)) m = x;
                break;
            case Fill::Echo:
                if (const int x = s.line[(k - 3 + kTune) % kTune]; k % 16 > 2 && x && x != a && x != b && in(x, 4)) m = x;
                break;
            default: break;
        }
        for (int d = lo - 3; d > lo - 16 && !m; --d)
            if (in(d, 4)) m = d;
        s.line[k] = u8(m ? m : a);
    }
    return true;
}

Score scoreOf(const Song& s) {
    Score r{};
    std::memcpy(r.tune, s.line, sizeof r.tune), std::memcpy(r.strong, s.strong, sizeof r.strong);
    std::vector<Step> st;
    for (const Part& p : s.parts) {
        if (p.role != Role::Kick || p.riff >= 0 || p.side > 1 || r.kick[p.side]) continue;
        const int len = patternSteps(p.pat);
        readPattern(p.pat, true, st);
        for (const Step& x : st)
            for (int k = x.at; k < 32; k += len) r.kick[p.side] |= 1u << k;
    }
    return r;
}

int hookNotes(const Song& s, HookNote* out, int max) {
    int n = 0;
    for (int k = 0; k < kTune && n < max; ++k) {
        if (!s.strong[k]) continue;
        int to = k + 1;
        while (to < kTune && to < k + 8 && !s.strong[to]) ++to;
        out[n++] = {float(k) / 4, s.line[k], float(to - k) / 4};
    }
    return n;
}

}  // namespace rv::snd
