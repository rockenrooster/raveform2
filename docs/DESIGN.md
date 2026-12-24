# RAVEFORM 2 — design

**Every record has two sides.** You are a light on a giant spinning record. Everything on it is a sound. Flip the
record and the whole world flips with it.

The first RAVEFORM was light on black: thin neon lines, a warping grid, one song that played itself. The sequel keeps the
heart (a twin-stick shooter where the music is the game) and changes everything else. It is 3D, it is liquid, and it has two
worlds. The bar: it has to wow in what it shows and what it
plays, far above the first game, with rendering and sound engines of its own, written from scratch.

## 0. The spirit

What made the first game what it is, in its own words, and what is measured here to keep it (`raveform2_headless sim --why`, the auto-aim alone, CLUB;
the first game: its own `--sim crowd`, 2026-12-23). Whoever changes the rules measures again. RAVEFORM 2 had lost the first three until build 50.

| The first game | There | Here, until build 49 | Here |
|---|---|---|---|
| **"The screen is full and the player wins."** Enemies on the screen in ordinary play | 35 to 145 | 4 to 18 | 38 to 120 |
| "Hundreds of enemies": kills a minute | about 6,500 | 155 to 650 | 1,300 to 10,000 |
| **"The beat drops when the swarm pours in."** The first drop after | 26 s | 53 to 109 s, or never | 23 to 31 s |
| Most on the screen as it drops | 200 to 530 | 80 to 105 | 300 to 440 |
| "What gives is the danger": enemy bullets in the air | 0 to 21 | 1 to 27 | 1 to 14 |
| **"Briefly overpowered":** pick-ups that change everything for a few bars | 16 boosts | none | 10 singles |
| "Big numbers are part of the show": the chain | without an end, a run in the billions | x10 | without an end, a set about a billion |
| **"Each shot plays the next note of the lead."** Shots that are a full note of the tune | all | a third to a half | all |
| How much weaker a weak shot's note is than a strong one's | 4 dB | 12 to 17 dB | 4 to 6 dB |
| Shots whose note is the loudest thing at their moment | 53 to 63 % | 67 to 89 % | 84 to 96 % |
| Every upgrade adds to the band | yes | since build 49 | yes |
| Easy: "beatable most of the time (playable by 5-6 year olds)", with the auto-aim alone | yes | yes | yes, also for the clumsy bot |

## 1. The idea

| Word | What it is |
|---|---|
| **The Record** | The arena: a giant vinyl disc, 26 m in radius, floating in front of a crowd. Its grooves catch the stage lights, its surface ripples with the kick, and liquid light flows over it. |
| **Side A / Side B** | The same record, twice. Side A is dark: light on black vinyl, chrome, lasers. Side B is bright: ink on pearl vinyl, porcelain, a glowing sky. Same tune, same bar, two arrangements. |
| **FLIP** | One button. A shockwave rolls out from the ship and turns the world over: the sky, the floor, the music, the enemies. It is the dodge, the attack and the best thing on screen. |
| **The Needle** | A blade of light from the spindle to the rim that glides round the record once every two bars, as evenly as a record turns. What it touches answers together, on the beat: a dry tick, and shooters fire. |
| **The swarm** | CRACKLES, small lights by the hundred. They come in figures that dance: the first game's shapes, waves, galaxies, streams along the groove. You mow them down. |
| **The chain** | Every note gathered makes everything worth one times more, without an end. A hit takes half of it. |
| **Singles** | Small records that lie on the big one for a while. Fly over one, and for a few bars something outrageous is true. |
| **Hype** | What the crowd feels. Kills, hits on a headliner and flips on the beat raise it; a hit taken halves it, five seconds without a kill let it cool. |
| **DROP** | Twice in every record the song climbs and drops the beat by itself, as the swarm pours in. And at full hype you drop it, when you choose. Both sides at once: the waveform splits the screen, both songs mash up, both weapons fire. |
| **Your band** | Enemies leave notes. Enough of them open three cuts round the ship, in the middle of the fight. Most cuts are an instrument: it joins the song, its weapon goes off on the notes it plays, and those notes are printed on the record's label for the needle to read. |
| **Mashup** | Two cuts that go together, with two dots each, can be mixed into one. |
| **Rewind** | A spare life: the record spins back, the last seconds run backwards, sound and all, and you get another go. Every record brings one if none is held. |

