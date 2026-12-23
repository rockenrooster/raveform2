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

- Music: -8.4 to -9.9 LUFS (louder moments), peak -0.4 dB; the kick stands 7 to 13 dB over the bass in the four-to-the-floor songs.
  Against the first game's medley: 235 partials at once instead of 144, wider, brighter, 4 dB louder at the same crest factor.
- PC (RX 9070 XT, 2400x1080), GPU a frame: tier 0 0.33 ms, tier 1 0.59, tier 2 1.1, tier 3 1.5.
- Balance, 24 runs a record on CLUB, the clumsy bot (slow, sees little, never aims) finishes: 20, 22, 21, 13, 15, 6, 10, 9, 13, 10
  of 24 for records 1 to 10. The steady bot finishes every record and whole sets, on WAREHOUSE too.
- A whole set through every screen by itself (`--flow`): no fault, GOLD or PLATINUM on all ten.
- B2B on one PC: 3 to 12 ms between the two musics, hands 83 ms ahead; with an uneven link (13 to 76 ms) and an overloaded PC, a
  whole record and 92 comparisons without a difference.

## Found on the emulator and fixed

- The system recreated the activity at launch (SIM region arriving) and the game closed: every configuration change is handled now.
- A sound was played while another thread still drew it: each is published when finished.
- The ripples exploded below 40 frames a second: steps by time, never too large. All that pours into the liquid counts by time.
- The lowest tier bound an image never drawn.

## Open

- Performance, sound delay and feel on a real phone (the Moto was in another session's hands all night).
- B2B between two real phones.
- The owner's ears and thumbs.
