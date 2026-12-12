<p align="center">
  <img src="docs/banner.png" alt="FL DS — a pocket loop studio for the Nintendo DS" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Scouted444/FLDS/actions/workflows/build.yml"><img src="https://github.com/Scouted444/FLDS/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="https://github.com/Scouted444/FLDS/releases/latest"><img src="https://img.shields.io/github/v/release/Scouted444/FLDS?label=download&color=ff9e32&logo=github" alt="Latest release"></a>
  <a href="https://github.com/Scouted444/FLDS/releases"><img src="https://img.shields.io/github/downloads/Scouted444/FLDS/total?color=96e052" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/platform-Nintendo%20DS-3a4045" alt="Platform: Nintendo DS">
  <img src="https://img.shields.io/badge/built%20with-devkitPro%20%2B%20libnds-5b8bbd" alt="Built with devkitPro">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/Scouted444/FLDS?color=9a6cbc" alt="License"></a>
</p>

<p align="center">
  <b><a href="https://github.com/Scouted444/FLDS/releases/latest">⬇ Download flds.nds</a></b>
  &nbsp;·&nbsp;
  <a href="docs/demo.mp3">🎧 Hear the demo song</a>
  &nbsp;·&nbsp;
  <a href="#-controls">🎮 Controls</a>
  &nbsp;·&nbsp;
  <a href="#-building">🛠 Build it yourself</a>
</p>

---

<img src="docs/demo.gif" alt="FL DS in action" align="right" width="300">

**FL DS** turns your Nintendo DS into a tiny music studio laid out like FL Studio. Program beats in the **channel rack**, write melodies and chords in the **piano roll**, balance everything in the **mixer** and arrange it all in the **playlist**, with the stylus on the touch screen.

It boots straight into a full demo song, *Pocket Anthem*, so you can press **START** and hear what it can do.

### ✨ Highlights

- 🥁 **Step sequencer**: 8 channels × 16 steps. Drag across steps to paint
- 🎹 **Piano roll**: draw, stretch, move and delete notes, with ghost notes and a velocity lane
- 🎚️ **Mixer**: master + 8 inserts with meters, faders, pan and mute
- 🧩 **Playlist**: 8 patterns arranged across 6 tracks and 32 bars, in pattern or song mode
- 🎛️ **Groove**: tempo from 40 to 250 BPM and a swing knob
- 🔊 **Sound**: 8 instruments synthesized from scratch, played on all 16 DS sound channels
- 💾 **Saves**: 4 save slots on the SD card

<br clear="right">

## 📸 Screens

<table>
  <tr>
    <td align="center"><img src="docs/screens/rack.png" width="240"><br><b>Channel rack</b><br><sub>Steps in FL's gray / red groups of four</sub></td>
    <td align="center"><img src="docs/screens/piano-roll.png" width="240"><br><b>Piano roll</b><br><sub>Chords, note names, velocity lane</sub></td>
    <td align="center"><img src="docs/screens/mixer.png" width="240"><br><b>Mixer</b><br><sub>Peak meters, faders and pan knobs</sub></td>
    <td align="center"><img src="docs/screens/playlist.png" width="240"><br><b>Playlist</b><br><sub>Paint patterns into your song</sub></td>
  </tr>
</table>

The **top screen** always shows the FL-style toolbar (PAT/SONG switch, transport, tempo and time LCDs) and the playlist with a live playhead, plus a hint bar and oscilloscope.

## 🚀 Getting started

1. Download **`flds.nds`** from the [latest release](https://github.com/Scouted444/FLDS/releases/latest)
2. Copy it to your flashcart's SD card, or to your DSi/3DS SD card for [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu)
   *(or open it in [melonDS](https://melonds.kuribo64.net))*
3. Launch it, tap the screen and press **START**

> 💾 Projects are saved to `/data/flds/song1.fld` … `song4.fld`. Saving needs SD access (DLDI), which flashcarts, TWiLight Menu++ and melonDS (with an SD image) all provide.

## 🎮 Controls

| Button | Action |
|:--|:--|
| **START** | Play / stop |
| **SELECT** | Switch pattern ↔ song mode |
| **L / R** | Previous / next view |
| **X / Y** | Next / previous pattern |
| **A** | Preview the selected channel |
| **B** | Stop |

<details>
<summary><b>D-pad and touch tricks</b></summary>
<br>

| View | D-pad | Touch |
|:--|:--|:--|
| Channel rack | ↕ channel · ↔ tempo | Drag across steps to paint or erase · tap the LED to mute · drag the knobs for pan/volume · **tap a name twice** to open the piano roll |
| Piano roll | ↕ scroll · ↔ channel | Tap to draw · drag right to stretch · drag a note to move it · tap a note to delete it · drag in the bottom lane for velocity |
| Mixer | ↔ strip · ↕ volume | Drag faders · drag pan knobs · tap the LED to mute |
| Song | ↔ page · ↕ pattern | Pick a pattern, then paint it into the tracks · tap the ruler to set the start · SAVE / LOAD / NEW / DEMO (tap twice to confirm) |

</details>

## 🛠 Building

Every push to `main` is built by [GitHub Actions](.github/workflows/build.yml) and published as a release. To build it yourself you need [devkitPro](https://devkitpro.org/wiki/Getting_Started) (devkitARM + libnds), or Docker:

```sh
docker run --rm -v "$PWD":/src -w /src devkitpro/devkitarm make
```

<details>
<summary><b>PC tools: screenshots, demo audio and instrument sounds</b></summary>
<br>

The interface and sequencer are plain C, so they also run on a PC:

```sh
# screenshots of every view (writes .ppm files)
gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/samples.c tools/sim.c -o sim && ./sim

# animated demo frames (used for docs/demo.gif)
gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/samples.c tools/gif.c -o gif && ./gif out/

# render the demo song to a WAV
gcc -O2 -Iinclude source/song.c source/samples.c tools/render_wav.c -lm -o render && ./render demo.wav

# re-synthesize the instruments into source/samples.c
python3 tools/gen_samples.py
```

</details>

### Project layout

```
source/
  main.c      DS platform layer: video, input, timer thread, sound driver, SD saves
  song.c      song model, demo song and the step sequencer
  ui.c        every view: toolbar, playlist, rack, piano roll, mixer, song editor
  gfx.c       software renderer for both 256×192 screens
  font.c      5×7 and 3×5 pixel fonts
  samples.c   generated instrument samples
tools/        PC simulator, GIF recorder, WAV renderer, sample generator
```

### How it works

- Both screens are 16-bit bitmaps drawn by a small software renderer and copied to VRAM with DMA every frame
- Hardware timer 0 wakes a high-priority calico thread on every 16th note. Swing alternates the timer period
- Notes go through calico's asynchronous sound driver with a custom 16-voice allocator. Closed hats choke open hats

## 📜 License

[MIT](LICENSE). Every sound is synthesized by `tools/gen_samples.py`, so there are no third-party samples.

<sub>FL DS is a fan-made homebrew project. It is not affiliated with or endorsed by Image-Line. FL Studio is a trademark of Image-Line Software.</sub>
