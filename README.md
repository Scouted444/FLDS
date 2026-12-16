<p align="center">
  <img src="docs/banner.png" alt="FL DS — a pocket loop studio for the Nintendo DS" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Scouted444/FLDS/actions/workflows/build.yml"><img src="https://github.com/Scouted444/FLDS/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="https://github.com/Scouted444/FLDS/releases/latest"><img src="https://img.shields.io/github/v/release/Scouted444/FLDS?label=download&color=ff9e32&logo=github" alt="Latest release"></a>
  <a href="https://github.com/Scouted444/FLDS/releases"><img src="https://img.shields.io/github/downloads/Scouted444/FLDS/total?color=96e052" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/platform-Nintendo%20DS%20%C2%B7%20PS%20Vita-3a4045" alt="Platform: Nintendo DS and PS Vita">
  <img src="https://img.shields.io/badge/plugins-5%20synths%20%C2%B7%2055%20sounds-7cf29a" alt="5 synth plugins">
  <img src="https://img.shields.io/badge/built%20with-devkitPro%20%2B%20libnds-5b8bbd" alt="Built with devkitPro">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/Scouted444/FLDS?color=9a6cbc" alt="License"></a>
</p>

<p align="center">
  <b><a href="https://github.com/Scouted444/FLDS/releases/latest">⬇ Download flds.nds</a></b>
  &nbsp;·&nbsp;
  <a href="docs/demo.mp3">🎧 Hear the demo song</a>
  &nbsp;·&nbsp;
  <a href="#-plugins">🧪 Plugins</a>
  &nbsp;·&nbsp;
  <a href="https://scouted444.github.io/FLDS/">🛒 Plugin Store</a>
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
- 🧪 **5 synth plugins**: Elixir (wavetable), Trio (3x oscillator), Ferrum (FM), Twang (plucked string) and Thump (drum synth), with 38 presets
- 🛠️ **Make and share plugins**: draw wavetables with the stylus, save sounds to SD, or use the web [Plugin Maker & Store](https://scouted444.github.io/FLDS/)
- 🎚️ **Mixer**: master + 8 inserts with meters, faders, pan and mute
- 🧩 **Playlist**: 8 patterns arranged across 6 tracks and 32 bars, in pattern or song mode
- 🎛️ **Groove**: tempo from 40 to 250 BPM and a swing knob
- 🔊 **Sound**: 8 instruments synthesized from scratch, played on all 16 DS sound channels
- 💾 **Saves**: 4 save slots on the SD card

<br clear="right">

## 🎛️ New: Pulsebox Studio for PS Vita

<a href="vita/"><img src="vita/docs/playlist.png" alt="Pulsebox Studio on PS Vita" width="100%"></a>

**FL DS's big sibling.** A full studio for the Vita's big touch screen:
- a 16-track playlist and a 16-insert mixer with 4 effect slots each
- 7 instruments, 9 effects and 12 themes
- undo/redo, autosave and WAV export
- your own WAV samples
- FL DS `.fdp` plugins in both directions

**[⬇ Download `pulsebox.vpk`](https://github.com/Scouted444/FLDS/releases/latest)** · **[Read more →](vita/)**

## 📸 Screens

<table>
  <tr>
    <td align="center"><img src="docs/screens/rack.png" width="240"><br><b>Channel rack</b><br><sub>Steps in FL's gray / red groups of four</sub></td>
    <td align="center"><img src="docs/screens/piano-roll.png" width="240"><br><b>Piano roll</b><br><sub>Chords, note names, velocity lane</sub></td>
    <td align="center"><img src="docs/screens/mixer.png" width="240"><br><b>Mixer</b><br><sub>Peak meters, faders and pan knobs</sub></td>
    <td align="center"><img src="docs/screens/playlist.png" width="240"><br><b>Playlist</b><br><sub>Paint patterns into your song</sub></td>
  </tr>
</table>

## 🧪 Plugins

Any channel can host a **synth plugin** instead of a sample. Open the **SYNTH** tab, pick a plugin and a preset in the browser, then tweak it.

<table>
  <tr>
    <td align="center"><img src="docs/screens/plugin-browser.png" width="190"><br><b>Plugin browser</b></td>
    <td align="center"><img src="docs/screens/elixir-osc.png" width="190"><br><b>Elixir</b> · wavetable</td>
    <td align="center"><img src="docs/screens/trio.png" width="190"><br><b>Trio</b> · 3x oscillator</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screens/ferrum.png" width="190"><br><b>Ferrum</b> · FM</td>
    <td align="center"><img src="docs/screens/twang.png" width="190"><br><b>Twang</b> · plucked string</td>
    <td align="center"><img src="docs/screens/thump.png" width="190"><br><b>Thump</b> · drum synth</td>
  </tr>
</table>

| Plugin | What it does | Presets |
|:--|:--|:--|
| 🧪 **Elixir** | Two wavetable oscillators (6 tables + one you **draw yourself**), unison, sub, noise, LP/BP/HP filter, 2 envelopes, LFO | Init, Supersaw, Glass Pluck, Growl Bass, Wobble, Vowel Pad, Reese, Digital Keys, Chip Lead, Hand Drawn |
| 🎛️ **Trio** | Three analog-style oscillators (sine/tri/saw/square/pulse/noise) into a resonant low-pass filter | Init, Fat Lead, Analog Bass, Brass, Organ, Square Pluck, Soft Pad |
| 🔔 **Ferrum** | Two-operator FM with ratios, fine detune, depth envelope and feedback | Init, E. Piano, Bell, FM Bass, Metal Hit, Glass Keys, Growl |
| 🎸 **Twang** | Physically modelled plucked string (Karplus-Strong) with pick position and body | Nylon, Steel, Harp, Koto, Muted, Fuzz Guitar |
| 🥁 **Thump** | Drum synth: kick, snare, tom, hat, clap and zap, all made from oscillators and noise | 808 Kick, Punch Kick, Snare, Tom, Hat, Open Hat, Clap, Laser Zap |

🎧 Hear them: [Elixir presets](docs/elixir-presets.mp3) · [Trio, Ferrum, Twang & Thump](docs/new-plugins.mp3)

### 🛠 Make your own plugins

- **On the DS.** Tweak any plugin, then use **MENU → SAVE TO SD CARD**. In Elixir's **DRAW** page you can sketch your own wavetable with the stylus: Elixir smooths it out and sweeps its brightness across the wavetable position knob.
- **In your browser.** The [**Plugin Maker**](https://scouted444.github.io/FLDS/#maker) has every knob from the DS, a playable keyboard, wavetable drawing, a randomizer, and **⬇ Download .fdp**. It runs the *exact same synth code* as the DS (compiled to WebAssembly), so what you hear is what your DS plays. You can also share a sound as a link.

<p align="center"><img src="docs/web-maker.png" width="720" alt="The web Plugin Maker"></p>

### 🛒 Get plugins

- **[Plugin Store](https://scouted444.github.io/FLDS/)**: browse, preview (▶) and download plugins, or grab them all as `plugins.zip`. Every release also has `plugins.zip` attached.
- **Install:** copy `.fdp` files to **`/data/flds/plugins/`** on your SD card, then in FL DS open **SYNTH → My files**.
- **Share yours:** open a pull request adding your `.fdp` to the [`plugins/`](plugins) folder, or attach it to an [issue](https://github.com/Scouted444/FLDS/issues/new?title=Plugin%20submission&labels=plugin). The store rebuilds automatically and reads the name and author from the file.

<details>
<summary><b>How do synth plugins fit on a DS?</b></summary>
<br>

The DS can't run synth engines live for every voice. When you let go of a knob, the plugin renders its sound into a sample. Sustaining plugins (Elixir, Trio, Ferrum) render an attack/decay section and then a sustain section that loops seamlessly: every oscillator, unison voice and LFO runs at an exact whole number of cycles per loop, so notes can be held forever. One-shot plugins (Twang, Thump) render the whole sound. The DS sound hardware then plays the sample at any pitch.

Everything is fixed-point math with a TPT state-variable filter and multiply-only soft clipping, double-buffered so playback never reads a half-written sample. Because pitch comes from resampling, LFOs speed up on higher notes, and notes stop as soon as they end (there's no release stage).

**`.fdp` plugin format** (340 bytes): `"FDPL"`, version byte, 3 reserved bytes, then a 76-byte plugin (engine id, version, 14-byte name, 16-byte author, 44 parameter bytes), then a 256-byte drawn wavetable.

</details>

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
| Synth (plugins) | ↕ channel · ↔ page | Drag knobs, then let go to hear the change · ◂ ▸ for presets · MENU: browse, save to SD, reset, back to sampler · DRAW (Elixir): sketch a wavetable · tap the keyboard or scope to hear it |

</details>

## 🛠 Building

Every push to `main` is built by [GitHub Actions](.github/workflows/build.yml): the ROM is published as a release (with `plugins.zip`), and the Plugin Maker & Store is deployed to the `gh-pages` branch. To build it yourself you need [devkitPro](https://devkitpro.org/wiki/Getting_Started) (devkitARM + libnds), or Docker:

```sh
docker run --rm -v "$PWD":/src -w /src devkitpro/devkitarm make
```

<details>
<summary><b>PC tools: screenshots, demo audio and instrument sounds</b></summary>
<br>

The interface and sequencer are plain C, so they also run on a PC:

```sh
# screenshots of every view (writes .ppm files)
gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/synth.c source/samples.c tools/sim.c -lm -o sim && ./sim

# animated demo frames (used for docs/demo.gif)
gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/synth.c source/samples.c tools/gif.c -lm -o gif && ./gif out/

# render the demo song to a WAV
gcc -O2 -Iinclude source/song.c source/synth.c source/samples.c tools/render_wav.c -lm -o render && ./render demo.wav

# re-synthesize the instruments and Elixir wavetables into source/samples.c
python3 tools/gen_samples.py

# build the website (needs emscripten for the WebAssembly engine)
docker run --rm -v "$PWD":/src -w /src emscripten/emsdk sh web/build.sh
python3 tools/build_site.py site
```

</details>

### Project layout

```
source/
  main.c      DS platform layer: video, input, timer thread, sound driver, SD saves
  song.c      song model, demo song and the step sequencer
  ui.c        every view: toolbar, playlist, rack, piano roll, mixer, song editor, Elixir
  synth.c     plugin host + 5 engines (Elixir, Trio, Ferrum, Twang, Thump), presets, .fdp files
  gfx.c       software renderer for both 256×192 screens
  font.c      5×7 and 3×5 pixel fonts
  samples.c   generated instrument samples + Elixir wavetables
tools/        PC simulator, GIF recorder, WAV renderer, sample generator, plugin pack + site builder
web/          Plugin Maker & Store (index.html) + WebAssembly bridge (api.c)
plugins/      the plugin store's .fdp files
```

### How it works

- Both screens are 16-bit bitmaps drawn by a small software renderer and copied to VRAM with DMA every frame
- Hardware timer 0 wakes a high-priority calico thread on every 16th note. Swing alternates the timer period
- Notes go through calico's asynchronous sound driver with a custom 16-voice allocator. Closed hats choke open hats

## 📜 License

[MIT](LICENSE). Every sound, wavetable and plugin is synthesized from scratch, so there are no third-party samples.

<sub>FL DS is a fan-made homebrew project. It is not affiliated with or endorsed by Image-Line. FL Studio is a trademark of Image-Line Software. FL DS's plugins are original instruments, not affiliated with any synth maker; Serum is a trademark of Xfer Records.</sub>
