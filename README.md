# FL DS

**A pocket loop studio for the Nintendo DS**, laid out like FL Studio: channel rack, step sequencer, piano roll, mixer and playlist, all on the touch screen.

![FL DS screens](docs/screenshots.png)

🎧 [Listen to the built-in demo song](docs/demo.mp3) (rendered from the same sequencer and sounds the ROM uses)

## Download

Grab **`flds.nds`** from the [latest release](../../releases/latest). GitHub Actions builds a new one on every push.
Copy it to your flashcart / SD card, or open it in **melonDS**.

## What's in it

| View | What you can do |
|---|---|
| **Top screen** | FL-style toolbar (PAT/SONG switch, transport, tempo + time LCDs, current pattern), the **playlist** with your arrangement and playhead, a hint bar and an oscilloscope |
| **Channel rack** | 8 channels (Kick, Clap, Hat, OpenHat, Snare, Bass, Pluck, Lead) × 16 steps. Drag across steps to paint. Mute LEDs, pan/volume knobs, tempo +/- and a **swing** knob. Channels with melodies show a mini piano-roll preview, like FL |
| **Piano roll** | Tap to draw, drag to lengthen, drag a note to move it, tap it to delete. Note length 1/2/4/8, ghost notes from other channels, velocity lane, scrollable keyboard (C5 = middle C, FL style) |
| **Mixer** | Master + 8 inserts with peak meters, faders, pan knobs and mute |
| **Song** | Pick a pattern and paint it into 6 playlist tracks × 32 bars. Tap the ruler to set the start position. Save/load to 4 slots on the SD card |

8 patterns per project. Every sound is synthesized from scratch by `tools/gen_samples.py`: no third-party samples.

## Controls

| Button | Action |
|---|---|
| START | Play / stop |
| SELECT | Pattern / Song mode |
| L / R | Switch view |
| X / Y | Next / previous pattern |
| A | Preview the selected channel |
| B | Stop |
| D-pad | Rack: channel ↕ and tempo ↔ · Piano roll: scroll ↕ and channel ↔ · Mixer: strip ↔ and volume ↕ · Song: page ↔ and pattern ↕ |

Tap a channel name **twice** to open it in the piano roll. On the Song tab, **SAVE / LOAD / NEW / DEMO** ask for a second tap to confirm. Projects are saved to `/data/flds/songN.fld` (needs an SD card with DLDI; works on flashcarts, DSi/3DS via TWiLight Menu++, and melonDS with an SD image).

## Building

You need [devkitPro](https://devkitpro.org) (devkitARM + libnds), or Docker:

```sh
docker run --rm -v "$PWD":/src -w /src devkitpro/devkitarm make
```

Regenerate the instrument samples (optional, `source/samples.c` is committed):

```sh
python3 tools/gen_samples.py
```

### PC tools

The UI and sequencer are plain C. `tools/sim.c` runs them on a PC and writes screenshots; `tools/render_wav.c` renders the demo song to a WAV:

```sh
gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/samples.c tools/sim.c -o sim && ./sim
gcc -O2 -Iinclude source/song.c source/samples.c tools/render_wav.c -lm -o render && ./render demo.wav
```

## How it works

- Both screens are 16-bit bitmaps drawn by a small software renderer (`gfx.c`), copied to VRAM by DMA every frame
- A hardware timer wakes a high-priority calico thread on every 16th note. Swing works by alternating the timer period
- Notes play through calico's asynchronous sound driver on all 16 DS channels, with a voice allocator and hi-hat choke

---

*Fan-made homebrew. Not affiliated with or endorsed by Image-Line. FL Studio is a trademark of Image-Line Software.*
