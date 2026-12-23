# RAVEFORM 2 — design

**Every record has two sides.** You are a light on a giant spinning record. Everything on it is a sound. Flip the
record and the whole world flips with it.

The first RAVEFORM was light on black: thin neon lines, a warping grid, one song that played itself. The sequel keeps the
heart (a twin-stick shooter where the music is the game) and changes everything else. It is 3D, it is liquid, and it has two
worlds. The bar: it has to wow in what it shows and what it
plays, far above the first game, with rendering and sound engines of its own, written from scratch.

## 1. The idea

| Word | What it is |
|---|---|
| **The Record** | The arena: a giant vinyl disc, 26 m in radius, floating in front of a crowd. Its grooves catch the stage lights, its surface ripples with the kick, and liquid light flows over it. |
| **Side A / Side B** | The same record, twice. Side A is dark: light on black vinyl, chrome, lasers. Side B is bright: ink on pearl vinyl, porcelain, a glowing sky. Same tune, same bar, two arrangements. |
| **FLIP** | One button. A shockwave rolls out from the ship and turns the world over: the sky, the floor, the music, the enemies. It is the dodge, the attack and the best thing on screen. |
| **The Needle** | A blade of light from the spindle to the rim that sweeps round the record once every two bars. What it touches plays: every enemy sounds its note, and shooters fire. The swarm is the score. |
| **Hype** | What the crowd feels. Kills, flips on the beat and staying alive raise it. |
| **DROP** | At full hype you drop the beat, when you choose. One bar of build, then both sides at once: the waveform splits the screen, both songs mash up, both weapons fire. |
| **Your band** | Enemies leave notes. Enough of them open three cuts round the ship, in the middle of the fight. Most cuts are an instrument: it joins the song, its weapon goes off on the notes it plays, and those notes are printed on the record's label for the needle to read. |
| **Mashup** | Two cuts that go together, with two dots each, can be mixed into one. |
| **Rewind** | A spare life: the record spins back, the last seconds run backwards, sound and all, and you get another go. |

## 2. Pillars

1. **Two worlds, one beat.** Light on black against ink on white. A screenshot is recognisable from across a room.
2. **Nothing is still.** The floor is a fluid, the light is simulated, the crowd dances, 100,000 particles drift in the wake
   of whatever moves.
3. **You hear what you see.** Every shot is the next note of a line, every weapon an instrument, every enemy a sound. The melody
   circles your head as the needle turns, and by the end of a record the song is half your own.
4. **You drop the beat.** The song waits for you. The biggest moment in the game is a button you press.
5. **Easy to be brilliant at.** Auto-aim when the right thumb rests; one thumb can finish the game (the owner's rule from the
   first game). Skill makes it louder, not possible.

## 3. Controls

| Input | Touch | Keys and mouse | Pad |
|---|---|---|---|
| Move | left half: floating stick | WASD | left stick |
| Aim and fire | right half: floating stick; auto-aim at rest | mouse, left button | right stick |
| FLIP | big button, right | Space / right button | RB / A |
| DROP | button beside it, lit at full hype | E | LB / Y |
| Pause | top right, Back | Esc | Start |

## 4. Rules

- **Flip.** Always on a short cooldown (two beats); on the beat (within 90 ms) it is IN THE MIX: a bigger wave, more hype and
  the cooldown is waived. While it turns you cannot be hurt (half a beat). Everything on the arriving side inside the wave is
  tossed into the air, helpless for a beat, and takes double damage there.
- **The other side goes on without you.** Its enemies show as ghosts and drift at quarter speed. They cannot touch you.
- **The Needle** turns clockwise on Side A and back on Side B. Fire happens where it passes, so danger sweeps round the
  record and the player dances with it. Attacks not fired by the needle are telegraphed at least one beat.
- **Hits.** The ship has cells (5, up to 8): the segments of the ring round it. A hit costs one, clears the bullets close by, gives 2 s of safety and halves the
  hype. No cells: a Rewind if one is held, else the needle lifts and the run is over.
