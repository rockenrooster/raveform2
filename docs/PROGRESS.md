# Progress

Started 2026-12-22. Version 0.9.0, public since 2026-12-23: https://github.com/rockenrooster/raveform2, every change of the game on main
is a signed release `build-<commits>` (first: build-25). The release key is in `keys\`, a second copy in `..\_backups\Raveform2\keys\`; the
owner should keep one more elsewhere. The title's UPDATE button downloads a newer release, checks its sum and signer and hands it to
Android's installer.

## "Why is the record laser thing so jumpy", "less bright, or below the surface", "hard to tell apart what are enemies and what are my bullets" (the owner on build 54; answered with build 56)

**The needle** went round in steps of a sixteenth on purpose (since build 37, "everything keeps the beat"). To the eye the biggest and brightest thing on the
record stuttered. Measured on the Moto's glass, picture by picture (`RVBENCH glide`, development builds: where the needle stood in every picture shown, and when):

| | build 54 | now |
|---|---|---|
| Pictures in which it stands still | 47 % | none |
| Pictures in which it leaps (1.8 times its way or more) | 25 % | none |
| How far off an even way, typically / at worst | 16.7 / 54 ms | 0.5 to 0.7 / 3 to 4 ms |

It glides now, also through a rewind and while a partner's phone keeps the world waiting. Its light is **under** the vinyl (`under`, `needleGlow` in
`common.glsl`): it comes up through the grooves, softened, displaced as the eye moves (the vinyl bends the look), covered by the label and by what lies on the
record; a swell on every beat. The blade that stood over everything and its glare are gone. On the bright side it has the accent that stands out best from pearl.

**Who is who.** Since build 54 the bolts had their note's colour, from the same three accents as the swarm, the enemies' hearts, the notes and the liquid; the
enemies themselves were chrome that mirrored the light show. In a bot's play on all twenty sides (`scripts\who-is-who.ps1`, distances in OKLab, 0.10 is clear):

| | build 54 | now |
|---|---|---|
| Enemies as good as in a bullet's colour (closer than 0.12) | 36 % | 2 % |
| From an enemy to the bullets, typically | 0.145 | 0.271 |
| How far an enemy stands out from what is round it, typically | 0.202 | 0.275 |
| The faintest tenth of them | 0.098 | 0.185 |

What changed (DESIGN.md section 10, "Who is who"): a colour of their own for the enemies of every side, solid, with a dark line round them (`surfaceFoe`); our
shots white light on side A, ink on side B, as round sweeps instead of angles; notes, singles and cells gold (the first game's rule); the liquid half as strong
and never in the enemies' colour, clear round whatever stands on the floor; flashes shorter and smaller, strings thinner; two lamp colours on the floor, not three.

**"Redo the ship model to resemble something more spaceship-like but raveform style"** (the owner, the same evening). The needle in its ring is gone. The ship is the
first game's dart as a starfighter: DESIGN.md section 10. Six models of 60 to 1,500 triangles (2,360 in all, one ship on the screen), put together and moved in
`putShip` (`view.cpp`); the ring of cells became the first game's halo of thin arcs. The sculptor can now make single models again and keep the rest
(`raveform2_forge assets models names keep`). By the way: the swarm's little lights had been a quarter thinner in `models.bin` than their code says; now they are
as written, and easier to see.

**The stage's lasers** fired on every shot since build 54 (up to 21 a second). Only the strong notes do now: two to four a second, as before.

**On the Moto, GitHub's APK of build 56 by touch:** title, both worlds, a flip and a drop: clean, 59.9 frames a second, one late in the first twenty seconds, then
none, no dropouts, sound 8 to 14 % of its time, 37 ms to the ear, 51 to 52 to the glass. (Another session needed the phone after a minute: later records and the
headliners were seen in the bots' runs on the PC only, ten of ten records through every screen.) Build 55 was never published.

## "The bullets still don't play the main tone notes" (the owner on build 52; answered with build 54)

They were right, and my check had asked the wrong question. It proved that every note of the tune fell on some shot and that the tune was loud enough *on
average*. Measured the other way round, bullet by bullet, against the first game's own renderer (`tools/who_sings.py --first`):

| | RAVEFORM | build 52 | now |
|---|---|---|---|
| Shots that are a full note of the tune | all | 58 % by itself, 29 % under a thumb | all |
| A weak shot's note under a strong one's | 3.6 to 4.3 dB | 12 to 17 dB | 3.6 to 5.1 dB |
| Shots whose note is the loudest thing at their moment | 53 to 63 % | 67 to 89 % | 79 to 100 % |
| The same as a phone's speaker plays it (decibels in front) | -3.6 to 2.3 | not measured | 0.3 to 8.7 |

The songs' tunes were vocal hooks of three to five notes a bar, sung by soft held voices; the shots between played filler in another, quieter voice; and
the needle, the pick-ups and the swarm played clear notes of their own. What changed:

- **Ten new running tunes** (`Song::tune`): a note on every sixteenth, the old hooks on the strong notes, eighths by hand, the sixteenths from the chords.
- **One struck instrument a side and song, every shot at full voice**, as bright as the first game's leads (its centroids: 980 to 1,610 Hz; three of ours
  had been under 600, hardly there on a phone). Every pitch strikes equally loud (`even.inc`: struck bodies were up to 9 dB louder below).
- **No other main notes:** lead, hum and arpeggio parts are gone from all songs, the engine can no longer play the needle's or a pick-up's pluck (the needle
  ticks), pops are 3 dB softer, all effects 2 dB, the chords step back 3 dB while the ship plays.
- **Side B's brush at side A's pace** (2 strokes a beat by itself, 4 under a thumb, each a little over half as strong): before, half of its notes had no stroke.
- **Seen:** nose, ring and a swinging string of light in the note's colour (`kString` in `beam.vert`), every bolt in the colour of its note.
- A hidden fault: a struck body hit harder than its filter allows could run wild (measured: +60 dB). Loudness no longer changes the touch, the
  hammer is limited, and a voice that runs wild is silenced before it is heard (`Voice::run`).
- Balance with the new brush: everything won by both bots, the clumsy one hit 1 to 7 times a record, the steady one 0 to 1.
- **Checked in play,** every shot that is seen against every note that is heard, 16 scenes (both sides, drops, headliners): 100 % of the shots have their own
  note at their moment, 100 % of the notes have a shot. Roughness 0.018 to 0.034; hats, shakers and the harps' top a little down, back to the approved
  tracks' range. A whole set through every screen, B2B in step (no repair), every run repeatable.
- **On the Moto, GitHub's APK by touch:** 59.9 frames a second, none late, no dropouts, sound 6 to 13 % of its time.

## "Audit again keeping in mind the spirit of raveform" (the owner, 2026-12-23): the swarm is back (build 52)

The first audit held the game against its own plan; this one against the first game. Both were measured the same way (DESIGN.md, section 0): a bot
that never aims, looking through the game's camera. **RAVEFORM 2 played the song and had lost the swarm:** 4 to 18 enemies on the screen where the first
game has 35 to 145, 155 to 650 kills a minute where it has 6,500, one intensity for a whole part where it breathes (groove, build, drop, break), the
first drop after 53 to 109 seconds or never, no pick-ups, a multiplier that ended at ten. What was built:

- **The swarm** (`sim/swarm.cpp`): CRACKLES, small lights that dance in figures (the first game's shapes, waves, galaxies, streams along the groove,
  spears), turning into the next one on every bar line. The director keeps so many near the ship. Shots go through them. Twelve facets each: the Moto
  draws hundreds without losing a frame.
- **Groove, build, drop, break** in both parts (8 or 12, 4, 8 bars): the swarm gathers round the rim on both sides like a clock, the curtain closes in and
  rises, the last bar is counted down, then the beat drops by itself and they pour in, another tide on every bar. DROP can be pressed after three bars of
  the build, and at full hype anywhere. The bar at the top shows the form ahead. The band grows inside a part too.
- **Singles**, the first game's boosts: ten small records to fly over (`kSingle`), and a golden enemy in part 2 with one inside.
- **The chain:** every note gathered makes everything worth one times more, without an end; a hit halves it. A set scores about a billion.
  Certifications go by the record's own part of it, set anew from the steady bot's runs.
- **Measured:** 38 to 120 on the screen, 300 to 490 as it drops, 1,300 to 10,000 kills a minute, first drop after 23 to 31 seconds in every run; hits as
  before or fewer (the clumsy bot 1 to 4 a record, whole sets won by both). B2B in step (30 comparisons, no repair), every run repeatable.
- **On the Moto:** the heaviest scenes (a climb with its full curtain, the drops of records 7 and 10 with fourteen cuts and two singles, part 2 of record
  9): 59.9 frames a second, none late, GPU 13.4 to 14.0 ms, sound 19 to 43 % of its time. GitHub's APK by touch from the first record's lead-in through
  both drops, a single, the calm and a REWIND in the headliner's fight: none late, no dropouts, 37 ms to the ear, 51 to 53 to the glass. The
  simulation's bits on its ARM as on the PC.
- Playing slowly by touch showed what the bots never would: a drop earns several cuts and the calm offered them all, a minute of standing still. It
  offers one now (as the first game's break), the others open in the next fight.
- With the swarm QUILLS (+55 % kills) and ENCORE (+99 % score) stood far out and are weaker now. One pot of colour for all who fall: in LOCKED GROOVE's
  drop their ink had turned the whole floor pale.

## The owner's third verdict (2026-12-23): the bullets are the tune, kicks come from cuts; the game against its plan (build 49)

"You missed that the main notes should be the bullet notes like Raveform 1", "drum kicks should only come from powerups, otherwise the kicks
should be quiet", "then audit against the plan, then fix, then release".

- **The tune is the ship's.** In play the song's lead and running line are silent; the shots play every note of the tune, on both sides, in a drop,
  at every gear: checked note by note (`raveform2_headless played`: none missing, none without shots, at most a sixteenth late). They stand 4.5
  to 6 dB under the whole (`scripts\shots-mix.ps1`; the first game's lead: 4.5 to 8). LISTEN and the menus play the song by themselves.
- **The kick is a hint** (-12 dB in play, -6 in a drop, the bass up to fill the bottom); SIDECHAIN brings the big one on the song's own steps.
  Thumps of enemies' blasts, landings and headliners' steps are down 6 to 9 dB and several on one beat are one.
- **The audit: every sentence of DESIGN.md against the code.** Not true, now true: SILENCE eats the song layer by layer (drums, bass, chords, pads:
  a broken shard gives its layer back); waves are told a beat ahead, their gap marked; every hit on a headliner is heard (soft place: a tick in
  key, armour: a knock); MIRRORBALL hands shots back; the last blow is in slow motion; a rewind with every record (the owner's rule for the
  first game); a line about flashing lights before the first record; SLIPMAT, HEADPHONES, ENCORE are instruments, STEREO, CROSSFADE, BACKSPIN
  and SAMPLER are heard; no accent within 0.13 (OKLab) of the danger colour (ten sides changed). The rest was the plan's text: corrected.
- **No trap among the cuts,** measured (`scripts\worth.ps1`, the steady bot, third dot against none; the doubtful ones with 32 seeds on three
  records). STEREO was close to one: ghosts used up the shots. Now every hit also strikes the nearest on the other side (+5 % kills). The
  cymbals of HI-HATS circled where no enemy came: they leap out on their notes (+2 %, and they still cut bullets). DELAY, BLOT and SAMPLER are
  stronger; HYPE MAN stood out (+78 % kills) and is weaker (+39 %). The others: up to +27 % kills and +17 % score; what protects (SLIPMAT,
  HEADPHONES, BACKSPIN, REWIND) shows nothing with a bot that is hardly ever hit.
- Effects stand 4.7 to 12 dB under the song (`scripts\mix.ps1`, headliners too): the same effect several times on one moment is one sound now.
- Balance after all of it: whole sets won by both bots, scores within 9 % of the certifications' par. All ten songs: roughness 0.018 to 0.036.
- **On the Moto, GitHub's APK by touch,** title to the headliner of the first record: 59.9 frames a second, none late, no dropouts, sound 5 to 18 % of
  its time, 37 ms to the ear, 50 to 53 to the glass. SILENCE and a drop of record 7 with sixteen cuts aboard: 0 of 719 frames late, GPU 13.8
  and 14.2 ms, sound 28 % (peaks 62 %). The simulation's bits on its ARM as on the PC (20 of 20). B2B on the PC: no repair, no stall.

## The owner's second verdict (2026-12-23) and the answer (builds 36 to 45)

"Auto fire fires at the same speed as using the thumbstick unlike raveform 1. Flip is in the wrong spot. Bullets and everything else don't
seem to go with the beat. Did you analyze Raveform 1 well enough to understand what was unique about it?" No: only its music had been
studied. Its GAME_DESIGN.md holds the owner's play tests; what follows comes from there.

- **Sound broken on the GitHub build (36):** the engine renders 32 samples at a time; a phone that asks for another amount (the Moto: 240) got
  16 samples of silence through the filters 200 times a second. Every render on the PC had used multiples of 32. `raveform2_headless asks`
  proves the sound is the same however it is asked for.
- **Two gears (37):** thumb 4, 6, 8, 12 shots a beat, by itself half of it; every shot is a note, the one on the beat is heavy.
- **FLIP and DROP (37)** stand above and beside the aiming thumb, not under it.
- **On the beat (37):** groups land together, what the needle touches fires on the next beat, bullets leap on the beat; the picture is drawn
  for the moment it reaches the glass (measured with VK_GOOGLE_display_timing: about 50 ms on the Moto, 37 to the ear).
- **The music you build:** notes, levels, three rings in the field, nine cuts that are instruments, their patterns on the label.
- **Mashups:** nine, named on the signs of their halves. No cut is a small percentage any more. The tempo climbs from 110.
- **Balance** (bots that never aim, CLUB, whole sets with their own cuts: `scripts\balance.ps1 -Set`): the clumsy one finished all six, 1 to 12
  hits a record; the steady one 0 to 1. Cuts: 8 to 10 in the first record, 3 to 5 in the last, about 51 by then. 1 to 3 drops a record,
  headliners 25 to 67 seconds. Before that was tuned the end of a set was no danger at all: test whole sets, not only single records.
- With the whole band at two dots all ten songs measure like the first game's (roughness 0.019 to 0.034); effects 6 to 7 dB under the song.
- **On the Moto, by touch, the APK players download (build 42):** title, both flips, thumb, notes, signs, a cut taken by a tap and the next one
  right after it, a record of AFTERHOURS with a full crate: clean, 59.9 frames a second, none late, no dropouts, 37 ms to the ear, 49 to
  53 to the glass. The simulation's bits are the same on its ARM as on the PC (20 of 20 runs).
- The heaviest scenes there (drops of records 7 and 10, THE CHOIR, seven mashups at once): GPU 13.5 to 15.2 ms, no late frame of 719. The
  sound took up to 114 % of a buffer at its peaks, though nothing dropped out: with everything aboard all 96 voices played all the time. Now
  (build 45, GitHub's APK played on the Moto before it was published) the ship's instrument plays at most eight notes a beat, however fast it fires; its other voices join on the sixteenths; and the engine
  lets go of the least audible voices when a buffer takes more than three quarters of its time (`Engine::live`, never in renders). Same
  scenes: 33 to 37 % on average (from 40 to 52), peaks up to 68 %.
- Certifications: with more falling than before, a bot that never aims made GOLD nearly everywhere and DIAMOND on two records. They are set by
  the steady bot's measured scores now (GOLD 85 %, PLATINUM 135 %, DIAMOND 190 % of them): measure again after a change to the rules.
- An overloaded PC stops the whole emulated Android, which then closes the game: no crash of ours. Read `dumpsys activity exit-info` first.

## The owner's first verdict (2026-12-23) and the answer (build-27)

- **"Some of the music is pretty harsh and not melodic and pleasant like raveform 1."** Measured against the first game's ten approved
  tracks (`tools\pleasant.py`), the melody and chords (250 to 2500 Hz) were 3 to 8 dB too quiet, bass and hats too loud, everything about
  3 dB too loud and squashed; side A kept its tune for the highest intensity; WARPED and LOCKED GROOVE rubbed in the Phrygian mode; WHITE
  LABEL's tune was a sixteenth short and drifted against its chords. All ten songs were written again: the tune from the first bars on, a
  running line of chord notes, held chords; no acid, growl or hoover; new basses, plucks and leads. Now: -12.2 to -13.3 LUFS in full
  play, about -10 in the drops, melody and chords where the approved tracks have them, roughness 0.023 to 0.040 (theirs 0.028 to 0.048),
  tunes 78 to 100 % on notes of their chords. In real play guns, hits and needle notes sit 5 to 6 dB under the song.
- The effects too, measured one by one (`tools\shots.py`): the laser's zap was the roughest sound of the game (0.26, now 0.10), the
  flip's whoosh and scratch and the spark were mostly above 6 kHz, the chimes stood on one note whatever the song's key. Softened, and
  everything with a note follows the song's key; what breaks in a row climbs the song's scale. Every side of every song has the approved
  tracks' share between 2.5 and 6 kHz (`kPresence` in `levels.inc`).
- **"The main ship needs to not look like a traditional airplane."** It is a crystal now, cut like a record needle's diamond, floating in a
  ring that is open in front; the ring is its cells.

## Builds 25 to 32 were broken on Adreno phones (found by the owner, fixed in build-34, 2026-12-23)

The owner: "Doesn't look very good on the moto, I think it's artifacting all over the place". Tiles of garbage, streaks, wrong colours on
the Adreno 619, only in the APKs GitHub built; every build made on the PC was fine there, and the emulator showed nothing. GitHub's NDK
has a glslc of 2022 whose optimizer folds a*b+c into `Fma`: 496 times in our shaders, and that driver gets it wrong. Proved on the phone
with three sets of shaders: the NDK's (broken), the same with only `Fma` taken out (right), the PC's (right). APKs embed the compiled
shaders that were tried on a phone now (`shaders/spv`). The mistake behind it: the APK GitHub had built was never run on a real phone
before it was called done.

Build-34 from GitHub on the Moto: title, play, flip and the end of a run by real touch, all clean. The same code measured there: 59.9 FPS
with no late frame of 659 in play, in a drop and on the bright side, GPU 12.8 to 14.7 ms; sound 0.18 to 0.43 of its time, worst buffer 0.89
with three in reserve, none late.

## The updater, tested (2026-12-23)

On the emulator (Android 15), with the published APKs: build-27 found build-29, asked once for Android's permission, downloaded,
checked, installed, "App installed" - Open - BUILD 29 in the settings, no button any more. Found there: one failed request at the start
(no network yet, an answer cut short) meant no button until the next start. It asks again now, five times in three minutes, and when the
player comes back to the game after a while; and it goes on by itself once the permission is given.

## Done

- **LACQUER**: Vulkan 1.1 renderer; the record as a simulated surface (wave equation, liquid of light or ink, GPU particles), two
  looks at every pixel with flips and splits between them, mirror, light probe, bloom, four quality tiers. Validation clean on all.
- **STYLUS**: ten songs with two sides and a drop each, 58 one-shots, all synthesised; a master chain for phone speakers; rewind,
  muffle, build and platter effects. On Android its own AAudio output, which measures the delay to the ear.
- **Simulation**: 21 enemies, 24 cuts, 10 headliners, the drop's flood, a side that ends, rewinds, three difficulties; two players
  (revive a partner by standing by them for four beats; both flip on one beat: BACK TO BACK).
- **Game**: title, crate, play, choosing cuts, results with certifications, settings, pause; THE SET, AFTERHOURS, LISTEN, B2B; first
  hints; a fair kit when starting at a later record (the player's own from their last set, else what a set would have brought).
- **B2B**: lockstep over ENet on one Wi-Fi; booths found by broadcast or by their number; the guest's music follows the host's by at
  most half a percent of speed; worlds compared every two seconds and repaired from the host if they ever differ.
- **Android**: loading screen while pipelines compile on four threads; quality chosen by GPU, lowered when frames come late, and
  remembered; life cycle; adaptive icon with a themed layer.

## Measured

- **Sound**: see the verdict above; peaks at -0.4 dB. `scripts\ears.ps1` (every song, a minute) and `scripts\mix.ps1` (real play) repeat it.
- **Motorola One 5G Ace** (Adreno 619, 60 Hz, tier 0: 1200x540 filled up to 2400x1080), GPU a frame: 13.3 ms in ordinary play with
  smoothed edges, 14.8 in a drop with both worlds on the screen (it was 30 to 37 at first). Five and a half minutes through every
  screen, a whole record, its headliner and drops: 59.7 FPS, 5 late frames of 19,717, no late sound buffer, memory flat at 185 MB,
  half a degree warmer. CPU 2.0 to 2.9 ms a frame.
- The other tiers on it, for judging faster phones: LOW 13 ms, MEDIUM 23, HIGH 40, the full path (PC only) 100 and 159.
- Its sound: 0.25 to 0.36 of the time in a drop, a worst buffer of 0.9 bursts with three in reserve, none late; 37 ms from filling a
  buffer to hearing it, measured and followed by the picture. First start ever: 1.1 s for all pipelines, 1.3 s to the title.
- PC (RX 9070 XT, 2400x1080), GPU a frame: tier 0 0.25 ms, tier 1 0.4, tier 2 0.8, tier 3 1.3 (in a drop).
- Balance on CLUB with the new tunes (the note enemies stand on them), 72 runs a record: the clumsy bot (slow, sees little, never aims)
  finishes 81, 86, 92, 56, 72, 42, 68, 65, 53 and 64 % of records 1 to 10. The steady bot finishes every one, WAREHOUSE too.
- A whole set through every screen by itself (`--flow`): no fault, GOLD or PLATINUM on all ten.
- B2B on one PC: 3 to 12 ms between the two musics, hands 83 ms ahead; with an uneven link (13 to 76 ms) and an overloaded PC, a
  whole record and 92 comparisons without a difference. Between the Moto and the PC over Wi-Fi: 110 seconds, 55
  comparisons without a difference, 4 to 12 ms apart, one waiting frame on the phone. (Two earlier runs had pauses of one to three
  seconds that this one did not: the log now says whose silence or whose long frame it was.)
- The simulation's bits: all ten records from the first beat to the last, with one player and with two, equal on ARM and x86.

## Found by filming real play and fixed

- In a drop's crowd the notes the needle plays on the enemies stood 8 dB over the song (up to 47 voices) and buried its bass. One of
  each pitch at a time now, softer the more there are, and held 10 dB under the song; the drop itself is 2 dB louder.
- Noise up to the very top (20 to 24 kHz only 13 dB under the bass): hiss on headphones. The master rolls off above 16 kHz now (35 dB
  under), bursts lose some of their top, the crackle's pops are round.
- The title's name turned dark before the sky behind it had turned bright.

## Found on the phone and fixed

- The GPU hung in every multisampled pass: none on Adreno, edges are smoothed as the picture is put on the screen (on the lowest
  tier only while one world is showing).
- Pieces of the crowd and the bars missing in whole tiles: vertex shaders with constant arrays. Corners are computed now.
- The drop cost 21 ms against 12 in ordinary play: every pixel computed both worlds. Patches, tiles and models are sorted by world.
- Thin lasers broke into dashes; a light cone ended in a hard edge; the score was dark on dark while a flip was still climbing the
  sky; the crate could name the side that was not playing.
- B2B against the PC: the worlds drifted apart (ARM fuses multiply and add; the simulation's sine was built without the flag that
  forbids it), and after a repair ENet threw the hands away for half a minute (its throttle). When one side stood still for two
  seconds, the guest followed old news and jumped five beats ahead and back. All fixed, each has a test.

## Found on the emulator and fixed

- The system recreated the activity at launch (SIM region arriving) and the game closed: every configuration change is handled now.
- A sound was played while another thread still drew it: each is published when finished.
- The ripples exploded below 40 frames a second: steps by time, never too large. All that pours into the liquid counts by time.
- The lowest tier bound an image never drawn.

## Open

- The owner's ears and thumbs.
- The owner tests by hand on other phones (2026-12-23): no phone tests from here unless asked or to check a reported fault.
- Fast phones (HIGH and ULTRA, 120 Hz) are estimated from the Moto's numbers, not measured: the OnePlus 12R only when the owner says so.
- B2B between two real phones (tried: phone and PC, emulator and PC, two PCs).
- GitHub Pages, Netlify, a store: not asked for.
