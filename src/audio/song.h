#pragma once
// The ten records as scores. A part is a sound, a pattern written as text, and when it plays: on which side, from which
// intensity to which. Patterns have one sign a sixteenth ('|' and spaces are for the eye):
//   drums   x hit, X accent, o ghost, r two quick ones, . rest
//   notes   1..7 a step of the scale (or of the chord, or above its root), ^ the next one an octave up, _ down, # b sharp, flat;
//           - holds the note on, ' an accent, , soft
//   chords  x plays the bar's chord, - holds it
#include <string>
#include <vector>

#include "audio/shots.h"
#include "audio/voice.h"
#include "core/band.h"

namespace rv::snd {

enum class Role : u8 { Kick, Snare, Hat, Perc, Bass, Chord, Pad, Arp, Lead, Gun, Needle, Fx, Count };
enum class Read : u8 { Drum, Scale, ChordTone, Root, Stab };

// Intensities: 0 a break, 1 opening, 2 groove, 3 peak, 4 the drop (both sides at once).
struct Part {
    const char* name = "";
    Role role = Role::Lead;
    int side = 0;               // 0 A, 1 B, 2 both
    int lo = 1, hi = 4;
    bool drop = true;           // it plays in the drop
    Read read = Read::Scale;
    int shot = -1;              // drums
    Patch patch;
    int oct = 0;                // octaves from the reader's middle
    float db = 0;               // against its role's level
    float pan = 0, hall = 0, room = 0, echo = 0, chorus = 0;
    float duck = 0;             // how far the kick pushes it down
    float gate = 0.9f;          // of a step, for notes not held
    int notes = 4;              // of a chord
    const char* pat = "";
    const char* pat4 = nullptr; // another pattern for the drop
    int riff = -1;              // one of the player's own band (kRiffs): it plays while the ship carries its cut
    const char* more[2] = {};   // its second and third level, when they are not the table's
};

struct Step {
    int at = 0, len = 1;        // sixteenths
    i8 note = 0;                // the sign's value
    i8 alter = 0;               // semitones
    i8 oct = 0;
    u8 kind = 0;                // drums: 0 hit, 1 accent, 2 ghost, 3 double
    float vel = 1;
};

struct ChordDef { int root = 0; int iv[6]; int n = 0; int bass = -1; };

// What goes between the eighths of a tune when a thumb doubles the shots: a note of the chord a third or more below its neighbours; one deep note for the
// whole bar; the note before, an octave down; a note of the chord on the way; the note three sixteenths ago, like an echo.
enum class Fill : u8 { Under, Deep, Octave, Between, Echo };

struct Song {
    const char* title = "";
    float bpm = 120;
    int key = 57;               // MIDI of the scale's first step (around middle C)
    int scale[7] = {0, 2, 3, 5, 7, 8, 10};
    float swing = 0;            // 0..0.33 of a sixteenth
    std::vector<ChordDef> chords;  // one a bar
    std::vector<Part> parts;
    // The tune, which never rests, for every shot is its next note: eight bars of eight eighths (or of sixteen sixteenths) in steps of the scale; ' marks
    // the strong ones, which carry the melody. writeLine() makes the notes of it.
    const char* tune = "";
    Fill fill = Fill::Under;
    u8 line[kTune] = {};        // MIDI, one on every sixteenth
    bool strong[kTune] = {};
    float hallSec = 2.6f;
};

constexpr int kSongs = 11;      // 0 the title's, 1..10 the records'
const Song& song(int i);

// What the rules need of a song: the tune's note on each sixteenth of its eight bars (MIDI) and which of them are strong, and on which sixteenths of
// two bars each side's kick drum falls.
struct Score { u8 tune[kTune]; bool strong[kTune]; u32 kick[2]; };
Score scoreOf(const Song& s);
struct HookNote { float beat; u8 midi; float len; };
int hookNotes(const Song& s, HookNote* out, int max);  // the strong ones: what the swarm's melody waves write on the record
bool writeLine(Song& s);        // the tune's 128 notes from its text; false: the text is wrong

int patternSteps(const char* p);                            // its length in sixteenths
void readPattern(const char* p, bool drum, std::vector<Step>& out);
int scaleNote(const Song& s, int step, int alter, int oct);  // step 1..7(..14)
int chordNotes(const ChordDef& c, int centre, int count, int* out);  // a close voicing round `centre`, low to high
ChordDef parseChord(const char* name);

}  // namespace rv::snd
