# Foundry Bus Comp (FBC-1)

A simple stereo bus compressor plugin for **Logic Pro** (Audio Unit) and any VST3 host on macOS.
It's an original design *inspired by* the behaviour and simplicity of classic 500-series VCA
bus compressors: a few controls, smooth "glue", and a gain-reduction needle.

![Foundry Bus Comp](docs/screenshot.png)

## The controls

| Control | Range | What it does |
|---|---|---|
| **Threshold** | -15 to +15 dB | Where compression starts. Turn it **down** (left) for more compression. At 10:1, 0 on the dial is about -10 dBFS peaks; lower ratios start a little earlier (see below). |
| **Ratio** | 2:1 to 10:1 | How hard it squeezes. The classic hardware positions 2, 4 and 10 are marked; anything in between works too. |
| **Attack** | 0.1 to 30 ms | How fast it grabs. The hardware's six positions (0.1, 0.3, 1, 3, 10, 30) are marked. Slow attack (10 to 30 ms) lets drums punch through. |
| **Release** | 0.1 to 1.2 s, then **AUTO** | How fast it lets go. Turn fully right for AUTO, the famous program-dependent release (see below). |
| **Make-Up** | -15 to +15 dB | Level of the compressed signal. |
| **Mix** | Dry to Wet | Blends the uncompressed signal back in ("parallel compression"). |
| **S/C HPF** | Off, 30, 60, 105, 125, 185 Hz | Sidechain high-pass filter. The compressor stops reacting to deep bass, so a kick or bass line won't make the whole mix pump. It doesn't filter what you hear. |
| **Comp In** | On / Off | Turns the compressor on and off, like the IN switch on the hardware. Make-Up stays active, so you can compare at matched loudness. |
| **Analog** | On / Off | Adds very slight saturation for warmth (see below). |

The meter shows gain reduction from 0 to 20 dB on a linear scale like the hardware's, with a needle that moves like a real moving-coil meter.

Tips: double-click any knob to reset it, and drag up and down to turn knobs.
A classic mix-bus starting point is Ratio 4, Attack 10 or 30 ms, Release AUTO, then lower the Threshold until
the needle moves 2 to 4 dB on the loudest parts.

## How it follows the original hardware

I built the sound engine from how the classic console bus compressor and its 500-series module are documented to work:

- **"Dominant" true-peak detection.** Left and right are each full-wave rectified, and the louder channel controls the gain of both. The stereo image never shifts. (SSL's 500-module user guide)
- **Mostly-feedback design.** The original's detector listens to a copy of the already-compressed signal through its own VCA. This plugin solves that loop exactly on every sample. That is why the fastest attack grabs harder than its number suggests, which published measurements also show for the hardware.
- **Curved knee.** The rectified signal above threshold charges a timing capacitor that drives the VCA in dB. That gives the original's gently curved onset instead of a hard textbook knee.
- **Ratio moves the threshold.** On the hardware, lowering the ratio lowers the effective threshold so perceived loudness stays similar (user guide). Here the shift is up to -3 dB at 2:1. The size of the shift is my estimate, because no exact figure is published.
- **AUTO release** copies the original's two stacked timing networks, as documented by DIY builds of the circuit: a small fast capacitor (about 43 ms) in series with a large slow one (about 5 s). After a short peak the gain springs back quickly. After long, dense compression it recovers slowly and smoothly, which avoids pumping.
- **Attack and release** are the hardware's charge and discharge time constants. The marked positions match the hardware switch positions.
- **Analog** adds a little VCA-style 2nd harmonic that grows with gain reduction, plus a soft output stage. It's about 0.2% at normal levels and about 0.6% when you push it. With Analog off, the plugin is completely clean.

Where this plugin differs from the hardware (on purpose):
- Attack, release and ratio are smooth knobs instead of switches, using the ranges you asked for. The hardware's positions are marked on the scales.
- Make-Up goes from -15 to +15 dB. The original console version only goes up.
- Mix is extra. The hardware has no mix knob.
- The sidechain filter positions are the ones listed for SSL's current 500-series module. The very first versions had no filter, so leave it on OFF for the original behaviour.

---

## How to build it on GitHub (no coding tools needed on your Mac)

GitHub builds the plugin for you on one of its own Macs. You just upload these files and download the result.

### 1. Put the files on GitHub

1. Make a free account at <https://github.com> and sign in.
2. Click the **+** in the top right, then **New repository**. Give it a name like `bus-compressor`,
   choose **Private** if you like, and click **Create repository**.
3. On the new page click **uploading an existing file**. Drag in everything from this folder
   (`CMakeLists.txt`, `README.md`, the `Source` folder and the `docs` folder), then click **Commit changes**.
4. **Important:** macOS hides the `.github` folder, so it usually doesn't get dragged in. Add it by hand:
   click **Add file → Create new file**, type the name
   `.github/workflows/build-macos.yml` (the slashes create the folders),
   paste in the contents of that file from this folder (open it with TextEdit; in Finder press
   **Cmd + Shift + .** to show hidden files), then click **Commit changes**.

### 2. Run the build

1. Click the **Actions** tab at the top of your repository.
2. The build starts by itself after every upload. If it doesn't, click **Build macOS plugin** on the left,
   then **Run workflow**.
3. Wait about 10 to 20 minutes. A green tick means it worked. A red cross means something failed; click
   it to see the log.

### 3. Download

Click the finished run (green tick). At the bottom, under **Artifacts**, click
**FoundryBusComp-macOS.zip** to download it. Double-click the zip to unpack it. You'll get a folder with:

- `Foundry Bus Comp.component` (the Audio Unit, for Logic)
- `Foundry Bus Comp.vst3` (for other apps like Ableton or Reaper)

### 4. Install

1. In Finder, click **Go → Go to Folder…** and paste: `~/Library/Audio/Plug-Ins/Components`
2. Drag `Foundry Bus Comp.component` into that folder.
   (Optional, for other apps: put the `.vst3` into `~/Library/Audio/Plug-Ins/VST3`.)
3. Because the plugin isn't signed by a paid Apple developer account, macOS will block files that
   came from the internet. To unblock it, open **Terminal** (in Applications → Utilities), paste this
   line and press Return:

   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Foundry Bus Comp.component" ~/Library/Audio/Plug-Ins/VST3/"Foundry Bus Comp.vst3" 2>/dev/null; killall -9 AudioComponentRegistrar 2>/dev/null; echo done
   ```

   This only removes the "downloaded from the internet" flag from these two plugins.

### 5. Use it in Logic

1. Quit and reopen Logic Pro. It scans new plugins on start-up.
2. On a track or bus, click an empty **Audio FX** slot → **Audio Units → Foundry Audio → Foundry Bus Comp**.
3. If it doesn't show up, open **Logic Pro → Settings → Plug-in Manager**, find **Foundry Audio**,
   select it and click **Reset & Rescan Selection**.

---

## For the curious

- Built with [JUCE](https://juce.com) 9 and CMake. JUCE is downloaded automatically during the build.
  JUCE's licence is free for personal and small-scale use; check juce.com if you ever sell it.
- Sound engine: `Source/CompressorEngine.h`. It's plain C++ with comments explaining each part of the model.
- Look: everything is drawn in code in `Source/FoundryLookAndFeel.cpp` and `Source/PluginEditor.cpp`
  (brushed metal, knurled knobs, screws, the meter and the toggle switch). No image files.
- Build it on your own Mac instead (needs Xcode and CMake):
  `cmake -B build -G Xcode && cmake --build build --config Release`
