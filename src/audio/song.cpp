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

Score scoreOf(const Song& s) {
    Score r{};
    std::vector<Step> st;
    readPattern(s.hook, false, st);
    for (const Step& x : st)
        if (x.at < kTune) r.tune[x.at] = u8(scaleNote(s, x.note, x.alter, x.oct + 1));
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
    std::vector<Step> st;
    readPattern(s.hook, false, st);
    int n = 0;
    for (const Step& x : st) {
        if (x.at >= kTune || n >= max) break;
        out[n++] = {float(x.at) / 4, u8(scaleNote(s, x.note, x.alter, x.oct)), float(x.len) / 4};
    }
    return n;
}

}  // namespace rv::snd