## 2. Pillars

1. **Two worlds, one beat.** Light on black against ink on white. A screenshot is recognisable from across a room.
2. **Nothing is still.** The floor is a fluid, the light is simulated, the crowd dances, up to 131,000 particles drift in the wake
   of whatever moves (8,000 on the smallest phones).
3. **You play the song.** Your shots are the tune, every single one a full note of it: fire and it plays, stop and it is gone. Every cut is an instrument, every enemy a
   sound, and by the end of a record the song is half your own.
4. **The beat drops.** Groove, build, drop, break: the song breathes, and so does the swarm. You can press the button early, or on top of it.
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
  the cooldown is waived. While it turns you cannot be hurt (half a second). Everything on the arriving side inside the wave is
  tossed into the air, helpless for a beat, and takes double damage there.
- **The other side goes on without you.** Its enemies show as ghosts and drift at quarter speed. They cannot touch you.
- **The Needle** turns clockwise on Side A and back on Side B. Fire happens where it passes, so danger sweeps round the
  record and the player dances with it. Attacks not fired by the needle are told at least one beat ahead: a wave too gathers for a beat
  where it will start, with a mark where its gap will be.
- **Hits.** The ship has cells (5, up to 8): the arcs of the halo round it. A hit costs one, clears the bullets close by, gives 2.6 s of safety and halves the
  hype. No cells: a Rewind if one is held, else the needle lifts and the run is over.
- **The chain** is the multiplier: 1 and every note gathered in the whole set. A hit halves it, nothing else does. A record is certified by its own part
  (`Player::mark`), as if the chain had begun with it.
