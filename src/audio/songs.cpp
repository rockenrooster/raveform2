// The ten records. Each is one tune with two arrangements: side A for the night, side B for the day; what is marked "drop"
// joins when both play at once. All melodies are written for this game.
#include "audio/patches.h"
#include "audio/song.h"

namespace rv::snd {

using namespace lib;

namespace {

constexpr int A = 0, B = 1, AB = 2;
const char* const kFour = "x...x...x...x...";
const char* const kOff = "..x...x...x...x.";
const char* const kTwoFour = "....x.......x...";
const char* const kHold = "x---------------";

struct Fx { float hall = 0, room = 0, echo = 0, duck = 0, chorus = 0, pan = 0; };

struct Writer {
    Song s;
    Writer(const char* title, float bpm, int key, std::initializer_list<int> scale, float swing, std::initializer_list<const char*> chords, const char* hook) {
        s.title = title, s.bpm = bpm, s.key = key, s.swing = swing, s.hook = hook;
        int i = 0;
        for (int v : scale) s.scale[i++] = v;
        for (const char* c : chords) s.chords.push_back(parseChord(c));
    }
    Part& drum(const char* name, Role r, int side, int lo, int hi, int shot, const char* pat, float db = 0, Fx f = {}) {
        Part p;
        p.name = name, p.role = r, p.side = side, p.lo = lo, p.hi = hi, p.shot = shot, p.read = Read::Drum, p.pat = pat, p.db = db;
        p.hall = f.hall, p.room = f.room, p.echo = f.echo, p.duck = f.duck, p.chorus = f.chorus, p.pan = f.pan;
        s.parts.push_back(p);
        return s.parts.back();
    }
    Part& play(const char* name, Role r, int side, int lo, int hi, Read rd, const Patch& patch, int oct, const char* pat, float db = 0, Fx f = {}) {
        Part p;
        p.name = name, p.role = r, p.side = side, p.lo = lo, p.hi = hi, p.read = rd, p.patch = patch, p.oct = oct, p.pat = pat, p.db = db;
        p.hall = f.hall, p.room = f.room, p.echo = f.echo, p.duck = f.duck, p.chorus = f.chorus, p.pan = f.pan;
        s.parts.push_back(p);
        return s.parts.back();
    }
    // The ship's two instruments.
    void guns(const Patch& a, const char* pa, int oa, const Patch& b, const char* pb, int ob) {
        play("gun a", Role::Gun, A, 0, 4, Read::ChordTone, a, oa, pa, 0, {0.16f, 0.10f, 0.28f, 0.25f, 0, 0});
        play("gun b", Role::Gun, B, 0, 4, Read::ChordTone, b, ob, pb, 0, {0.14f, 0.20f, 0.16f, 0.25f, 0, 0});
    }
    // What every drop gets: a wall of saws and the tune over it.
    void drop(const char* chordPat, float cut, int octChord, int octLead, float leadDb = 0) {
        Part& c = play("drop chords", Role::Chord, AB, 4, 4, Read::Stab, supersaw(cut, 1.0f), octChord, chordPat, 2.5f, {0.24f, 0, 0.10f, 0.72f, 0.25f, 0});
        c.notes = 6;
        play("drop lead", Role::Lead, AB, 4, 4, Read::Scale, bigLead(), octLead, s.hook, 1.0f + leadDb, {0.26f, 0, 0.22f, 0.32f, 0.2f, 0});
        drum("drop ride", Role::Hat, AB, 4, 4, Ride, "x.x.x.x.x.x.x.x.", 1.5f, {0, 0.1f, 0, 0.2f, 0, 0.25f});
        drum("drop clap", Role::Snare, AB, 4, 4, ClapBig, kTwoFour, 0, {0.14f, 0.2f});
    }
};

Song firstPress() {
    const char* hook = "5..5..4...3.4...|5..4..2.....2.3.|7..7..5...4.5...|3..1..1---..2.3.|5..5..4...3.4...|5..7..^1---..7.5.|^1..7..5...3.4...|5-------....4.3.";
    Writer w("FIRST PRESS", 122, 57, {0, 2, 3, 5, 7, 8, 10}, 0.04f, {"Fmaj7", "G6", "Em7", "Am7", "Fmaj7", "G6", "Am7", "Cadd9"}, hook);
    // A: melodic techno, after midnight.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, "....x.......x...|....x.......x..o", -1, {0.10f, 0.25f}).drop = false;
    w.drum("a off", Role::Hat, A, 1, 3, HatO, kOff, 1, {0, 0.08f, 0, 0.1f, 0, 0.12f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "o.xoo.xoo.xoo.xo", 0, {0, 0.05f, 0, 0, 0, -0.25f});
    w.drum("a rim", Role::Perc, A, 2, 3, Rim, "...x..x....x..x.|...x..x..x....x.", 0, {0.12f, 0, 0.35f, 0, 0, 0.35f});
    w.drum("a toms", Role::Perc, A, 3, 3, TomM, "..............x.|..........x..x.x", 3, {0.18f, 0.2f, 0, 0, 0, -0.3f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, rollBass(230, 2.7f, 0.5f), 0, ".111.111.111.118|.111.111.1.1.158", 0, {0, 0, 0, 0.55f});
    w.play("a stab", Role::Chord, A, 2, 3, Read::Stab, stab(1300, 2.4f), 0, "...x......x.....|...x..x...x..x..", 0, {0.22f, 0, 0.55f, 0.35f, 0, -0.15f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(620, 0.5f), 0, kHold, 1, {0.40f, 0, 0, 0.55f, 0.4f});
    w.play("a arp", Role::Arp, A, 1, 3, Read::ChordTone, pluck(620, 3.0f, 0.13f), 1, "1.3.4.3.2.4.5.3.|1.3.4.6.5.4.3.2.", 0, {0.20f, 0, 0.42f, 0.35f, 0, 0.2f});
    w.play("a lead", Role::Lead, A, 3, 3, Read::Scale, softLead(1500), 1, hook, 0, {0.30f, 0, 0.36f, 0.25f, 0.15f});
    w.play("a ghost lead", Role::Lead, A, 0, 0, Read::Scale, bell(3, 2.4f, 0.4f), 1, hook, -3, {0.55f, 0, 0.35f});
    // B: piano house, sunrise.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour).drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareTight, "....x.......x...|....x..o....x..o", -4, {0, 0.25f}).drop = false;
    w.drum("b clap", Role::Snare, B, 1, 3, Clap, kTwoFour, -1, {0.08f, 0.25f});
    w.drum("b open", Role::Hat, B, 1, 3, HatO, kOff, 2.5f, {0, 0.05f, 0, 0.1f, 0, 0.1f}).drop = false;
    w.drum("b shaker", Role::Hat, B, 2, 3, Shaker, "xoXoxoXoxoXoxoXo", 1, {0, 0, 0, 0, 0, -0.35f});
    w.drum("b tamb", Role::Hat, B, 3, 3, Tamb, "..x...x...x...x.|..x...x...x.x.x.", 1, {0, 0.1f, 0, 0, 0, 0.4f});
    w.drum("b conga", Role::Perc, B, 2, 3, Conga, "..x..x....x..xo.|..x..x..o.x..x.x", 1, {0, 0.25f, 0, 0, 0, 0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, organBass(), 0, "1..1..1.8..1..5.|1..1..1.8..5.78.", 1, {0, 0, 0, 0.35f}).drop = false;
    Part& pn = w.play("b piano", Role::Chord, B, 1, 3, Read::Stab, piano(0.60f), 0, "x-.x-.x-..x-.x-.|x-.x-.x-.x-.x-x.", 3, {0.12f, 0.25f, 0, 0.22f});
    pn.notes = 5;
    w.play("b piano break", Role::Arp, B, 0, 0, Read::ChordTone, piano(0.42f), 0, "1-2-3-4-5-4-3-2-|1-3-4-5-6-5-4-3-", 2, {0.38f, 0.1f});
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(2100), 0, kHold, 1, {0.35f, 0, 0, 0.35f, 0.3f});
    w.play("b vox", Role::Lead, B, 2, 3, Read::Scale, voxChop(4.4f, 5.0f), 1, hook, 0, {0.32f, 0, 0.28f, 0.1f, 0.2f});
    w.play("b bell", Role::Lead, B, 3, 3, Read::Scale, bell(1, 1.0f, 0.5f), 2, hook, -7, {0.3f, 0, 0.2f, 0, 0, 0.3f});
    w.guns(fmPluck(0.42f, 0.10f, 3), "1.4.2.5.3.6.4.7.", 1, bell(1, 0.7f, 0.6f), "1.3.5.4.2.6.5.3.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.x.xx.", 4200, 0, 1);
    return w.s;
}

Song warped() {
    const char* hook = "1..1.2.1..3.2.1.|5..5.6.5..4.3.2.|2..2.3.2..4.3.2.|7-6-5-..4-3-2-..|1..1.2.1..3.2.1.|5..5.6.7..6.5.4.|6..6.5.4..3.4.5.|6---5---3---2---";
    Writer w("WARPED", 126, 53, {0, 1, 3, 5, 7, 8, 10}, 0.06f, {"Fm7", "Fm7", "Gbmaj7", "Ebm7", "Fm7", "Fm7", "Dbmaj7", "Gbmaj7"}, hook);
    // A: acid, molten.
    w.drum("a kick", Role::Kick, A, 1, 3, KickHard, kFour);
    w.drum("a clap", Role::Snare, A, 2, 3, ClapBig, kTwoFour, -2, {0.08f, 0.2f}).drop = false;
    w.drum("a open", Role::Hat, A, 1, 3, HatO, kOff, 2, {0, 0, 0, 0.1f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatD, "xoxoxoxoxoxoxoxr", -1, {0, 0, 0, 0, 0, 0.3f});
    w.drum("a cow", Role::Perc, A, 3, 3, Cowbell, "x..x..x...x.x...|x..x..x..x..x.x.", -2, {0, 0.2f, 0.2f, 0, 0, -0.4f});
    w.play("a acid", Role::Bass, A, 1, 4, Read::Root, acid(210, 0.88f, 3.3f), 1, "11'.1.118.1.12'.71|1'1.8.111.3'1.17.1", 2, {0.06f, 0.05f, 0.18f, 0.35f});
    w.play("a sub", Role::Bass, A, 1, 3, Read::Root, subBass(300), 0, "..1...1...1...1.", -1, {0, 0, 0, 0.6f});
    w.play("a stab", Role::Chord, A, 2, 3, Read::Stab, stab(1000, 2.6f), 0, "......x.........|......x..x......", 0, {0.25f, 0, 0.55f, 0.3f});
    w.play("a drone", Role::Pad, A, 0, 3, Read::Stab, pad(460, 0.8f), -1, kHold, 1, {0.4f, 0, 0, 0.6f, 0.5f}).notes = 3;
    w.play("a hoover", Role::Lead, A, 3, 3, Read::Scale, hoover(), 0, hook, -1, {0.22f, 0, 0.26f, 0.3f});
    w.play("a ghost", Role::Lead, A, 0, 0, Read::Scale, fmPluck(0.3f, 0.3f, 1), 1, hook, -2, {0.5f, 0, 0.45f});
    // B: a caravan at noon.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, "x...x...x...x...|x...x...x...x..o").drop = false;
    w.drum("b rim", Role::Snare, B, 1, 3, Rim, "....x..o....x...|....x..o..o.x..o", 2, {0, 0.3f, 0.1f, 0, 0, 0.1f});
    w.drum("b shaker", Role::Hat, B, 1, 3, Shaker, "oxXooxXooxXooxXo", 2, {0, 0, 0, 0, 0, -0.3f});
    w.drum("b dum", Role::Perc, B, 2, 3, TomL, "x..x....x.......|x..x....x..x....", 2, {0.1f, 0.25f, 0, 0, 0, -0.15f});
    w.drum("b tek", Role::Perc, B, 1, 3, Bongo, "..xo.xo..xo.xoxo|..xo.xoxr.xo.xox", 2, {0, 0.3f, 0, 0, 0, 0.35f});
    w.drum("b conga", Role::Perc, B, 3, 3, Conga, "x...o.x...x.o.x.", 1, {0, 0.25f, 0, 0, 0, -0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, organBass(), 0, "1..1....1..1.8..|1..1....5..7.8..", 1, {0, 0, 0, 0.3f}).drop = false;
    w.play("b oud", Role::Lead, B, 1, 3, Read::Scale, harp(1.0f, 0.75f), 0, hook, 2, {0.16f, 0.25f, 0.18f});
    w.play("b flute", Role::Lead, B, 3, 3, Read::Scale, flute(), 2, hook, -4, {0.42f, 0, 0.25f, 0, 0, 0.25f});
    w.play("b clav", Role::Chord, B, 2, 3, Read::Stab, clav(), 0, "..x..x....x..x..|..x..x..x...x.x.", 0, {0, 0.25f, 0.1f, 0.2f, 0, -0.3f}).notes = 3;
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(1500), 0, kHold, 0, {0.35f, 0, 0, 0.3f, 0.3f});
    w.play("b oud break", Role::Lead, B, 0, 0, Read::Scale, harp(1.8f, 0.6f), 0, hook, 1, {0.4f, 0.1f, 0.2f});
    w.guns(squareLead(0.5f, 2600), "1.3.1.4.2.3.1.5.", 1, clav(), "1.4.3.2.5.4.3.6.", 1);
    w.drop("x.x..x..x.x..x..|x.x..x..x.x.x.x.", 3600, 0, 1);
    return w.s;
}

Song deepCut() {
    const char* hook = "5-----3-....1-2-|3-----2-....1...|5-----7-....5-4-|5-------........|^1-----7-....5-3-|6-----5-....4-3-|5-----3-....2-1-|3---2---1---_7---";
    Writer w("DEEP CUT", 118, 50, {0, 2, 3, 5, 7, 9, 10}, 0.10f, {"Dm9", "Dm9", "Am7", "Am7", "Fmaj7", "G6", "Dm9", "Am7"}, hook);
    // A: dub, far below.
    w.drum("a kick", Role::Kick, A, 1, 3, KickSub, kFour, 0, {0.03f});
    w.drum("a clap", Role::Snare, A, 2, 3, Clap, "............x...", -2, {0.35f, 0.1f, 0.3f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "..x...x...x...xo", 1, {0.05f, 0, 0.1f, 0, 0, 0.2f});
    w.drum("a open", Role::Hat, A, 3, 3, HatO, "......x.......x.", 0, {0.1f, 0, 0, 0, 0, -0.2f});
    w.drum("a tick", Role::Perc, A, 2, 3, Wood, "...x.......x....|...x..x......x..", -1, {0.3f, 0, 0.6f, 0, 0, -0.4f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, subBass(360), 0, "1--...1-..1.....|1--...1-..5-..7-", 1, {0, 0, 0, 0.45f});
    w.play("a dub", Role::Chord, A, 1, 3, Read::Stab, stab(820, 2.8f), 0, "...x............|...x......x.....", 2, {0.35f, 0, 0.85f, 0.25f, 0.2f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(420, 1.2f), 0, kHold, 2, {0.5f, 0, 0, 0.5f, 0.6f});
    w.play("a sonar", Role::Arp, A, 0, 3, Read::ChordTone, bell(3, 3.0f, 0.3f), 2, "1...............|......3.........|..........5.....|..............2.", -1, {0.6f, 0, 0.5f, 0, 0, 0.4f});
    w.play("a whale", Role::Lead, A, 2, 3, Read::Scale, [] { Patch p = softLead(700); p.wave = Wave::Sine, p.glide = 0.22f, p.a = 0.09f, p.r = 0.5f, p.lfoPitch = 0.3f; return p; }(), 0, hook, 1, {0.55f, 0, 0.35f, 0.15f, 0.3f});
    // B: an island, late morning.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, "x...x...x...x...", -1).drop = false;
    w.drum("b snap", Role::Snare, B, 1, 3, Rim, "....x.......x...", 1, {0.1f, 0.3f});
    w.drum("b shaker", Role::Hat, B, 1, 3, Shaker, "x.Xox.Xox.Xox.Xo", 2, {0, 0, 0, 0, 0, 0.3f});
    w.drum("b conga", Role::Perc, B, 1, 3, Conga, "x..o..xx..x.o.x.|x..o..xx..x.xrx.", 2, {0, 0.25f, 0, 0, 0, -0.35f});
    w.drum("b bongo", Role::Perc, B, 2, 3, Bongo, "..x..x....x..x..|..x..x..r.x..xo.", 1, {0, 0.25f, 0, 0, 0, 0.4f});
    w.drum("b tamb", Role::Hat, B, 3, 3, Tamb, kOff, 0, {0, 0.1f, 0, 0, 0, -0.2f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, organBass(), 0, "1-.1..5.1-.1..8.|1-.1..5.1-.7..5.", 0, {0, 0, 0, 0.3f}).drop = false;
    w.play("b pan", Role::Lead, B, 1, 3, Read::Scale, bell(4, 1.5f, 0.55f), 1, hook, 2, {0.24f, 0.15f, 0.25f});
    w.play("b marimba", Role::Arp, B, 2, 3, Read::ChordTone, bell(1, 0.7f, 0.5f), 1, "1.3.2.4.3.5.4.3.|1.3.2.4.5.4.3.2.", 1, {0.16f, 0.2f, 0.15f, 0, 0, 0.35f});
    w.play("b guitar", Role::Chord, B, 1, 3, Read::Stab, harp(0.9f, 0.7f), 0, "..x..x.x..x..x..|..x..x.x..x.x.x.", 1, {0.08f, 0.3f, 0, 0.1f, 0.3f, -0.3f});
    w.play("b rhodes", Role::Pad, B, 0, 3, Read::Stab, rhodes(), 0, "x-------x-------", 4, {0.25f, 0, 0, 0.2f, 0.5f});
    w.play("b pan break", Role::Lead, B, 0, 0, Read::Scale, bell(4, 2.2f, 0.45f), 1, hook, 1, {0.45f, 0, 0.3f});
    w.guns(fmPluck(0.30f, 0.18f, 2), "1.3.5.4.2.4.6.5.", 1, bell(4, 0.6f, 0.6f), "1.2.4.3.5.4.6.4.", 1);
    w.drop("x..x..x...x..x..|x..x..x...x.x.x.", 3000, 0, 1);
    return w.s;
}

Song lockedGroove() {
    const char* hook = "1..1..2.1..5.4.2|1..1..2.1..5.4.2|1..1..2.1..7.6.5|4-..3-..2-..1-..|1..1..2.1..5.4.2|1..1..2.1..5.4.2|^1..^1..7.5..4.3.2|2---3---2---1---";
    Writer w("LOCKED GROOVE", 132, 52, {0, 1, 3, 5, 7, 8, 10}, 0, {"Em7", "Em7", "Em7", "Fmaj7", "Em7", "Em7", "G", "Fmaj7"}, hook);
    // A: the factory floor.
    w.drum("a kick", Role::Kick, A, 1, 3, KickHard, kFour, 1);
    w.drum("a clap", Role::Snare, A, 2, 3, ClapBig, kTwoFour, -1, {0.06f, 0.25f}).drop = false;
    w.drum("a ride", Role::Hat, A, 2, 3, Ride, kOff, 2, {0, 0.05f, 0, 0.15f, 0, 0.2f}).drop = false;
    w.drum("a hats", Role::Hat, A, 1, 3, HatD, "x.xxx.xxx.xxx.xx", -1, {0, 0, 0, 0, 0, -0.25f});
    w.drum("a clang", Role::Perc, A, 1, 3, Cowbell, "x..x..x.x..x.x..", -1, {0.05f, 0.25f, 0.15f, 0, 0, 0.35f}).oct = -5;
    w.drum("a tomroll", Role::Perc, A, 2, 3, TomM, "..xx..x...xx..xo", 1, {0, 0.25f, 0, 0, 0, -0.3f});
    w.drum("a hits", Role::Perc, A, 3, 3, Wood, "xo.xo.xoxo.xo.xo", 0, {0, 0.15f, 0.12f, 0, 0, 0.5f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, rollBass(190, 2.2f, 0.85f), 0, ".1.1.11..1.1.112", 0, {0, 0, 0, 0.6f});
    w.play("a siren", Role::Lead, A, 3, 3, Read::Scale, hoover(), 0, hook, 0, {0.16f, 0.05f, 0.18f, 0.35f});
    w.play("a rave", Role::Chord, A, 2, 3, Read::Stab, stab(2400, 1.8f), 0, "x..x..x.........|x..x..x...x.x...", 1, {0.18f, 0, 0.25f, 0.3f});
    w.play("a hum", Role::Pad, A, 0, 3, Read::Stab, reese(380), 0, kHold, -2, {0.3f, 0, 0, 0.6f, 0.3f}).notes = 2;
    w.play("a ghost", Role::Lead, A, 0, 0, Read::Scale, stab(1400, 2), 0, hook, 0, {0.45f, 0, 0.5f});
    // B: the blueprint: clicks and glass.
    w.drum("b kick", Role::Kick, B, 1, 3, KickElectro, "x...x...x...x...", -1).drop = false;
    w.drum("b snap", Role::Snare, B, 1, 3, Rim, "....x.......x...|....x.......x.o.", 2, {0, 0.35f});
    w.drum("b tick", Role::Hat, B, 1, 3, Tick2, "xoxxoxoxxoxoxxox|xoxxoxoxxrxoxxrx", 3, {0, 0.05f, 0, 0, 0, 0.45f});
    w.drum("b hat", Role::Hat, B, 2, 3, HatC, kOff, 1, {0, 0.1f, 0, 0, 0, -0.2f});
    w.drum("b blip", Role::Perc, B, 2, 3, Blip, "...x..x...o..x..|...x..x..x...r..", 0, {0.12f, 0, 0.35f, 0, 0, -0.45f});
    w.drum("b clave", Role::Perc, B, 1, 3, Clave, "x..x...x..x.x...", -1, {0.12f, 0.1f, 0.12f, 0, 0, 0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(520), 0, "1.....1..1....1.|1.....1..1..5.7.", 1, {0, 0, 0, 0.4f}).drop = false;
    w.play("b glass", Role::Lead, B, 1, 3, Read::Scale, bell(3, 0.8f, 0.55f), 1, hook, 0, {0.25f, 0.1f, 0.25f});
    w.play("b dots", Role::Arp, B, 2, 3, Read::ChordTone, fmPluck(0.5f, 0.06f, 4), 1, "1.3.....4.2.....|..5...3...1...4.", 1, {0.2f, 0, 0.4f, 0, 0, -0.35f});
    w.play("b chords", Role::Chord, B, 3, 3, Read::Stab, clav(), 0, "..x..x....x..x..", 1, {0, 0.25f, 0.1f, 0.2f});
    w.play("b air", Role::Pad, B, 0, 3, Read::Stab, glassPad(), 0, kHold, 0, {0.4f, 0, 0, 0.3f, 0.4f});
    w.play("b glass break", Role::Lead, B, 0, 0, Read::Scale, bell(3, 2.0f, 0.5f), 1, hook, 0, {0.5f, 0, 0.4f});
    w.guns(squareLead(0.3f, 3000), "1.1.3.1.1.4.1.2.", 1, bell(3, 0.5f, 0.6f), "1.5.2.6.3.5.4.6.", 1);
    w.drop("x..x..x.x..x..x.", 4600, 0, 1);
    return w.s;
}

Song whiteLabel() {
    const char* hook = "5--.5.7.5--.3.4.|5--.5.4.3--.1.3.|4--.4.5.4--.2.3.|4--.3.2.1--.3.5.|^1--.^1.7.5--.3.5.|6--.6.5.4--.3.4.|5--.5.6.5--.4.2.|2-.4-.5-.#7----.";
    Writer w("WHITE LABEL", 124, 55, {0, 2, 3, 5, 7, 8, 10}, 0.08f, {"Gm7", "C7", "Fmaj7", "Bbmaj7", "Ebmaj7", "Cm7", "D7sus4", "D7"}, hook);
    // A: the ballroom, lights low.
    w.drum("a kick", Role::Kick, A, 1, 3, KickHouse, kFour, 0.5f);
    w.drum("a snare", Role::Snare, A, 1, 3, SnareFat, kTwoFour, -2, {0.06f, 0.25f}).drop = false;
    w.drum("a open", Role::Hat, A, 1, 3, HatO, kOff, 2.5f, {0, 0.05f, 0, 0.1f, 0, 0.15f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "x.xox.xox.xox.xx", 0, {0, 0.05f, 0, 0, 0, -0.2f});
    w.drum("a tamb", Role::Hat, A, 3, 3, Tamb, "x.xxx.xxx.xxx.xx", -1, {0, 0.1f, 0, 0, 0, 0.4f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, rollBass(420, 2.0f, 0.35f), 0, "1.8.1.8.1.8.1.8.|1.8.1.8.1.8.5.7.", 0, {0, 0, 0, 0.3f});
    w.play("a clav", Role::Chord, A, 2, 3, Read::Stab, clav(), 0, "..xx..x..xx..x..|..xx..x..xx.x.x.", 1, {0, 0.25f, 0.12f, 0.1f, 0.2f, -0.35f}).notes = 3;
    w.play("a strings", Role::Pad, A, 0, 3, Read::Stab, strings(2600), 1, "x-----------x---", 1, {0.3f, 0, 0, 0.25f, 0.4f});
    w.play("a arp", Role::Arp, A, 1, 3, Read::ChordTone, pluck(700, 2.8f, 0.10f), 1, "1.2.3.4.5.4.3.2.", 0, {0.14f, 0, 0.32f, 0.3f, 0, 0.3f});
    w.play("a brass", Role::Lead, A, 3, 3, Read::Scale, brass(1700), 1, hook, 0, {0.2f, 0.15f, 0.16f, 0.1f});
    w.play("a ghost", Role::Lead, A, 0, 0, Read::Scale, rhodes(), 1, hook, 0, {0.4f, 0, 0.25f, 0, 0.4f});
    // B: a rooftop, afternoon.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour).drop = false;
    w.drum("b clap", Role::Snare, B, 1, 3, ClapBig, kTwoFour, 0, {0.05f, 0.25f});
    w.drum("b hats", Role::Hat, B, 1, 3, HatD, "o.X.o.X.o.X.o.Xo", 2, {0, 0, 0, 0.15f, 0, 0.15f}).drop = false;
    w.drum("b shaker", Role::Hat, B, 2, 3, Shaker, "xoXoxoXoxoXoxoXo", 1, {0, 0, 0, 0, 0, -0.4f});
    w.drum("b conga", Role::Perc, B, 2, 3, Conga, "x..x..o.x..x.ox.", 1, {0, 0.25f, 0, 0, 0, 0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, slapBass(), 0, "1..1.8.1..1.78..|1..1.8.1..5.7.8.", 2, {0, 0.06f, 0, 0.25f}).drop = false;
    Part& fl = w.play("b loop", Role::Chord, B, 1, 3, Read::Stab, [] { Patch p = supersaw(1200, 1.0f); p.lfoBeats = 16, p.lfoCut = 1.6f, p.res = 0.35f, p.filt = Filt::Low24; return p; }(), 0,
                      "x--.x--.x-.x--..|x--.x--.x-.x-.x.", 1, {0.08f, 0.1f, 0, 0.62f, 0.5f});
    fl.notes = 5;
    w.play("b keys", Role::Pad, B, 0, 3, Read::Stab, rhodes(), 0, "x-------x-------", 4, {0.25f, 0, 0, 0.35f, 0.5f});
    w.play("b vox", Role::Lead, B, 2, 3, Read::Scale, voxChop(0, 0.6f, 0.08f), 1, hook, 0, {0.25f, 0, 0.25f, 0.15f, 0.3f});
    w.play("b guitar", Role::Arp, B, 3, 3, Read::ChordTone, harp(0.4f, 0.9f), 1, "..1.2..3..1.2.3.", 0, {0, 0.25f, 0.1f, 0.1f, 0.2f, -0.4f});
    w.play("b vox break", Role::Lead, B, 0, 0, Read::Scale, voxChop(4, 5, 0.1f), 1, hook, 0, {0.5f, 0, 0.3f});
    w.guns(clav(), "1.3.4.3.5.4.3.2.", 1, bell(3, 0.4f, 0.5f), "1.4.3.5.2.6.4.5.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x..xxx.", 4400, 0, 1);
    return w.s;
}

Song dubplate() {
    const char* hook = "5---..3-5---..3-|4---3---1-------|3---..3-4---..5-|4-------2-------|5---..3-5---..7-|^1---7---5-------|6---5---3---..5-|5-------#7---2---";
    Writer w("DUBPLATE", 140, 48, {0, 2, 3, 5, 7, 8, 10}, 0.10f, {"Cm", "Cm", "Abmaj7", "Bb", "Cm", "Fm7", "Abmaj7", "G7"}, hook);
    // A: half time, heavy air.
    w.drum("a kick", Role::Kick, A, 1, 3, KickSub, "x.........x.....|x..x......x.....", 1);
    w.drum("a snare", Role::Snare, A, 1, 3, SnareFat, "........X.......", 1, {0.14f, 0.3f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "x.x.x.xrx.x.x.x.|x.x.xrx.x.x.x.xr", 1, {0, 0.05f, 0, 0, 0, 0.25f});
    w.drum("a open", Role::Hat, A, 2, 3, HatO, "......x.......x.", 0, {0.05f, 0, 0, 0, 0, -0.2f});
    w.drum("a rim", Role::Perc, A, 2, 3, Rim, "...x..x....x..x.|...x.x.....x...x", 0, {0.18f, 0, 0.4f, 0, 0, -0.4f});
    w.drum("a tom", Role::Perc, A, 3, 3, TomL, "............x.x.|..........x.xxx.", 2, {0.15f, 0.2f});
    w.play("a wob", Role::Bass, A, 1, 3, Read::Root, wobble(0.5f, 2.2f), 0, "1-------..1-1---|1-----8-..5-7---", 1, {0.02f, 0.05f, 0, 0.45f});
    w.play("a growl", Role::Bass, A, 3, 4, Read::Root, growl(), 1, "....1-1-....8-5-|....1-1-....7-3-", -2, {0.04f, 0.1f, 0, 0.3f, 0.3f});
    w.play("a skank", Role::Chord, A, 1, 3, Read::Stab, stab(1700, 2.0f), 0, "....x.......x...|....x..x....x...", 0, {0.18f, 0, 0.6f, 0.1f, 0, 0.2f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(500, 0.8f), 0, kHold, 0, {0.45f, 0, 0, 0.3f, 0.5f});
    w.play("a siren", Role::Lead, A, 2, 3, Read::Scale, [] { Patch p = squareLead(0.5f, 1900); p.glide = 0.12f, p.lfoHz = 6.5f, p.lfoPitch = 0.35f, p.r = 0.2f; return p; }(), 1, hook, -1, {0.32f, 0, 0.45f, 0.1f});
    // B: rain on wide leaves.
    w.drum("b kick", Role::Kick, B, 1, 3, KickDnb, "x.........x.....|x.....x...x.....").drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareDnb, "....x..o.o..x...|....x..o.o..x..o", -2, {0.04f, 0.25f}).drop = false;
    w.drum("b hats", Role::Hat, B, 1, 3, HatC, "x.xox.xxx.xox.xx", 1, {0, 0.05f, 0, 0, 0, 0.2f}).drop = false;
    w.drum("b shaker", Role::Hat, B, 2, 3, Shaker, "xoXoxoXoxoXoxoXo", 1, {0, 0, 0, 0, 0, -0.35f});
    w.drum("b wood", Role::Perc, B, 1, 3, Wood, "x.....x..x......|..x..x......x...", 0, {0.25f, 0, 0.35f, 0, 0, 0.45f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(480), 0, "1---..1-..8-..5-|1---..1-..7-..5-", 1, {0, 0, 0, 0.35f}).drop = false;
    w.play("b rhodes", Role::Chord, B, 0, 3, Read::Stab, rhodes(), 0, "x-----x---x-----", 3, {0.22f, 0, 0.1f, 0.2f, 0.5f});
    w.play("b flute", Role::Lead, B, 1, 3, Read::Scale, flute(), 1, hook, 1, {0.36f, 0, 0.28f});
    w.play("b harp", Role::Arp, B, 2, 3, Read::ChordTone, harp(1.6f, 0.6f), 1, "1.2.3.4.5.6.7.8.|8.7.6.5.4.3.2.1.", 0, {0.3f, 0, 0.2f, 0.1f, 0, 0.3f});
    w.play("b mist", Role::Pad, B, 0, 3, Read::Stab, glassPad(), 0, kHold, -1, {0.45f, 0, 0, 0.2f, 0.5f});
    w.guns(squareLead(0.4f, 2400), "1.3.5.3.1.4.6.4.", 1, harp(0.6f, 0.75f), "1.3.2.4.3.5.4.6.", 1);
    w.drop("x.....x...x.x...|x.....x...x.x.x.", 4200, 0, 1);
    return w.s;
}

Song pictureDisc() {
    const char* hook = "6.6.6.5.6.^1.6.5.|5.5.5.3.5.6.5.3.|3.3.3.2.3.5.3.2.|1---..1.2.3.5-..|6.6.6.5.6.^1.^2.^3.|^2.^2.^1.6.5.6.^1.^2.|^1---..6.5---..3.|5---3---2---1---";
    Writer w("PICTURE DISC", 128, 53, {0, 2, 4, 5, 7, 9, 11}, 0.02f, {"Bbmaj7", "C", "Am7", "Dm7", "Bbmaj7", "C", "F", "C7sus4"}, hook);
    // A: the arcade after closing time.
    w.drum("a kick", Role::Kick, A, 1, 3, KickElectro, "x...x...x...x...|x...x...x...x.x.");
    w.drum("a snare", Role::Snare, A, 1, 3, SnareTight, kTwoFour, 0, {0.05f, 0.3f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "xoxoxoxoxoxoxoxr", 1, {0, 0, 0, 0, 0, -0.25f});
    w.drum("a open", Role::Hat, A, 2, 3, HatO, kOff, 1, {0, 0, 0, 0.1f, 0, 0.2f});
    w.drum("a zap", Role::Perc, A, 3, 3, Zap, "......x.......x.|......x...x...r.", -1, {0.1f, 0, 0.3f, 0, 0, 0.4f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, [] { Patch p = squareLead(0.5f, 900); p.sub = 0.7f, p.envAmt = 1.6f, p.lfoPitch = 0; return p; }(), 0, "1.18.18.1.18.181|1.18.18.1.15.578", 1, {0, 0, 0, 0.35f});
    w.play("a chip", Role::Arp, A, 1, 3, Read::ChordTone, chip(0.25f), 1, "1234123412341234", -1, {0.08f, 0, 0.18f, 0.3f, 0, 0.35f});
    w.play("a stab", Role::Chord, A, 2, 3, Read::Stab, stab(2100, 1.6f), 0, "x..x..x..x..x...", 0, {0.14f, 0, 0.2f, 0.35f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(900, 0.4f), 0, kHold, 0, {0.3f, 0, 0, 0.5f, 0.5f});
    w.play("a lead", Role::Lead, A, 2, 3, Read::Scale, squareLead(0.5f, 4600), 1, hook, 0, {0.14f, 0, 0.24f, 0.1f});
    w.play("a ghost", Role::Lead, A, 0, 0, Read::Scale, chip(0.5f), 1, hook, 0, {0.4f, 0, 0.4f});
    // B: sugar.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, "x..x..x...x..x..|x..x..x...x.x...").drop = false;
    w.drum("b snap", Role::Snare, B, 1, 3, ClapBig, "........x.......|........x.....o.", 0, {0.1f, 0.3f});
    w.drum("b hats", Role::Hat, B, 1, 3, HatC, "x.xxx.xxx.xrx.xx", 1, {0, 0, 0, 0, 0, 0.2f});
    w.drum("b tamb", Role::Hat, B, 2, 3, Tamb, "....x.......x...", 1, {0, 0.1f, 0, 0, 0, -0.3f});
    w.drum("b bongo", Role::Perc, B, 2, 3, Bongo, "x..x.x..x.x..x..", 0, {0, 0.25f, 0, 0, 0, 0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(700), 0, "1--1--1---1--1--|1--1--1---5-7-8-", 1, {0, 0, 0, 0.4f}).drop = false;
    w.play("b saws", Role::Chord, B, 1, 3, Read::Stab, supersaw(3200, 1.3f), 0, "x--x--x---x--x--|x--x--x---x-x-x-", 1, {0.2f, 0, 0, 0.6f, 0.3f}).notes = 5;
    w.play("b bells", Role::Lead, B, 1, 3, Read::Scale, bell(0, 1.0f, 0.45f), 1, hook, 0, {0.24f, 0, 0.2f});
    w.play("b vox", Role::Lead, B, 3, 3, Read::Scale, voxChop(2, 0, 0.04f), 1, hook, -2, {0.25f, 0, 0.24f, 0.1f, 0.3f});
    w.play("b box", Role::Arp, B, 2, 3, Read::ChordTone, bell(3, 0.9f, 0.5f), 2, "1.3.2.4.3.5.4.6.", 0, {0.25f, 0, 0.2f, 0, 0, -0.35f});
    w.play("b sky", Role::Pad, B, 0, 3, Read::Stab, strings(2800), 0, kHold, -1, {0.35f, 0, 0, 0.45f, 0.4f});
    w.play("b box break", Role::Lead, B, 0, 0, Read::Scale, bell(0, 2.0f, 0.4f), 1, hook, 0, {0.45f, 0, 0.3f});
    w.guns(chip(0.125f), "1.3.5.7.5.3.4.6.", 1, bell(0, 0.5f, 0.5f), "1.2.3.5.4.6.5.3.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.x.x.x", 5600, 0, 1);
    return w.s;
}

Song acetate() {
    const char* hook = "5-------....4-5-|7-----5-....3-4-|5-------....6-5-|3-------........|5-------....7-^1-|^2-----^1-....7-5-|4---5---4---2---|3---2---1---_7---";
    Writer w("ACETATE", 172, 59, {0, 2, 3, 5, 7, 8, 10}, 0.05f, {"Bm7", "Bm7", "Gmaj7", "Gmaj7", "Dadd9", "Dadd9", "A", "F#m7"}, hook);
    // A: under the aurora.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDnb, "x.........x.....|x.........x..x..", 1);
    w.drum("a snare", Role::Snare, A, 1, 3, SnareDnb, "....X.......X...|....X..o.o..X..o", 1, {0.05f, 0.22f});
    w.drum("a hats", Role::Hat, A, 1, 3, HatC, "x.x.x.xox.x.x.xo", 1, {0, 0.05f, 0, 0, 0, 0.2f});
    w.drum("a ride", Role::Hat, A, 3, 3, Ride, "x...x...x...x...", 1, {0, 0.05f, 0, 0, 0, -0.25f}).drop = false;
    w.drum("a shuffle", Role::Hat, A, 2, 3, HatD, "..o..o....o..o..", -2, {0, 0.1f, 0, 0, 0, -0.35f});
    w.play("a reese", Role::Bass, A, 1, 3, Read::Root, reese(460, 8), 0, "1-------..1-----|1-----..5---7---", 1, {0, 0, 0, 0.4f, 0.1f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(760, 0.8f), 0, "x---------------|----------------", 1, {0.5f, 0, 0, 0.25f, 0.6f});
    w.play("a harp", Role::Arp, A, 1, 3, Read::ChordTone, harp(1.8f, 0.55f), 1, "1.2.3.4.5.4.3.2.|1.3.4.5.6.5.4.3.", 0, {0.32f, 0, 0.3f, 0, 0, 0.3f});
    w.play("a choir", Role::Lead, A, 2, 3, Read::Scale, choir(3, 0), 0, hook, 0, {0.5f, 0, 0.2f, 0.1f, 0.4f});
    w.play("a lead", Role::Lead, A, 3, 3, Read::Scale, softLead(1900), 1, hook, -2, {0.35f, 0, 0.35f, 0.1f});
    w.play("a ghost", Role::Lead, A, 0, 0, Read::Scale, bell(3, 3.2f, 0.4f), 1, hook, 0, {0.6f, 0, 0.4f});
    // B: white, and very quiet at the edges.
    w.drum("b kick", Role::Kick, B, 1, 3, KickDnb, "x.....x...x.....|x..x......x.....").drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareTight, "....x..o....x.o.|....x..o.o..x...", 0, {0.08f, 0.3f}).drop = false;
    w.drum("b brush", Role::Hat, B, 1, 3, Shaker, "x.xox.xox.xox.xo", 2, {0, 0.05f, 0, 0, 0, -0.3f});
    w.drum("b hat", Role::Hat, B, 2, 3, HatC, kOff, 0, {0, 0.05f, 0, 0, 0, 0.3f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(420), 0, "1-----1-..5-----|1-----1-..7-5---", 1, {0, 0, 0, 0.3f}).drop = false;
    w.play("b piano", Role::Chord, B, 1, 3, Read::Stab, piano(0.45f), 0, "x-----x---x-----|x-----x---x---x-", 2, {0.25f, 0.1f, 0.1f, 0.1f});
    w.play("b harp", Role::Lead, B, 1, 3, Read::Scale, harp(2.8f, 0.7f), 1, hook, 2, {0.36f, 0, 0.3f});
    w.play("b glass", Role::Arp, B, 2, 3, Read::ChordTone, bell(3, 1.4f, 0.45f), 2, "1...3...2...4...|3...5...4...2...", -1, {0.45f, 0, 0.3f, 0, 0, -0.35f});
    w.play("b strings", Role::Pad, B, 0, 3, Read::Stab, strings(2000), 0, "x---------------|----------------", 1, {0.4f, 0, 0, 0.2f, 0.4f});
    w.play("b harp break", Role::Lead, B, 0, 0, Read::Scale, harp(3.6f, 0.55f), 1, hook, 1, {0.55f, 0, 0.3f});
    w.guns(fmPluck(0.36f, 0.09f, 3.5f), "1.3.5.6.4.5.7.5.", 1, harp(0.5f, 0.8f), "1.4.2.5.3.6.4.7.", 1);
    w.drop("x-----x---x-----|x-----x---x-x-x-", 4800, 0, 1);
    return w.s;
}

Song goldenRecord() {
    const char* hook = "5--5--5-4-3-4-..|3--3--3-2-1-2-..|5--5--7-5-4-3-..|4--4--2-----.1.2|5--5--5-7-^1-7-..|6--6--5-4-3-4-..|6--6--^1-7-6-5-..|5-------4---2---";
    Writer w("GOLDEN RECORD", 134, 49, {0, 2, 3, 5, 7, 8, 10}, 0, {"C#m", "A", "E", "B", "C#m", "Amaj7", "F#m7", "G#7sus4"}, hook);
    // A: trance between the stars.
    w.drum("a kick", Role::Kick, A, 1, 3, KickDeep, kFour, 0.5f);
    w.drum("a clap", Role::Snare, A, 2, 3, ClapBig, kTwoFour, -1, {0.12f, 0.2f}).drop = false;
    w.drum("a open", Role::Hat, A, 1, 3, HatO, kOff, 2, {0, 0, 0, 0.1f, 0, 0.1f});
    w.drum("a hats", Role::Hat, A, 2, 3, HatC, "xoxoxoxoxoxoxoxo", 0, {0, 0.05f, 0, 0, 0, -0.3f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, rollBass(300, 2.2f, 0.4f), 0, "..11..11..11..11|..11..11..11..18", 0, {0, 0, 0, 0.5f});
    w.play("a gate", Role::Chord, A, 2, 3, Read::Stab, supersaw(2200, 1.4f), 0, "x.xxx.xxx.xxx.xx", -1, {0.24f, 0, 0.12f, 0.5f, 0.3f});
    w.play("a arp", Role::Arp, A, 1, 3, Read::ChordTone, pluck(900, 2.8f, 0.11f), 1, "1324354613243546", 0, {0.24f, 0, 0.35f, 0.35f, 0, 0.25f});
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(800, 0.9f), 0, kHold, 1, {0.5f, 0, 0, 0.45f, 0.5f});
    w.play("a lead", Role::Lead, A, 3, 3, Read::Scale, bigLead(3400), 1, hook, 0, {0.32f, 0, 0.32f, 0.25f, 0.2f});
    w.play("a ghost", Role::Lead, A, 0, 0, Read::Scale, bell(0, 2.8f, 0.4f), 1, hook, 0, {0.55f, 0, 0.4f});
    // B: inside the sun.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour, 0.5f).drop = false;
    w.drum("b snare", Role::Snare, B, 1, 3, SnareFat, kTwoFour, 0, {0.2f, 0.2f});
    w.drum("b timpani", Role::Perc, B, 1, 3, TomL, "x.....x...x.....|x.....x...x.x.xr", 4, {0.3f, 0.2f});
    w.drum("b hats", Role::Hat, B, 2, 3, HatO, kOff, 1, {0.05f, 0, 0, 0.1f}).drop = false;
    w.drum("b tamb", Role::Hat, B, 2, 3, Tamb, "x.x.x.x.x.x.x.x.", 1, {0, 0.1f, 0, 0, 0, 0.35f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(640), 0, "1---1---1---1---|1---1---5---7---", 0, {0, 0, 0, 0.35f}).drop = false;
    w.play("b choir", Role::Pad, B, 0, 3, Read::Stab, choir(0, 5), 0, kHold, 5, {0.45f, 0, 0, 0.2f, 0.4f});
    w.play("b brass", Role::Chord, B, 2, 3, Read::Stab, brass(1500), 0, "x-----x---x-----|x-----x---x-x-x-", 0, {0.25f, 0.1f, 0, 0.2f});
    w.play("b horn", Role::Lead, B, 1, 3, Read::Scale, brass(1900), 1, hook, 0, {0.32f, 0, 0.18f, 0.1f});
    w.play("b piano", Role::Arp, B, 1, 3, Read::ChordTone, piano(0.55f), 1, "1.3.5.3.4.6.5.3.", 1, {0.25f, 0.1f, 0.1f, 0.1f, 0, -0.3f});
    w.play("b choir break", Role::Lead, B, 0, 0, Read::Scale, choir(4, 0), 1, hook, 1, {0.6f, 0, 0.2f});
    w.guns(pluck(1200, 2.4f, 0.09f), "1.3.5.7.6.4.5.3.", 1, bell(0, 0.6f, 0.5f), "1.3.4.6.5.7.6.4.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.xx.xx", 5200, 0, 1);
    return w.s;
}

Song runOut() {
    const char* hook = "5..5..4...3.4...|5..4..3.....2.3.|7..7..5...4.5...|2..2..2---..3.4.|5..5..4...3.4...|^1..7..6---..5.6.|7..^1..^2...^1.7...|#7-------....5.7.";
    Writer w("RUN-OUT", 138, 57, {0, 2, 3, 5, 7, 8, 10}, 0.02f, {"Am", "Fmaj7", "C", "G", "Am", "Fmaj7", "G", "E7"}, hook);
    // A: the void. What the first record was, with most of it missing.
    w.drum("a kick", Role::Kick, A, 1, 3, KickHard, kFour, 0.5f);
    w.drum("a clap", Role::Snare, A, 2, 3, ClapBig, kTwoFour, 0, {0.3f, 0.2f}).drop = false;
    w.drum("a hats", Role::Hat, A, 2, 3, HatD, "..x...x...x...xr", 1, {0.05f, 0, 0, 0, 0, 0.2f});
    w.drum("a rim", Role::Perc, A, 1, 3, Rim, "...x..x....x..x.", 0, {0.35f, 0, 0.5f, 0, 0, 0.35f});
    w.drum("a boom", Role::Perc, A, 1, 3, TomL, "x...............|................", 5, {0.6f, 0.2f});
    w.play("a bass", Role::Bass, A, 1, 3, Read::Root, reese(300, 16), 0, ".1.1.11..1.1.118", 0, {0, 0, 0, 0.6f});
    w.play("a hole", Role::Pad, A, 0, 3, Read::Stab, air(1400), 1, kHold, 0, {0.6f, 0, 0, 0.3f}).notes = 3;
    w.play("a pad", Role::Pad, A, 0, 3, Read::Stab, pad(420, 1.4f), 0, kHold, 1, {0.55f, 0, 0, 0.55f, 0.5f});
    w.play("a arp", Role::Arp, A, 2, 3, Read::ChordTone, pluck(560, 3.2f, 0.12f), 1, "1.3.4.3.2.4.5.3.", 0, {0.3f, 0, 0.5f, 0.35f, 0, -0.2f});
    w.play("a lead", Role::Lead, A, 3, 3, Read::Scale, softLead(1700), 1, hook, 0, {0.4f, 0, 0.4f, 0.25f});
    w.play("a ghost", Role::Lead, A, 0, 1, Read::Scale, bell(3, 3.6f, 0.35f), 1, hook, -2, {0.7f, 0, 0.45f}).drop = false;
    // B: the blank page.
    w.drum("b kick", Role::Kick, B, 1, 3, KickHouse, kFour).drop = false;
    w.drum("b clap", Role::Snare, B, 2, 3, Clap, kTwoFour, 0, {0.25f, 0.25f});
    w.drum("b shaker", Role::Hat, B, 2, 3, Shaker, "xoXoxoXoxoXoxoXo", 1, {0, 0, 0, 0, 0, -0.3f});
    w.drum("b tick", Role::Hat, B, 1, 3, Tick2, "x...x..x..x.x...", 2, {0.2f, 0, 0.2f, 0, 0, 0.4f});
    w.play("b bass", Role::Bass, B, 1, 3, Read::Root, subBass(460), 0, "1--1--1.8--1--5-", 0, {0, 0, 0, 0.4f}).drop = false;
    w.play("b piano", Role::Lead, B, 0, 3, Read::Scale, piano(0.5f), 1, hook, 3, {0.35f, 0.1f, 0.15f});
    w.play("b left", Role::Arp, B, 1, 3, Read::ChordTone, piano(0.38f), 0, "1-3-4-3-2-3-4-3-", 1, {0.3f, 0.1f, 0, 0.1f, 0, -0.2f});
    w.play("b strings", Role::Pad, B, 1, 3, Read::Stab, strings(1900), 0, kHold, 1, {0.45f, 0, 0, 0.3f, 0.4f});
    w.play("b choir", Role::Pad, B, 3, 3, Read::Stab, choir(4, 0), 0, kHold, 4, {0.5f, 0, 0, 0.25f, 0.4f});
    w.guns(fmPluck(0.42f, 0.10f, 3), "1.4.2.5.3.6.4.7.", 1, piano(0.6f), "1.3.5.4.2.6.5.3.", 1);
    w.drop("x..x..x..x..x.x.|x..x..x..x.x.xx.", 5200, 0, 1);
    return w.s;
}

Song g_songs[kSongs];
bool g_made = false;

}  // namespace

const Song& song(int i) {
    if (!g_made) {
        g_songs[1] = firstPress(), g_songs[2] = warped(), g_songs[3] = deepCut(), g_songs[4] = lockedGroove(), g_songs[5] = whiteLabel();
        g_songs[6] = dubplate(), g_songs[7] = pictureDisc(), g_songs[8] = acetate(), g_songs[9] = goldenRecord(), g_songs[10] = runOut();
        g_songs[0] = g_songs[1];
        g_made = true;
    }
    return g_songs[clampv(i, 0, kSongs - 1)];
}

}  // namespace rv::snd