- **Hype** is also the multiplier: x1 to x10. The DROP spends it.
- **Notes and cuts** (upgrades). The fallen leave notes; the ship draws them in from 3.6 m. A full meter earns a cut: on the next bar line
  three rings open round the ship, wherever the fight is. Nothing can be taken for a beat; then the one you stay in for two beats is yours.
  Inside a ring you cannot be hurt and bodies are pushed out. After four bars the nearest ring is taken. A level also blows the crowd
  back at once. Each calm between two parts gives one more. About nine cuts in the first record, four in the last. They last the run.
- **Mashups.** Two dots on both halves put the gold ring into the next choice. Every sign names what its cut goes together with.
- **Two hands are better than one.** A thumb on the stick fires twice as often as the ship by itself (4, 6, 8, 12 shots a beat by the
  SEQUENCER's level, against 2, 4, 6, 8). The shot on the beat is heavier and goes through one more.
- **Score.** Each record is certified by its score: SILVER, GOLD, PLATINUM, DIAMOND.

## 5. A record, start to finish (about three minutes)

Lead-in (2 bars, the needle drops) → Part 1 (20 bars) → the calm: a cut, your band alone over the chords → Part 2 (24 bars) → the calm →
the Headliner (the boss, 30 to 50 s) → run-out (the certification) → the next record.

The records climb from 110 BPM (the owner's rule for the first game: start at 110 and scale up).

## 6. The ten records

| # | Record | BPM, key | Side A (dark) | Side B (bright) | Headliner |
|---|---|---|---|---|---|
| 1 | FIRST PRESS | 110, A min | midnight: violet, cyan; melodic techno | sunrise: peach, cream, cobalt; piano house | SCRATCH: two great hands that scratch the needle |
| 2 | WARPED | 114, F min | molten: crimson, amber; slow-burning melodic house | desert noon: sand, turquoise; desert house | SUBWOOFER: a beast of speaker cones |
| 3 | DEEP CUT | 118, D dor | abyss: teal, green glow; dub techno | lagoon: aqua, coral; balearic steel | LEVIATHAN: a whale made of a wave |
| 4 | LOCKED GROOVE | 122, E min | factory: red, white strobes; rolling techno | blueprint: white, cyan lines; glitch minimal | METRONOME: a colossal pendulum |
| 5 | WHITE LABEL | 126, G min | ballroom: magenta, gold; disco noir | daylight disco: pink, lemon; French house | MIRRORBALL: it rolls, and throws your shots back |
| 6 | DUBPLATE | 132, C min | jungle night: green, ultraviolet; half-time bass | rainforest mist: lime, white; liquid | KING SOUND: a walking wall of speakers |
| 7 | PICTURE DISC | 134, F maj | arcade: blue, hot pink; electro | candy: pastel; future pop | JACKPOT: an arcade machine that plays you |
| 8 | ACETATE | 160, B min | aurora: ice blue on black; drum and bass | whiteout: glass, pale gold; harp and breaks | LASER HARP: strings of light, plucked |
| 9 | GOLDEN RECORD | 140, C# min | deep space: gold on black; trance | sun: white gold; choir and brass | THE CHOIR: eight voices round the record |
| 10 | RUN-OUT | 148, A min | the void: one colour at a time | the blank: white, almost nothing | SILENCE: it eats the music, layer by layer |

## 7. Enemies are instruments

Each one is a sound, moves like it, and plays it when the needle passes and when it dies: TICK (fodder, hops on the beat),
NOTE (sits in the groove as part of a melody, fires when played), KICK (charges on the one), HAT (fast zigzag on eighths),
SNARE (lays wires that snap on two and four), WOBBLE (jelly, splits), ECHO (three delayed copies), CHORD (three joined by
beams), LOOP (a ring that closes a step a beat), SIREN (a turning beam), CLAP (two plates that slam shut), SUB (a slow giant
that shakes the floor), GLITCH (teleports off the beat), ARP (a snake), PEAK (bursts and sets off its neighbours), DRONE
(bombs from above), PHASER (flips sides by itself), STEREO (on both sides at once), MUTE (a bubble of silence).

**Melody waves.** The record is a circular piano roll: angle is time, radius is pitch. NOTE formations are the song's hook
written on the disc, and the needle plays them.

**On the beat.** A group rises for two beats and lands together. What the needle touches swells, and fires on the next beat (from the
fourth record on also between two). Bullets leap on the beat and glide until the next. What is shown is what will be heard when the picture
reaches the glass: the game measures the way to the ear and the way to the eye.

## 8. Weapons, cuts and the band

Side A fires light: fast, precise, plays the lead. Side B throws ink: heavy, wide, plays the bass. Twenty-four cuts with three dots each
improve one, both or the ship (`src/sim/defs.cpp`).

**The music you build** was the first game's best idea; here it is pressed onto the record. Nine cuts are instruments with a pattern of
two bars, one turn of the needle, for each level (`src/core/band.cpp`): HI-HATS shaker, LASER chord stabs, QUILLS plucked runs, BLOT a low
drum, SIDECHAIN the pump, SPLASH a cymbal, SUBWOOFER sub notes, FEEDBACK bells, HYPE MAN the crowd's shout. One table serves three:
the rules (the weapon goes off on those steps), the sound (the band plays them, a new one steps forward for two bars) and the picture (a
ring of dots an instrument on the label, lit as the needle passes). The others change the ship's own instrument: HARMONY more voices, DELAY
an echo, SUSTAIN longer notes, WIDE BRUSH chords, HEAVY INK an octave below.

**Mashups:** LASER SHOW (LASER + DELAY), DOWNPOUR (BLOT + SPLASH), WALL OF SOUND (SIDECHAIN + SUBWOOFER), SWARM (QUILLS + HEAVY INK),
TURNTABLISM (CROSSFADE + BACKSPIN), CHAIN REACTION (FEEDBACK + STEREO), ORCHESTRA (HARMONY + SEQUENCER), PLANETARIUM (HI-HATS + NEEDLE
RIDER), STAGE DIVE (HYPE MAN + ENCORE).

**Rules for a cut** (the owner's, from the first game's play tests): seen and heard within a bar of taking it; felt at once, never a small
percentage; no trap among them; the game shows what goes together.

**What else came from the first game's play tests:** half the bullets in the first three records, three quarters up to the seventh; the
crowd is there to be mown down; a cell back at every calm and never a headliner on the last cells; many kills are one sound; every record
can be finished by auto-aim alone (the bots never aim: `scripts\balance.ps1`).

## 9. Modes

THE SET (all ten, one build, start from any record reached), SINGLE (one record for its certification), AFTERHOURS (endless),
LISTEN (no enemies: fly, flip and drop; the visualiser). B2B (two players, one Wi-Fi, each on their own side) if the
solo game is finished first.

## 10. Look

- **Side A:** black vinyl with wedge highlights from every moving light, chrome that mirrors the light show, light that bleeds
  into liquid trails, lasers through haze, an ink-black crowd with glow sticks. Colour lives in light.
- **Side B:** pearl vinyl with the rainbow of a compact disc, porcelain and coloured glass, pigment that spreads like ink in
  water, a bright sky with a soft sun, a pale crowd. Colour lives in matter. Never pure white: the brightest world sits
  around 75% so a flip in a dark room does not hurt; REDUCE FLASHING softens the turn.
- The boundary between them is liquid chrome.
- **The ship** is no vehicle (the owner: it must not look like an airplane): a crystal cut like the diamond of a record needle, floating
  in a ring that is open in front. The ring is its cells, one segment each; the front ones go first. It leans into the way it goes and
  light runs round it on the beat. Neon edges and chrome on A, coloured glass in an ink frame on B.
- Danger has one colour in each world and nothing else uses it: hot coral-red with a white heart on A, crimson with a dark
  rim on B.
- Type: heavy extended capitals cut by thin horizontal slits, like grooves.

## 11. Sound

**The tune comes first.** The owner approved the first game's ten tracks by ear and found this one's first songs harsh and short on
melody. So every song states its tune from the first bars (a bell hums it, a voice takes it over in the groove), runs a line of chord
notes under it, holds chords and pads, and keeps bass and drums behind. No acid lines, growls, hoovers or rubbing seconds. A change to a
song is measured against those ten tracks (`scripts\ears.ps1`): balance, loudness, roughness.

Everything is synthesised live by the game's own engine: unison oscillators, FM, struck-metal and string models, a formant
voice, drums built in layers, a crowd made of hundreds of voices, a hall reverb, a DJ mixer with a crossfader and a bass swap,
and a mastering chain. The song's speed is the record's speed: pausing brakes the record, slow motion slows it, a Rewind spins
it backwards. Notes are placed round the listener's head where their enemies stand.
