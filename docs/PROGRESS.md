# Progress

Started 2026-12-22. Version 0.1.0, nothing published, no release key made (both are the owner's to decide).

## Done

- **LACQUER**: Vulkan 1.1 renderer; the record as a simulated surface (wave equation, liquid of light or ink, GPU particles), two
  looks at every pixel with flips and splits between them, mirror, light probe, bloom, four quality tiers. Validation clean on all.
- **STYLUS**: ten songs with two sides and a drop each, 58 one-shots, all synthesised; a master chain for phone speakers; rewind,
  muffle, build and platter effects. On Android its own AAudio output, which measures the delay to the ear.
- **Simulation**: 21 enemies, 24 cuts, 10 headliners, the drop's flood, a side that ends, rewinds, three difficulties; two players
  (revive a partner by standing by them for four beats; both flip on one beat: BACK TO BACK).
- **Game**: title, crate, play, choosing cuts, results with certifications, settings, pause; THE SET, AFTERHOURS, LISTEN, B2B; first
  hints; a fair kit when starting at a later record (the player's own from their last set, else two cuts a record).
- **B2B**: lockstep over ENet on one Wi-Fi; booths found by broadcast or by their number; the guest's music follows the host's by at
  most half a percent of speed; worlds compared every two seconds and repaired from the host if they ever differ.
- **Android**: loading screen while pipelines compile on four threads; quality chosen by GPU, lowered when frames come late, and
  remembered; life cycle; adaptive icon with a themed layer.

## Measured

- **Real play, with everything that sounds in it** (`film.ps1`, twelve seconds a record): -10.1 to -12.0 LUFS in ordinary play, -9.6 to
  -10.1 in every record's drop, peak -0.4 dB; the bass or the sub is the loudest band in eight of the ten drops (within 2 dB in the other two).
- Music alone: -8.4 to -9.9 LUFS (louder moments), peak -0.4 dB; the kick stands 7 to 13 dB over the bass in the four-to-the-floor songs.
  Against the first game's medley: 235 partials at once instead of 144, wider, brighter, 4 dB louder at the same crest factor.
- **Motorola One 5G Ace** (Adreno 619, 60 Hz, tier 0: 1200x540 filled up to 2400x1080), GPU a frame: 13.3 ms in ordinary play with
  smoothed edges, 14.8 in a drop with both worlds on the screen (it was 30 to 37 at first). Five and a half minutes through every
  screen, a whole record, its headliner and drops: 59.7 FPS, 5 late frames of 19,717, no late sound buffer, memory flat at 185 MB,
  half a degree warmer. CPU 2.0 to 2.9 ms a frame.
- The other tiers on it, for judging faster phones: LOW 13 ms, MEDIUM 23, HIGH 40, the full path (PC only) 100 and 159.
- Its sound: 0.25 to 0.36 of the time in a drop, a worst buffer of 0.9 bursts with three in reserve, none late; 37 ms from filling a
  buffer to hearing it, measured and followed by the picture. First start ever: 1.1 s for all pipelines, 1.3 s to the title.
- PC (RX 9070 XT, 2400x1080), GPU a frame: tier 0 0.25 ms, tier 1 0.4, tier 2 0.8, tier 3 1.3 (in a drop).
- Balance, 24 runs a record on CLUB, the clumsy bot (slow, sees little, never aims) finishes: 20, 22, 21, 13, 15, 6, 10, 9, 13, 10
  of 24 for records 1 to 10. The steady bot finishes every record and whole sets, on WAREHOUSE too.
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
- Fast phones (HIGH and ULTRA, 120 Hz) are estimated from the Moto's numbers, not measured: the OnePlus 12R only when the owner says so.
- B2B between two real phones (tried: phone and PC, emulator and PC, two PCs).
- Publishing, and the release key (without it the release APK is signed with the debug key: do not hand that one out).
