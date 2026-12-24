<p align="center"><img src="docs/pictures/icon.png" width="132" alt=""></p>

<h1 align="center">RAVEFORM 2</h1>

<p align="center">
  <b>Every record has two sides.</b><br>
  A rhythm shooter on a giant spinning record. Side A is midnight: black vinyl, neon, lasers. Side B is the morning after:
  pearl, ink, a pale sun. Press FLIP and the whole world turns over under you, music included. Press DROP and both sides
  happen at once.
</p>

<p align="center">
  <a href="https://github.com/rockenrooster/raveform2/releases/latest/download/raveform2.apk"><img src="https://img.shields.io/badge/Download-Android%20APK-17dee0?style=for-the-badge&logo=android&logoColor=white" alt="Download the Android APK" height="40"></a>
</p>

<p align="center">
  <a href="https://github.com/rockenrooster/raveform2/releases/latest"><img src="https://img.shields.io/github/v/release/rockenrooster/raveform2?label=latest%20build&color=d16bf1" alt="Latest build"></a>
  <img src="https://img.shields.io/badge/Android-10%2B%20(Vulkan)-3ddc84" alt="Android 10 or later with Vulkan">
  <img src="https://img.shields.io/badge/C%2B%2B20-Vulkan%201.1%20%C2%B7%20SDL3-5c7cff" alt="C++20, Vulkan 1.1, SDL3">
</p>

<p align="center"><img src="docs/pictures/drop.jpg" width="860" alt="The drop: the dark side and the bright side of the record at once, a torn border between them"></p>

## Play

Download **[raveform2.apk](https://github.com/rockenrooster/raveform2/releases/latest/download/raveform2.apk)** on your phone and open it
(Android asks once to allow installs from your browser). Android 10 or later, 64-bit ARM, Vulkan 1.1. Headphones on. When there is a
newer build, the title shows an UPDATE button.

It is the sequel to [RAVEFORM](https://github.com/rockenrooster/raveform).

## How to play

- **Left thumb flies.** The ship fires by itself, on the beat. **Your shots are the tune**: every one is its next note, and nobody else plays
  it. Aim with the right thumb and you fire twice as fast.
- **The Needle** sweeps round the record. What it touches answers on the beat, and fires. Each side has its own Needle.
- **FLIP**: the crowd near you is thrown in the air, the bullets round you are gone. On the beat it is **in the mix**: wider, harder, and
  ready again at once.
- **The swarm** dances over the record in hundreds of lights. Mow it down.
- The song climbs, the swarm gathers round the rim, and then **the beat drops** as they pour in: the border tears across the record, both sides play at
  once, and for eight bars everything is yours. Fill the crowd's hype and press **DROP** to have it whenever you like.
- **Singles** lie on the record now and then. Fly over one: RAINBOW, GIANT, BLACK HOLE, FIREWORKS and six more, for a few bars.
- **Who is who:** the enemies of a side wear one colour that nothing else there has. Your shots are white light on Side A and ink on Side B.
  Gold is for you. Red hurts.
- The halo round your ship is its life: each hit takes an arc.
- The fallen leave **notes**. Each makes everything worth more: a chain without an end, until a hit halves it. Gather enough and three **cuts** open around you, in the middle of the fight: fly into one, stay two beats,
  and it is yours.
- **Your cuts are your band.** Half of them are an instrument that joins the song, and their weapon goes off on the notes they play: the big
  kick drum is a cut too. Look at the record's label: your music is printed there, and the needle plays it.
- Some cuts go together. Two of them, well worn in, become a **mashup**: LASER SHOW, DOWNPOUR, ORCHESTRA, TURNTABLISM and five more.
- Out of cells? **REWIND**: the record spins back three seconds. You get one with every record.

<p align="center"><img src="docs/pictures/climb.jpg" width="860" alt="Two bars to the drop: the swarm has gathered round the record as a curtain of lights and closes in"></p>

<p align="center"><img src="docs/pictures/pour.jpg" width="860" alt="The beat has dropped: both sides at once, the swarm pours in"></p>

<p align="center"><img src="docs/pictures/cuts.jpg" width="860" alt="Three cuts open around the ship while the song climbs to its drop"></p>

<p align="center"><img src="docs/pictures/ship.jpg" width="860" alt="The ship on three records: a starfighter with burning edges, a split nose, a diamond for a cockpit"></p>

| ![](docs/pictures/mash.jpg) | ![](docs/pictures/b.jpg) |
|---|---|
| ![](docs/pictures/boss.jpg) | ![](docs/pictures/choir.jpg) |

## What's in it

- **Ten records**, each with a song in two arrangements, a place, a cast and a headliner: FIRST PRESS, WARPED, DEEP CUT, LOCKED GROOVE,
  WHITE LABEL, DUBPLATE, PICTURE DISC, ACETATE, GOLDEN RECORD, RUN-OUT.
- **THE SET** goes through all ten. **AFTERHOURS** never ends. **LISTEN** is the record alone, with you flying over it.
- **B2B**: two players on one Wi-Fi, each on a side. Flip on the same beat and you play *back to back*.
- **Kind to eyes and thumbs:** a calm light show, swappable sticks, three difficulties, and it can be finished with one thumb.

It runs at 60 frames a second on a Motorola One 5G Ace, a budget phone of 2021. This is its screen, in the middle of a drop:

![](docs/pictures/moto.jpg)

## Made of

Everything is made in code, by this repository: no samples, no textures, no models from elsewhere, no game engine.

- **LACQUER**, the renderer: Vulkan 1.1. The record is simulated, not drawn: its skin is a wave equation, the light and ink on it a
  fluid, the sparks live on the GPU. Two complete looks exist at every pixel, and a border runs between them.
- **STYLUS**, the sound: the songs, the instruments, the drums, the crowd and the scratches are synthesised live, mixed, and mastered for
  a phone. The picture follows what your ears hear: the delay to the speaker is measured all the time.
- The world runs in fixed steps of the song's own time and gives the same bits on every machine, which is how two phones play as one.
- [SDL 3](https://libsdl.org) opens the window and reads the hands, [volk](https://github.com/zeux/volk) loads Vulkan,
  [ENet](http://enet.bespin.org) carries B2B's packets ([licences](docs/licenses/THIRD_PARTY.txt)).

<details>
<summary><b>Build from source</b></summary>

Windows, PowerShell 7, CMake, clang and Ninja on `PATH`, the Vulkan SDK, Python 3; for Android the SDK with NDK 29 and JDK 17. The tool
paths are at the top of `scripts\env.ps1`: change them to match your PC.

```powershell
scripts\fetch-deps.ps1                      # SDL3, volk, the Vulkan headers and ENet, pinned, into third_party\
scripts\build.ps1                           # the desktop game (build\dev\raveform2.exe) and the tools
scripts\build-android.ps1 -Config release   # the APK
```

Every push to `main` builds the signed APK on GitHub Actions and publishes it as `build-<number>`. `CLAUDE.md` lists the other commands,
`docs/DESIGN.md` has the design, `docs/PROGRESS.md` what is done and measured.
</details>
