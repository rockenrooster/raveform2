#include "sim/defs.h"

namespace rv::sim {

const FoeDef kFoe[kFoes] = {
    //  name       r     hp    speed score  hype    cost  plays
    {"TICK", 0.50f, 1.0f, 4.2f, 10, 0.0045f, 0.5f, false},
    {"NOTE", 0.60f, 2.0f, 0.0f, 25, 0.0090f, 1.0f, true},
    {"KICK", 0.95f, 9.0f, 2.2f, 80, 0.0220f, 4.0f, false},
    {"HAT", 0.62f, 2.5f, 8.5f, 30, 0.0100f, 1.3f, true},
    {"SNARE", 0.70f, 7.0f, 3.0f, 70, 0.0200f, 3.5f, false},
    {"WOBBLE", 0.85f, 6.0f, 3.2f, 40, 0.0120f, 2.0f, false},
    {"WOBBLE", 0.42f, 1.5f, 5.2f, 12, 0.0050f, 0.0f, false},
    {"ECHO", 0.65f, 5.0f, 6.4f, 60, 0.0160f, 2.6f, true},
    {"CHORD", 0.65f, 5.0f, 2.0f, 45, 0.0130f, 1.8f, true},
    {"LOOP", 0.75f, 4.0f, 0.0f, 35, 0.0100f, 1.0f, false},
    {"SIREN", 0.75f, 14.0f, 0.0f, 120, 0.0300f, 5.0f, true},
    {"CLAP", 0.95f, 9.0f, 5.0f, 90, 0.0220f, 3.6f, false},
    {"SUB", 1.75f, 70.0f, 1.2f, 500, 0.0900f, 14.0f, true},
    {"GLITCH", 0.62f, 5.0f, 0.0f, 60, 0.0160f, 2.4f, false},
    {"ARP", 0.72f, 10.0f, 7.0f, 100, 0.0220f, 2.5f, true},
    {"ARP", 0.52f, 3.0f, 7.0f, 25, 0.0080f, 0.6f, true},
    {"PEAK", 0.75f, 3.5f, 1.7f, 35, 0.0110f, 1.6f, false},
    {"DRONE", 0.80f, 6.0f, 5.0f, 70, 0.0180f, 3.0f, false},
    {"PHASER", 0.70f, 6.0f, 6.0f, 70, 0.0180f, 2.8f, true},
    {"STEREO", 0.95f, 14.0f, 2.2f, 140, 0.0320f, 5.0f, true},
    {"MUTE", 0.80f, 16.0f, 2.0f, 130, 0.0300f, 5.0f, false},
    {"CRACKLE", 0.34f, 0.4f, 5.0f, 5, 0.0010f, 0.0f, false},
};

const CutDef kCut[kCuts] = {
    {"HARMONY", "ONE MORE BOLT", {"SIDE A FIRES A SECOND BOLT", "A THIRD BOLT", "FIVE BOLTS IN A FAN"}, 0, 3, 1.3f, 0x7d4dff, 0x22e0ff},
    {"SUSTAIN", "BOLTS GO THROUGH", {"SIDE A PIERCES 1 MORE", "PIERCES 3", "PIERCES EVERYTHING"}, 0, 3, 1.0f, 0x103a8c, 0x9ad8ff},
    {"SEQUENCER", "FIRE FASTER", {"SIDE A FIRES HALF AGAIN AS FAST", "TWICE AS FAST", "THREE TIMES AS FAST"}, 0, 3, 1.2f, 0xff2f8e, 0xffd23a},
    {"LASER", "A BEAM ON THE BAR", {"A BEAM ALONG YOUR AIM EVERY 4 BEATS", "EVERY 2 BEATS", "EVERY BEAT"}, 0, 3, 1.0f, 0x061026, 0x38ffd4},
    {"DELAY", "SHOTS REPEAT", {"SIDE A SHOTS REPEAT, NEARLY AS STRONG", "REPEAT TWICE", "THREE TIMES"}, 0, 3, 1.0f, 0x25104d, 0xff7ae0},
    {"WIDE BRUSH", "WIDER STROKES", {"SIDE B STROKES GROW BY HALF", "TWICE AS WIDE", "NEARLY THREE TIMES AS WIDE"}, 1, 3, 1.2f, 0xf4efe6, 0x2346e0},
    {"SPLASH", "STROKES BURST", {"SIDE B BURSTS WHERE IT HITS, ONCE A BAR BY ITSELF", "BIGGER BURSTS, TWICE A BAR", "HUGE BURSTS"}, 1, 3, 1.1f, 0xfff1d8, 0xff5f4d},
    {"HEAVY INK", "STROKES HIT HARDER", {"SIDE B HITS NEARLY TWICE AS HARD", "MORE THAN TWICE AS HARD", "MORE THAN THREE TIMES AS HARD"}, 1, 3, 1.1f, 0x15132c, 0xe9e4da},
    {"QUILLS", "QUILLS HUNT THEM", {"SIDE B SENDS 2 HUNTING QUILLS A BEAT", "4 QUILLS", "6 QUILLS"}, 1, 3, 1.0f, 0xe8f4ec, 0x0f8f6c},
    {"BLOT", "A BLOT FALLS ON THEM", {"A GREAT BLOT FALLS ON THE CROWD EVERY 8 BEATS", "EVERY 4 BEATS", "TWO AT ONCE"}, 1, 3, 1.0f, 0xffe1ea, 0x8a1c5c},
    {"SLIPMAT", "FLY FASTER, YOUR WAKE CUTS", {"FLY 20% FASTER, AND YOUR WAKE CUTS THEM", "40% FASTER, A SHARPER WAKE", "60% FASTER, A RAZOR"}, 2, 3, 0.8f, 0x1c1c22, 0xc7ff4a},
    {"HEADPHONES", "ONE MORE CELL", {"ONE MORE CELL, AND ALL OF THEM BACK", "ANOTHER CELL", "AND ANOTHER"}, 2, 3, 1.0f, 0xff8a3a, 0x2a1408},
    {"CROSSFADE", "BIGGER FLIPS", {"FLIPS REACH A THIRD FURTHER AND HIT TWICE AS HARD", "FURTHER STILL, THREE TIMES AS HARD", "TWICE AS FAR, FOUR TIMES AS HARD"}, 2, 3, 1.1f, 0x0c0c14, 0xf6f2ea},
    {"BACKSPIN", "FLIPS LEAVE A WHIRLPOOL", {"A FLIP LEAVES A WHIRLPOOL BEHIND", "A STRONGER ONE", "IT BURSTS TWICE"}, 2, 3, 0.9f, 0x0a3340, 0x5ff0d8},
    {"SIDECHAIN", "THE BIG KICK DRUM", {"BRINGS THE BIG KICK DRUM: EVERY HIT PUSHES THEM AWAY AND HURTS", "WIDER AND HARDER", "WIDER AND HARDER STILL"}, 2, 3, 1.0f, 0x3a0a1c, 0xff4a4a},
    {"HI-HATS", "CYMBALS CIRCLE YOU", {"TWO CYMBALS CIRCLE YOU AND LEAP OUT ON EVERY EIGHTH", "THREE, AND THEY CUT ON EVERY SIXTEENTH", "FIVE CYMBALS"}, 2, 3, 1.0f, 0xe0b040, 0x2a1c04},
    {"SUBWOOFER", "DEEP NOTES EAT BULLETS", {"BULLETS NEAR YOU SLOW DOWN, A DEEP NOTE SWALLOWS THE CLOSEST", "SLOWER, THE NOTE COMES TWICE AS OFTEN", "NEARLY STILL, TWICE AS OFTEN AGAIN"}, 2, 3, 0.8f, 0x0e1830, 0x4a7aff},
    {"STEREO", "HIT BOTH SIDES", {"YOUR TUNE IN STEREO: EVERY HIT ALSO STRIKES ONE ON THE OTHER SIDE, BY HALF", "BY THREE QUARTERS", "IN FULL"}, 2, 3, 0.9f, 0x00c8d8, 0xff3a7a},
    {"ENCORE", "THE CROWD CLAPS, DROPS LAST", {"THE CROWD CLAPS ALONG: EVERY DROP LASTS 2 BARS LONGER", "3 BARS LONGER", "4 BARS LONGER"}, 2, 3, 0.9f, 0xffd84a, 0xd0143c},
    {"HYPE MAN", "THE CROWD SHOUTS", {"THE CROWD SHOUTS WITH YOU: HYPE COMES A QUARTER FASTER", "HALF AS FAST AGAIN", "THREE QUARTERS FASTER"}, 2, 3, 0.9f, 0xff3ad0, 0x3a0a6a},
    {"FEEDBACK", "SPARKS LEAP", {"SPARKS LEAP FROM YOU AND FROM EVERY KILL", "MORE SPARKS, ONTO TWO", "SPARKS EVERYWHERE, ONTO THREE"}, 2, 3, 1.0f, 0x102a10, 0x8aff3a},
    {"SAMPLER", "FLIPS THROW BULLETS BACK", {"EVERY BULLET A FLIP CLEARS FLIES BACK AT THEM", "AS TWO", "AS THREE"}, 2, 3, 0.8f, 0x382a5c, 0xffb84a},
    {"NEEDLE RIDER", "THE NEEDLE CHARGES YOU", {"THE NEEDLE CHARGES YOU: 2 BEATS OF DOUBLE FIRE", "3 BEATS", "5 BEATS"}, 2, 3, 0.9f, 0x04242c, 0x3af0ff},
    {"REWIND", "ONE MORE REWIND", {"ONE MORE REWIND", "ONE MORE REWIND", "ONE MORE REWIND"}, 2, 3, 0.45f, 0xf0f0f4, 0x101018},
};

const MashDef kMash[kMashes] = {
    {"LASER SHOW", "THREE BEAMS SWEEP THE ROOM", Cut::Laser, Cut::Delay},
    {"DOWNPOUR", "EVERY BLOT BRINGS THE RAIN", Cut::Blot, Cut::Splash},
    {"WALL OF SOUND", "THE KICK STOPS BULLETS", Cut::Sidechain, Cut::Subwoofer},
    {"SWARM", "TWICE THE QUILLS, AND THEY FLY ON", Cut::Quills, Cut::HeavyInk},
    {"TURNTABLISM", "A FLIP WIPES THE SIDE CLEAN", Cut::Crossfade, Cut::Backspin},
    {"CHAIN REACTION", "SPARKS NEVER STOP LEAPING", Cut::Feedback, Cut::Stereo},
    {"ORCHESTRA", "A RING OF BOLTS ON EVERY BEAT", Cut::Harmony, Cut::Sequencer},
    {"PLANETARIUM", "CYMBALS IN TWO GREAT ORBITS", Cut::HiHats, Cut::NeedleRider},
    {"STAGE DIVE", "EVERY DROP STARTS THE NEXT ONE", Cut::HypeMan, Cut::Encore},
};

const SingleDef kSingle[kSingles] = {
    {"RAINBOW", "EVERY SHOT IS A FAN OF FIVE", 24, 0xff4fd8},
    {"DOUBLE TIME", "YOU FIRE TWICE AS FAST", 24, 0x2fd8ff},
    {"FIREWORKS", "EVERY SHOT BURSTS", 24, 0xffa12f},
    {"GIANT", "RUN THEM OVER", 14, 0x8dff4a},
    {"SLOW JAM", "THEY SLOW DOWN, YOU DO NOT", 20, 0x9a7bff},
    {"MAGNET", "EVERY NOTE COMES TO YOU", 28, 0xffe04a},
    {"BLACK HOLE", "IT SWALLOWS THEM ALL", 6, 0xb060ff},
    {"LIGHTNING", "IT STRIKES ON EVERY BEAT", 24, 0x7af0ff},
    {"CONFETTI", "WHOEVER FALLS BURSTS INTO SPARKS", 24, 0xff7a9a},
    {"CHORUS", "TWO MORE SHIPS PLAY WITH YOU", 28, 0x6affc0},
};

const Cut kRiffCut[kRiffs] = {Cut::HiHats, Cut::Laser, Cut::Quills, Cut::Blot, Cut::Sidechain, Cut::Splash, Cut::Subwoofer, Cut::Feedback, Cut::HypeMan,
                              Cut::Slipmat, Cut::Headphones, Cut::Encore};

const RecordDef kRecord[kRecords] = {
    {"SCRATCH", 600, {Foe::Tick, Foe::Note, Foe::Kick, Foe::Hat}, 4, 11, 0.85f},
    {"SUBWOOFER", 390, {Foe::Tick, Foe::Note, Foe::Snare, Foe::Wobble, Foe::Hat}, 5, 14, 0.90f},
    {"LEVIATHAN", 950, {Foe::Wobble, Foe::Echo, Foe::Note, Foe::Tick, Foe::Chord}, 5, 16, 0.92f},
    {"METRONOME", 530, {Foe::Tick, Foe::Kick, Foe::Loop, Foe::Siren, Foe::Note, Foe::Snare}, 6, 18, 0.95f},
    {"MIRRORBALL", 1450, {Foe::Hat, Foe::Clap, Foe::Note, Foe::Stereo, Foe::Tick, Foe::Echo}, 6, 19, 1.00f},
    {"KING SOUND", 2760, {Foe::Tick, Foe::Sub, Foe::Glitch, Foe::Note, Foe::Wobble, Foe::Kick}, 6, 20, 1.02f},
    {"JACKPOT", 7830, {Foe::ArpHead, Foe::Peak, Foe::Tick, Foe::Note, Foe::Glitch, Foe::Loop}, 6, 25, 1.06f},
    {"LASER HARP", 6600, {Foe::Drone, Foe::Phaser, Foe::Hat, Foe::Note, Foe::Chord, Foe::Echo}, 6, 30, 1.10f},
    {"THE CHOIR", 1260, {Foe::Mute, Foe::Stereo, Foe::Note, Foe::Siren, Foe::Phaser, Foe::Tick, Foe::ArpHead}, 7, 33, 1.12f},
    {"SILENCE", 11000, {Foe::Tick, Foe::Kick, Foe::Glitch, Foe::Sub, Foe::Drone, Foe::Mute, Foe::ArpHead, Foe::Clap}, 8, 37, 1.18f},
};

}  // namespace rv::sim
