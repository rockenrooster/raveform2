<p align="center"><img src="docs/pictures/icon.png" width="132" alt=""></p>

# RAVEFORM 2

**Every record has two sides.** You are a light on a giant spinning record. Side A is midnight: black vinyl, neon, lasers. Side B
is the morning after: pearl, ink, a pale sun. Press **FLIP** and the whole world turns over under you, music included. Press
**DROP** and both sides happen at once.

A rhythm shooter for Android, the sequel to [RAVEFORM](https://github.com/rockenrooster/raveform).

![The needle lands](docs/pictures/start.jpg)

## Playing

- **Left thumb flies.** The ship fires by itself, on the beat, in tune with the song. Aim with the right thumb if you want to choose.
- **The Needle** sweeps round the record and plays it. What it touches sounds, and fires. Each side has its own Needle.
- **FLIP** (tap, or press Space): the crowd near you is thrown in the air, the bullets round you are gone. On the beat it is **in
  the mix**: wider, harder, and ready again at once.
- Fill the crowd's hype and press **DROP**: the world holds its breath, the border tears across the record, and for eight bars
  everything is yours.
- Two **cuts** a record make your ship: twenty-four of them, for side A, side B, or both.
- Out of cells? **REWIND**: the record spins back three seconds, once.

![The drop](docs/pictures/drop.jpg)

Ten records, each with a song in two arrangements, a place, a cast and a headliner:

| | | | |
|---|---|---|---|
| 1 FIRST PRESS | melodic techno / piano house | 6 DUBPLATE | 140 bass / rain liquid |
| 2 WARPED | acid / desert house | 7 PICTURE DISC | electro / future pop |
| 3 DEEP CUT | dub techno / island | 8 ACETATE | drum and bass / harp and breaks |
| 4 LOCKED GROOVE | hard groove / glitch | 9 GOLDEN RECORD | trance / sun choir |
| 5 WHITE LABEL | disco noir / French house | 10 RUN-OUT | the void / the blank |

**THE SET** goes through all ten. **AFTERHOURS** never ends. **LISTEN** is the record alone, with you flying over it. **B2B** is two
players on one Wi-Fi, each on a side: flip on the same beat and you play *back to back*.

| ![](docs/pictures/b.jpg) | ![](docs/pictures/boss.jpg) |
|---|---|
| ![](docs/pictures/choir.jpg) | ![](docs/pictures/5.jpg) |

It runs at 60 frames a second on a Motorola One 5G Ace, a budget phone of 2021 (this is its screen, in the middle of a drop):

![](docs/pictures/moto.jpg)

## Made of

Everything is made in code, by this repository: no samples, no textures, no models from elsewhere, no game engine.

- **LACQUER**, the renderer: Vulkan 1.1. The record is simulated, not drawn: its skin is a wave equation, the light and ink on it a
  fluid, the sparks live on the GPU. Two complete looks exist at every pixel, and a border runs between them.
- **STYLUS**, the sound: ten songs, the instruments, the drums, the crowd and the scratches are synthesised live, mixed, and
  mastered for a phone's speaker. The picture follows what your ears hear: the delay to the speaker is measured all the time.
- The world runs in fixed steps of the song's own time and is the same on every machine, which is how two phones play as one.
- [SDL 3](https://libsdl.org) opens the window and reads the hands, [volk](https://github.com/zeux/volk) loads Vulkan,
  [ENet](http://enet.bespin.org) carries B2B's packets.

Building it: `scripts\fetch-deps.ps1`, then `scripts\build.ps1` (Windows) or `scripts\build-android.ps1`. `CLAUDE.md` lists the rest.
