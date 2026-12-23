# Foundry Bus Comp 2.0

A stereo bus compressor for **Logic Pro** (Audio Unit) and VST3 hosts on macOS. Version 2 is a new engine,
built to behave like the classic British console VCA bus compressor. It is not made or endorsed by the
maker of that hardware.

![Foundry Bus Comp](docs/screenshot.png)

## The controls

| Control | Positions | What it does |
|---|---|---|
| **Threshold** | -15 to +15 dB | Turn it down for more compression. |
| **Make-Up** | -15 to +15 dB | Level of the compressed signal. |
| **Attack** | 0.1, 0.3, 1, 3, 10, 30 ms | How fast it grabs. |
| **Release** | 0.1, 0.3, 0.6, 1.2 s, AUTO | How fast it lets go. AUTO recovers quickly after short peaks and slowly after dense material. |
| **Ratio** | 2, 4, 10 | How hard it squeezes. Lower ratios also start compressing earlier, as on the hardware. |
| **S/C HPF** | Off, 30, 60, 106, 125, 185 Hz | Stops deep bass from driving the compressor. It does not filter what you hear. |
| **Mix** | 0 to 100 % | Blends the uncompressed signal back in. |
| **IN** | on / off | Takes the compressor out. Make-Up stays active. |
| **Analog** | on / off | Adds the grit of an older style of VCA. Off is the measured unit. |

Drag a knob up or down to turn it. Double-click to reset it.

A good starting point on a mix: ratio 4, attack 10 or 30, release AUTO, then lower Threshold until the needle
moves 2 to 4 dB on the loudest parts.

**Sessions saved with version 1** open with Attack, Release and Ratio moved to the nearest switch position, so
they can sound a little different. Automation drawn on those three controls in version 1 does not carry over.

## How close is it?

**Taken from the circuit drawings:** the detector, the way the louder channel controls both sides, the three
ratios and their thresholds, the knee, the attack and release parts, and the feedback loop.

**Checked against recordings of a real 1991 rack unit** (how much the plugin's gain reduction differs, on
average): about 0.1 dB on slow level ramps and 0.1 dB or less on short bursts. A handful of the unit's parts
were tuned within their normal tolerance to match it. Other units differ from each other by at least as much.

**Estimates, not measurements:**
- Where 0 on the Threshold dial sits (10:1 starts at about -10 dBFS peaks).
- The amount of colour that **Analog** adds (about 0.1 % at -18 dBFS and 0.5 % at -6 dBFS).
- The slope of the sidechain filter (12 dB per octave).
- The panel layout. It is my own design.

Test data: B. Thompson and M. Heilemann, *SSL Bus Compressor Control Voltage Dataset*, University of Rochester,
2026, [CC BY 4.0](https://doi.org/10.60593/ur.d.31892026).

---

## How to build it on GitHub (no coding tools needed on your Mac)

GitHub builds the plugin for you on one of its own Macs. You just upload these files and download the result.

### 1. Put the files on GitHub

1. Make a free account at <https://github.com> and sign in.
2. Click the **+** in the top right, then **New repository**. Give it a name like `bus-compressor`,
   choose **Private** if you like, and click **Create repository**.
3. On the new page click **uploading an existing file**. Drag in everything from this folder
   (`CMakeLists.txt`, `README.md`, and the `Source`, `tests` and `docs` folders), then click **Commit changes**.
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

- Built with [JUCE](https://juce.com) 9 and CMake. JUCE is downloaded during the build. Its licence is free for
  personal and small-scale use; check juce.com if you ever sell the plugin.
- Sound engine: `Source/BusCompEngine.h`, plain C++. It runs at 4x the session rate (2x at 88.2 and 96 kHz) and
  reports its latency to the host, so Logic keeps tracks in time.
- The panel is drawn in code: `Source/PluginEditor.cpp` and `Source/PanelLookAndFeel.cpp`.
- Every build on GitHub runs the tests in `tests/` and Apple's `auval` check before it offers the download.
- Build on your own Mac (needs Xcode and CMake): `cmake -B build -G Xcode && cmake --build build --config Release`