- **Hype** fills the DROP. The song's own drop costs none: what there was is given back after it.
- **The song's own drop.** Eight bars of groove (twelve in part 2), four of build, eight of drop. While it builds, the swarm gathers round the rim on both
  sides like a clock, closes in and rises, the colours drain, the hype goes up; after three bars anybody may press DROP, and it lasts the longer.
  Who does not gets it on the bar line. (The first game's Short form: 8, 4, 8, 4.)
- **The swarm.** The director keeps so many crackles near the ship (`kCrowd`), more in a build, twice as many in a drop, a few round a headliner. Shots go
  through them without losing anything; one in eight leaves a note (fewer later). In a figure they only hold their place; alone they circle the ship and
  now and then, on the beat, dive at it. The auto-aim shoots what threatens first.
- **Singles** (`kSingle`): RAINBOW, DOUBLE TIME, FIREWORKS, GIANT, SLOW JAM, MAGNET, BLACK HOLE, LIGHTNING, CONFETTI, CHORUS. 14 to 28 beats, three at once;
  one is laid down about every 44 beats a little way off, one is inside the golden enemy that comes in part 2.
- **Notes and cuts** (upgrades). The fallen leave notes; the ship draws them in from 3.6 m. A full meter earns a cut: on the next bar line
  three rings open round the ship, wherever the fight is. Nothing can be taken for a beat; then the one you stay in for two beats is yours.
  Inside a ring you cannot be hurt and bodies are pushed out. After four bars the nearest ring is taken. A level also blows the crowd
  back at once. Each calm between two parts gives one more, and only one: what a drop has earned beyond it opens in the next fight. About nine cuts in the first record, four in the last. They last the run.
- **Mashups.** Two dots on both halves put the gold ring into the next choice. Every sign names what its cut goes together with.
- **Two hands are better than one.** A thumb on the stick fires twice as often as the ship by itself (4, 6, 8, 12 shots a beat by the
  SEQUENCER's level, against 2, 4, 6, 8). Side B's brush keeps the same pace. Every shot is a note of the tune; those on its strong notes are heavier
  and go through one more.
- **A headliner** that is hit answers every time: a bright tick in the song's key where it is soft, a dull knock on its armour. Its last blow is in
  slow motion, the record slowing with it (not in B2B: two keep one clock). In a drop it loses two and a half to seven times as much a beat.
- **Score.** Each record is certified by its score: SILVER, GOLD, PLATINUM, DIAMOND.

## 5. A record, start to finish (about three minutes)

Lead-in (2 bars, the needle drops) → Part 1 (20 bars: groove 8, build 4, drop 8) → the calm: a cut, your band alone over the chords → Part 2
(24 bars: groove 12, build 4, drop 8) → the calm →
the Headliner (the boss, 25 to 60 s) → run-out (the certification) → the next record.

The records climb from 110 BPM (the owner's rule for the first game: start at 110 and scale up).

## 6. The ten records

| # | Record | BPM, key | Side A (dark) | Side B (bright) | Headliner |
|---|---|---|---|---|---|
| 1 | FIRST PRESS | 110, A min | midnight: violet, cyan; melodic techno | sunrise: peach, cream, cobalt; piano house | SCRATCH: two great hands that scratch the needle |
| 2 | WARPED | 114, F min | molten: crimson, amber; slow-burning melodic house | desert noon: sand, turquoise; desert house | SUBWOOFER: a beast of speaker cones |
| 3 | DEEP CUT | 118, D dor | abyss: teal, green glow; dub techno | lagoon: aqua, coral; balearic steel | LEVIATHAN: a whale made of a wave |
| 4 | LOCKED GROOVE | 122, E min | factory: red, white strobes; rolling techno | blueprint: white, cyan lines; glitch minimal | METRONOME: a colossal pendulum |
| 5 | WHITE LABEL | 126, G min | ballroom: magenta, gold; disco noir | daylight disco: pink, lemon; French house | MIRRORBALL: it rolls, and hands every seventh shot back |
| 6 | DUBPLATE | 132, C min | jungle night: green, ultraviolet; half-time bass | rainforest mist: lime, white; liquid | KING SOUND: a walking wall of speakers |
| 7 | PICTURE DISC | 134, F maj | arcade: blue, hot pink; electro | candy: pastel; future pop | JACKPOT: an arcade machine that plays you |
| 8 | ACETATE | 160, B min | aurora: ice blue on black; drum and bass | whiteout: glass, pale gold; harp and breaks | LASER HARP: strings of light, plucked |
| 9 | GOLDEN RECORD | 140, C# min | deep space: gold on black; trance | sun: white gold; choir and brass | THE CHOIR: eight voices round the record |
| 10 | RUN-OUT | 148, A min | the void: one colour at a time | the blank: white, almost nothing | SILENCE: it holds drums, bass, chords and pads in four shards; break one and that layer plays again. Your tune and your band are what is left |

## 7. Enemies are instruments

Each one is a sound, moves like it, and plays it when the needle passes and when it dies: TICK (fodder, hops on the beat),
NOTE (sits in the groove as part of a melody, fires when played), KICK (charges on the one), HAT (fast zigzag on eighths),
SNARE (lays wires that snap on two and four), WOBBLE (jelly, splits), ECHO (three delayed copies), CHORD (three joined by
beams), LOOP (a ring that closes a step a beat), SIREN (a turning beam), CLAP (two plates that slam shut), SUB (a slow giant
that shakes the floor), GLITCH (teleports off the beat), ARP (a snake), PEAK (bursts and sets off its neighbours), DRONE
(bombs from above), PHASER (flips sides by itself), STEREO (on both sides at once), MUTE (a bubble of silence).

**CRACKLE** is the swarm (`src/sim/swarm.cpp`): the crackle of the vinyl, come alive. Its figures are the first game's enemies drawn in lights
(hexagon, arrowhead, square, two stars, triangle) and what an oscilloscope draws (a waveform bent into a ring, 1:2, 2:3, 3:4); on every bar line
one turns into the next, and on every beat a flash runs round it. Those that fall together are one note, up and down the song's scale.

**Melody waves.** The record is a circular piano roll: angle is time, radius is pitch. NOTE formations are the strong notes of the tune written on the
disc: the needle reaches each as the ship's shot plays it.

**On the beat.** A group rises for two beats and lands together. What the needle touches swells, and fires on the next beat (from the
fourth record on also between two). Bullets leap on the beat and glide until the next. What is shown is what will be heard when the picture
reaches the glass: the game measures the way to the ear and the way to the eye. **The needle itself never steps** (the owner: "why is the record
laser thing so jumpy"): the biggest and brightest thing on the record glides, and has the beat in its light, a flare that sinks until the next.
Only SCRATCH's hands may push it about.

## 8. Weapons, cuts and the band

**The bullets are the tune** (the owner, twice: "the main notes should be the bullet notes", "the bullets still don't play the main tone notes"). The rule is
the first game's R2: *each shot plays the next note of the lead, so holding fire plays the melody and releasing it mutes the lead.* So:

- **The tune never rests.** It has a note on every sixteenth of its eight bars (`Song::tune`, `writeLine`). What the ship plays by itself are the eighths,
  written by hand, the melody on the strong ones; a thumb adds the sixteenths between, which follow from the chords. A shot is the note on its own
  sixteenth (`tuneAt` in `src/core/band.h`, one rule for the simulation, the sound and the picture); in the faster gears two share one, the second in the
  next octave.
- **Every shot is one full strike of the ship's instrument,** never a filler: a plucked string of light on side A (the first game's lead, a little
  different in every song), something struck on side B (marimba, oud, steel pan, glass, harp, music box, piano). Every pitch strikes equally loud.
- **The silence is the point:** in the last beat before a drop the ship holds its fire, and with it the tune.
- **Nobody else plays a main note.** No lead, no arpeggio, no voice in the songs besides; the needle ticks; what falls is soft; while the ship plays the
  chords stand back 3 dB. In a calm three soft notes a bar remember the tune. The menus and LISTEN play it by themselves.
- **You see it strike:** the nose flashes, a strong note leaves a ring, and on side A the shot plucks a thin string between ship and bolt that swings in as
  many waves as the note is high. (The bolts had their note's colour once, through the side's three accents: then nobody could tell them from the enemies.)
- **How it is checked:** `raveform2_headless played` (every shot of every gear is the right note, no note without a shot) and `scripts\who-sings.ps1`, which
  asks for every bullet of a bot's play how far its note stands in front of everything else at its own moment, also as a phone's speaker plays it, with
  the first game's figures beside it. (Up to build 52 only the average loudness was checked. It was right, and the bullets did not sing.)

**The big kick is a cut's** (the owner: "drum kicks should only come from powerups, otherwise quiet"). The song's own kick is a hint, 12 dB down in
play and 6 in a drop; SIDECHAIN brings the big one. Thumps of enemies and headliners are quiet as well, and several at once are one.

Twenty-four cuts with three dots each improve one side, both or the ship (`src/sim/defs.cpp`).

**The music you build** was the first game's best idea; here it is pressed onto the record. Twelve cuts are instruments with a pattern of
two bars, one turn of the needle, for each level (`src/core/band.cpp`): HI-HATS shaker, LASER chord stabs, QUILLS plucked runs, BLOT a low
drum, SIDECHAIN the big kick drum, SPLASH a cymbal, SUBWOOFER sub notes, FEEDBACK bells, HYPE MAN the crowd's shout, SLIPMAT bongos,
HEADPHONES a warm choir, ENCORE the crowd's claps. One table serves three:
the rules (the weapon goes off on those steps), the sound (the band plays them, a new one steps forward for two bars) and the picture (a
ring of dots an instrument on the label, lit as the needle passes). The others change the ship's own instrument: HARMONY more voices, DELAY
an echo, SUSTAIN longer notes, WIDE BRUSH chords, HEAVY INK an octave below, STEREO the tune on both sides of the head, SEQUENCER more of them.
CROSSFADE, BACKSPIN and SAMPLER are heard in the flip.

**Mashups:** LASER SHOW (LASER + DELAY), DOWNPOUR (BLOT + SPLASH), WALL OF SOUND (SIDECHAIN + SUBWOOFER), SWARM (QUILLS + HEAVY INK),
TURNTABLISM (CROSSFADE + BACKSPIN), CHAIN REACTION (FEEDBACK + STEREO), ORCHESTRA (HARMONY + SEQUENCER), PLANETARIUM (HI-HATS + NEEDLE
RIDER), STAGE DIVE (HYPE MAN + ENCORE).

**Rules for a cut** (the owner's, from the first game's play tests): seen and heard within a bar of taking it; felt at once, never a small
percentage; no trap among them (`scripts\worth.ps1` weighs every cut and mashup with bots: with it against without it); the game shows what
goes together.

**What else came from the first game's play tests:** half the bullets in the first three records, three quarters up to the seventh; the
crowd is there to be mown down; a cell back at every calm and never a headliner on the last cells; many kills are one sound; every record
can be finished by auto-aim alone (the bots never aim: `scripts\balance.ps1`).

## 9. Modes

THE SET (all ten, one build, start from any record reached; each record is certified by itself), AFTERHOURS (endless), LISTEN (no enemies:
fly, flip and drop; the visualiser), B2B (two players, one Wi-Fi, each on their own side).

## 10. Look

**Who is who** (the owner on build 54: "its hard to tell apart what are enemies and what are my bullets. enemies should contrast well with the floor and
bullets and vfx"; of the first game: "Track 6's enemies are the same colour as the pickups"). One look has to be enough, so:

| What | Side A (dark) | Side B (bright) |
|---|---|---|
| **Enemies:** a colour that nothing else on that side wears (`SidePal::foe`: the enemies' colour and its partner) | solid and vivid, a dark line round them | solid and deep, an ink line round them |
| **Ours:** the ship's bolts, strokes, strings, quills, cymbals | white light, thin and straight | black ink, round sweeps, never an angle |
| **What the game gives:** notes, singles, cells | gold | gold |
| **What hurts** | danger's red with a white heart | crimson with a white heart |
| **The floor** | two of the accents, dim | two of the accents, pale |

- An enemy mirrors nothing and takes no coloured light (`surfaceFoe`): chrome among coloured lights is camouflage. It throws no light of its own on the
  floor; instead the floor goes dark and clear round it, liquid and all.
- The liquid is the ground of a fight: half as strong as it was, never in the enemies' colour.
- Flashes are short and small: an effect may never hide what stands beside it.
- The enemies' colour keeps 0.16 or more away in OKLab from the floor's lights, danger, gold, white and ink. `scripts\who-is-who.ps1` measures it in a
  bot's real play on all twenty sides: how far every enemy stands out from what is round it and from our shots.

- **Side A:** black vinyl with wedge highlights from every moving light, chrome that mirrors the light show, light that bleeds
  into liquid trails, lasers through haze (one on each strong note of the tune: two to four a second, never one a shot), an ink-black
  crowd with glow sticks. Colour lives in light.
- **Side B:** pearl vinyl with the rainbow of a compact disc, porcelain and coloured glass, pigment that spreads like ink in
  water, a bright sky with a soft sun, a pale crowd. Colour lives in matter. Never pure white (under 0.3 % of a picture): the brightest
  world gives 70 to 75 % of the light, so a flip in a dark room does not hurt. LIGHT SHOW: CALM softens the turn; the title says so before
  the first record.
- The boundary between them is liquid chrome.
- **The ship** (the owner: "something more spaceship-like but raveform style", and before that: not like an airplane) is the first game's dart, swept, notched
  behind, a diamond for a heart, its edges burning, built as a starfighter (`ship`, `shipCore`, `shipBlade`, `shipClaw` in `forge/sculpt.cpp`): faceted like a cut
  stone, the nose split like a tuning fork with light between the prongs, two claws in front, two raised blades behind that float beside the hull, three
  engines with fire in them. No tail, no wing across it. **It plays along:** every note throws the claws back and the blades out, speed folds them, a drop
  spreads them, the heart turns and swells on the beat, the fire follows the thrust. Pale chrome with neon edges on A, ink with glowing edges on B.
- **Its cells** are the first game's halo: thin arcs of light on the floor, one a cell, open in front; the front ones go first, a lost one leaves its shadow, the
  last burns in danger's colour. On every beat light runs round them from behind. A salvo lights up only as it leaves: nothing of ours may hide the ship.
- Danger has one colour in each world and nothing else uses it: hot coral-red with a white heart on A, crimson with a dark
  rim on B (LOCKED GROOVE's red side: amber). Every accent stays 0.13 or more away from it in OKLab (`palette.cpp`).
- Type: heavy extended capitals cut by thin horizontal slits, like grooves.

## 11. Sound

**The tune comes first.** The owner approved the first game's ten tracks by ear and found this one's first songs harsh and short on
melody. So a song is one tune that always runs, the ship's alone (section 8), over held chords and pads, with bass and drums behind. No acid
lines, growls, hoovers or rubbing seconds. A change to a song or an instrument is measured into place (`scripts\tune-up.ps1`) and against those ten
tracks (`scripts\ears.ps1`): balance, loudness, roughness.

Everything is synthesised live by the game's own engine: unison oscillators, FM, struck-metal and string models, a formant
voice, drums built in layers, a crowd made of hundreds of voices, a hall reverb, a DJ mixer with a crossfader and a bass swap,
and a mastering chain. The song's speed is the record's speed: pausing brakes the record, a headliner's last blow slows it, a Rewind spins
it backwards. Sounds are placed round the listener's head where their enemies stand.
