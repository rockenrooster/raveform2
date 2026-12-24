# RAVEFORM 2 — notes for Claude sessions

The sequel to `..\Raveform`: a twin-stick rhythm shooter on a giant record with two sides. Read `docs/DESIGN.md` (vision, rules,
the ten records), then `docs/PROGRESS.md` (what is done, measured, decided, open). Everything is made in code: models, typefaces,
music, sounds, icon. The engines are this project's own: LACQUER (Vulkan 1.1 renderer) and STYLUS (synthesis at 48 kHz).

## Commands (PowerShell 7, repo root; every script dot-sources `scripts\env.ps1`: 4 cores, tool paths)

| Task | Command |
|---|---|
| Platform libraries at pinned commits (SDL3, volk, ENet, Vulkan headers) | `scripts\fetch-deps.ps1` |
| Build the desktop game and tools (`dev` = RelWithDebInfo). Do not pipe it through `Select -Last`: errors get lost | `scripts\build.ps1 [-Target raveform2,raveform2_headless,raveform2_forge]` |
| One picture (`captures\name.jpg`), or a strip | `scripts\shot.ps1 name -NoBuild -A '--scene play --record 3 --phase boss --at 12 --bot steady --seed 5' -Frames 60 [-Strip 9 -Step 14]` |
| A film with its own sound (silent on the PC; also the way to measure the mix of real play: `tools\hear.py` on its sound) | `scripts\film.ps1 name -Seconds 12 -A '--scene play --record 7 --phase part2 --at 0 --cuts hype --bot steady --seed 5 [--music 0\|--effects 0]'` |
| The trailer (75 seconds, eight scenes; about five minutes to make; one scene again: `-Only c6`) | `scripts\trailer.ps1` |
| Every screen | `scripts\shots.ps1 [-Names title,crate,drop] [-Record 5]`; side by side: `sh tools/sheet.sh out.jpg columns width a.jpg b.jpg ...` |
| Play it on the PC (a window, sound: only when the owner asks) | `build\dev\raveform2.exe` |
| Balance: bots play every record | `build\dev\raveform2_headless.exe sim [--record n] [--seeds n] [--skill -1..2] [--level 0..2] [--set] [--why] [--trace]` |
| Balance in half a minute: both bots on all ten records; `-Set`: whole sets that carry their own cuts (what players do) | `scripts\balance.ps1 [-Seeds 16] [-Level 1] [-Skills -1,0] [-Set]` |
| The APK as GitHub builds it, on the phone, before players get it (branch `next`, nothing published) | commit, `scripts\try-release.ps1 -Install`, play it with `hands.ps1`, then `Invoke-RvGit push origin HEAD:main` |
| A song with the player's whole band at a level; the sound for any size of request | `raveform2_headless.exe song n A 2 9 out.wav band 2`; `raveform2_headless.exe asks` |
| What the sound costs: every part alone, the dearest 20 ms of all together (Mcycles on this PC) | `raveform2_headless.exe cost 9 drop 4 band 4`; in play on a phone: `phone-bench.ps1` prints load, peaks and who held the voices |
| B2B on this PC: two copies with bots over the loopback network; `-Extra '--net-lag 45'` makes it uneven | `scripts\two.ps1 [-Seconds 60]`; what both see: `scripts\two-shot.ps1` |
| A whole set through every screen, automatically | `build\dev\raveform2.exe --offscreen --silent --fixed --fresh --bot steady --flow` |
| Determinism | `build\dev\raveform2_headless.exe same`; the same bits on a phone's ARM: `scripts\same-phone.ps1` (after an APK build) |
| Sound into files (the PC stays silent) | `raveform2_headless.exe song n A\|B\|drop level seconds out.wav`, `demo n out.wav`, `medley out.wav`, `shots out.wav`; `python -I -B tools\hear.py x.wav --png x.png` |
| After a change to a song, an instrument or a level: everything measured into place again and built (a minute and a half, in the background) | `scripts\tune-up.ps1` (= `levels.ps1`: parts to their role's loudness, every pitch of the ship's instruments to one strike; then `shots-mix.ps1 -Write`: the tune in front) ; one song's parts: `raveform2_headless.exe parts n` |
| The tunes bar by bar, note names; do they sit in their chords | `raveform2_headless.exe lines [n]`; `raveform2_headless.exe check` |
| Do the songs still please, as in play (the shots are the tune, the kick is quiet)? Against the first game's ten approved tracks; are the scores right | `scripts\ears.ps1 [-Songs 2,4] [-Level 2] [-Shots 4] [-Band 2]`; `raveform2_headless.exe check` |
| **Do the bullets sing?** In a bot's real play, for every bullet: how far its note stands in front of everything else at its moment, on a phone's speaker too, how even they are; the first game's figures are in the tool | `scripts\who-sings.ps1 [-Records 1,4,8] [-Phase part2\|drop\|boss] [-Side B]` |
| Is every shot of every gear the right note of the tune, and no note without a shot | `raveform2_headless.exe played [n]` |
| **Can you tell who is who?** In a bot's real play on all twenty sides: how far every enemy stands out from what is round it, from our bullets, the notes, what hurts (a minute; after any change to colours, light, effects, the floor) | `scripts\who-is-who.ps1 [-Records 1,5] [-Name now] [-Pictures]` |
| Does what glides glide on a phone's glass? A development APK with `--seconds 16`: its `RVBENCH {"glide":...}` line has the pictures in which the needle stands still or leaps | `scripts\phone-bench.ps1` as below |
| What each cut and mashup is worth (no trap among them) | `scripts\worth.ps1 [-Records 3,6] [-Seeds 6]` |
| **The spirit in numbers:** how full the screen is, kills a minute, the first drop, who hits whom (DESIGN.md section 0 has the first game's) | `raveform2_headless.exe sim --record 3 --seeds 8 --skill 0 --why`; bar by bar: `--seeds 1 --trace` |
| Which effects make the noise in a scene | `scripts\loud.ps1 -Record 5 [-Phase boss]` |
| Every effect by itself: loud, bright, rough | `raveform2_headless.exe shots each build/ears/shots; python -I -B tools\shots.py build/ears/shots src/audio/shots.h` |
| Play against the song (guns, hits, needle notes) | `scripts\mix.ps1 -Records 1,5 [-Phase drop]`: effects belong 5 dB or more under the song |
| Models and typefaces after a change in `src\forge` | `build\dev\raveform2_forge.exe assets models\|font` (a third argument names the only models sculpted finely, for drafts; a fourth, `keep`, leaves all others as they are: `assets models ship,shipcore,shipblader,shipbladel,shipclawr,shipclawl keep`) |
| The app icon | `python -I -B tools\make_icon.py --install` |
| The compiled shaders the APKs embed, after a change to one | `scripts\shaders.ps1` (commit `shaders\spv` too) |
| APK (never edit `src`, `shaders`, `assets` while it runs) | `scripts\build-android.ps1 [-Config dev\|release] [-Emulator]` -> `build\apk\` |
| This project's emulator (off screen, silent) | `scripts\emulator.ps1` / `-Stop`; drive it: `scripts\emu.ps1 -Install -Start -A '...' -Do 'tap 1200 900; wait 2; shot a; log'` |
| The shared phone | `scripts\phone.ps1 -Install -A '...' -Wait 25 -Shot x`; several measurements in one turn: `scripts\phone-bench.ps1 -Apk build\apk\raveform2-dev.apk -Runs 'name\|args',...` |
| Real touches on it | `scripts\hands.ps1 -Install -Clear -Start -Hold -Do 'wait 6; shot a; tap 1200 926; swipe 500 800 700 640 1500; key BACK; home; front; log'`; the last call without `-Hold` |
| A test build beside the released app (another signature cannot replace it) | `$env:RV_APP_ID_SUFFIX = '.dev'` before building and before the phone scripts |
| Publish: push to main (notes, `scripts\`, `tools\` alone make no build: see the workflow's `paths`) | `. scripts\env.ps1; Invoke-RvGit push origin main`: Actions signs it and releases `build-<commits>` in about two minutes; players get it through the title's UPDATE button |
| Test the updater: the working copy as an older, properly signed build, then tap UPDATE | `scripts\build-android.ps1 -Config release -Number 28`, install `build\apk\raveform2-release.apk` |
| See the UPDATE button without a newer release | `--newest 99` (desktop or a debuggable build) |
| Android's own dialogs over the game (installer, permission), while `hands.ps1 -Hold` holds the lock | `scripts\phone-ui.ps1 [-Tap 'Update'] [-Shot x]` |
| The readme's pictures | `scripts\pictures.ps1`, look at `captures\rm_sheet.jpg`, then `-Install` |
| B2B between it and this PC (same commit on both) | `scripts\two-phone.ps1 -Seconds 75 [-Apk build\apk\game.apk]` |

Arguments (argv; on Android the `args` extra of debuggable builds): `--scene game|play|look|low|sheet`, `--record 1..10`, `--phase
part1|pick1|part2|pick2|bossin|boss|drop|runout`, `--at beats`, `--screen title|crate|settings|pause|result|over`, `--cuts
harmony:3,hi-hats:2,hype_man:1,laser_show,rainbow|random:8|hype` (singles too: they are given after `--at`), `--bot steady|child|new`, `--seed n`, `--tier 0..3`, `--seconds n` (measure, log `RVBENCH`),
`--taught` (no hints), `--side A|B`, `--shot x.png --frames n`, `--strip n --strip-step n`, `--res WxH`, `--fixed`, `--fresh`, `--no-hud`, `--no-audio`,
`--silent`, `--offscreen`, `--validate`, `--flow`, `--net host|join:a.b.c.d`, `--net-lag ms`, `--net-wrong steps` (a guest that goes
wrong on purpose), `--net-freeze ms` (one that stands still once). For measuring: `--without disc,sky,crowd,bars,mesh,parts,beams,sprites,liquid,bloom,needle`, `--breath 0.5..1`, `--msaa n`,
`--smooth 0..2`, `--mirror f`, `--full`, `--lite`.

## Owner's rules

- Visuals and sound must wow: the bar is above the first game. Engines from scratch, no engine code from the other games.
- Beatable with the auto-aim alone (the bots never aim). No subagents unless asked.
- PC runs silent and off screen, at most 4 cores; no web build on the PC; own emulator only, shut down after use.
- Phones are shared: `-s <serial>` always, the lock in `..\Raveform\captures\locks\`, never over another app, force-stop only
  `dev.raveform2.game`. The OnePlus 12R only when the owner says so.
- Never write into a sibling game's folder. GitHub releases have the owner's yes (2026-12-23: "Publish it"); Pages, Netlify or a store do
  not. The release key is in `keys\` (ignored by git) and in `..\_backups\Raveform2\keys\`: never a new one, never print it. No personal
  details, addresses or phone serials in what is pushed (serials: `scripts\devices.ps1`, ignored).
- The first game's play-test rules hold here too: `..\Raveform\docs\GAME_DESIGN.md` (read-only) is the list, `docs/DESIGN.md` 4, 7 and 8 say what
  was carried over. Above all: by itself the ship fires at half the thumb's rate; everything keeps the beat; upgrades come in the field,
  are felt at once, seen and heard; the game shows what combines; the tempo starts at 110 BPM and climbs.
- **Keep the spirit of the first game** (the owner, 2026-12-23): DESIGN.md section 0 says what it is, with numbers. A screen full of small enemies that the
  player mows down, the song's own build and drop, pick-ups, big numbers, easy.
- **Every bullet is a full note of the main tune, and nobody else plays one** (asked for three times, 2026-12-23: DESIGN.md section 8). Average loudness proves
  nothing here: run `who-sings.ps1`. The big kick drum comes from a cut (SIDECHAIN), all other kicks and thumps stay quiet.
- **Who is who** (the owner, 2026-12-23: "hard to tell apart what are enemies and what are my bullets"; DESIGN.md section 10): the enemies of a side wear a colour
  that nothing else on it has (`SidePal::foe`), solid, with a dark line, mirroring nothing; ours is white light on A and ink on B; what the game gives is gold; the
  floor and its liquid stay calm. No effect may take an accent for an enemy or a bullet: use `foeBody`, `foeHeart`, `ours`, `gift` in `view.cpp`, then run
  `who-is-who.ps1`.
- **Nothing big may move in steps.** The needle glides, under the vinyl; the beat is in its light ("why is the record laser thing so jumpy", 2026-12-23).
- Music: melodic and pleasant like the first game's, never harsh. The ship: a starfighter in the first
  game's style (its dart, with burning edges), nothing that looks like an airplane.
- You cannot hear or see motion: report measurements, not that something sounds good.

## The renderer on a phone (what it took on an Adreno 619)

- APKs embed `shaders/spv`: compiled on this PC by `scripts\shaders.ps1` (build-android.ps1 runs it), committed with the shaders, never
  compiled by GitHub. Its NDK's glslc of 2022 folds a*b+c into the `Fma` instruction, and an Adreno 619 draws garbage with it: builds 25
  to 32 were unplayable there while every local build was fine. CMake refuses a stale folder; `--spv folder` tries others on a phone.
- A release counts as tested when the APK that GitHub built has run on a real phone. The emulator draws with the PC's GPU: it proves
  nothing about a phone's driver.
- Tiers 0 and 1 are the light path (`disc_lite`, a small sky, chrome from the probe, a grade at the scene's size).
- Never a multisampled pass on an Adreno (the 619's driver hangs the GPU) and never a constant array indexed by the vertex (its
  tile renderer drops geometry from whole tiles): `corner()` in `common.glsl`.
- While both worlds are on the screen, `Renderer::worldOf` sorts the record's patches, the sky's tiles and the models by the world
  they show; only the strip along the border runs the shaders that know both. Its rules must stay those of `sideB()`/`border()`.
- `App::breathe` shrinks the scene when frames come late, then goes a tier down and remembers it. `App::guard`: a start that dies
  early makes the next one more careful.

## Conventions

C++20, no exceptions, no RTTI, warnings are errors. `src/sim` is deterministic (120 steps a second of song time, own
trigonometry, no allocation, `World` is one flat struct copied whole for REWIND), also between ARM and x86: everything but the
sound and the forge is built with `-ffp-contract=off`, and shared inline maths is `RV_INLINE`. `World::evs` is reset by the caller before each
step; the caller performs the rewind on `Ev::RewindUse`. What is poured into the liquid every frame goes through
`DrawList::pour*` (scaled by frame time); what happens once is added whole. The sound thread never allocates or locks; when it runs short of time it lets go of the least audible voices (`Engine::live`). Text on
screen: capitals, digits and common punctuation only. A weapon that acts by itself does it on its instrument's steps: one table,
`src/core/band.cpp`, for the rules, the sound and the label. Marks on the record (`kFloor*` sprites) ride its waves in `sprite.vert`.
