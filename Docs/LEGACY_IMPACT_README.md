# 🎛️ AetherImpact — Cinematic Transition & SFX VST3 Synthesizer

**AetherImpact** is a professional C++ (JUCE 8) cinematic sound design synthesizer built for real-time performance and seamless DAW integration. It provides 7 dedicated sound generation engines across your MIDI keyboard, complete with DAW BPM-sync, dynamic visualizers, and macro controls.

---

## 🚀 Quick Start / Formats Included

In this folder (`D:\impact\Export\`):
1. **`AetherImpact.vst3`** (Standard Steinberg VST3 Bundle)
   - Automatically deployed to your user VST3 folder:
     `%LOCALAPPDATA%\Programs\Common\VST3\AetherImpact.vst3`
   - To install system-wide (`C:\Program Files\Common Files\VST3\`), right-click `Install_To_ProgramFiles_VST3.cmd` and choose **Run as administrator**.
2. **`AetherImpact.dll`** (64-bit Direct Dynamic Library)
   - For DAWs or hosts that scan direct `.dll` files or custom VST folders.
3. **`AetherImpact.exe`** (Standalone Desktop Synthesizer)
   - Double-click to run immediately without opening a DAW! Plug in any MIDI keyboard and audio interface.

---

## 🎹 7 Cinematic Sound Engines

| Engine | Octave (Zone Mode) | Sound Design & DSP Architecture |
| :--- | :---: | :--- |
| **💥 Boom / Impact** | **$C_1$ – $B_1$** (24–35) | Sub-bass sine oscillator tuned to key, steep exponential pitch drop ($120\text{–}150 \to 28\text{–}45$ Hz), transient click punch generator, asymmetric soft saturator. |
| **📯 Braam (Doom Horn)** | **$C_2$ – $B_2$** (36–47) | Multi-saw/square unison brass blast (Hans Zimmer / Inception style), biting filter envelope sweep, tube drive saturation. |
| **💨 Whoosh / Pass-by** | **$C_3$ – $B_3$** (48–59) | White & Kellet pink noise blend, resonant SVF bandpass filter sweep with Bézier trajectory, Doppler stereo pan ($L \to R$). |
| **🔄 Suckback (Rev-Hit)**| **$C_4$ – $B_4$** (60–71) | Exponential reverse whoosh crescendo swelling up to beat 1, culminating in an explosive low-end impact. |
| **📈 Riser (BPM Sync)** | **$C_5$ – $B_5$** (72–83) | DAW BPM-synced pitch glide resolving to note pitch, resonant opening filter, accelerating stutter/tremolo chopper ($1/4 \to 1/64$ notes), configurable over 0.5 to 8 DAW bars. |
| **📉 Downlifter** | **$C_6$ – $B_6$** (84–95) | Pitch divebomb down to sub rumble ($20\text{–}30$ Hz), closing resonant lowpass filter with tape-style saturation. |
| **🌌 Drone / Atmosphere**| **$C_7$ – $B_7$** (96–107) | Sustained harmonic bed with detuned oscillators, subtle pitch chorus, and breathing slow LFO filter modulation. |

---

## 🎚️ Modes & DAW Transport Sync

- **Keyboard Modes:**
  - **Zone Split Mode:** All 7 octaves ($C_1 \dots C_7$) are live simultaneously. Press any note in an octave to trigger that engine with pitch tracking.
  - **Focus Mode:** Select any single engine to map across all 88 keys with full chromatic polyphony.
- **BPM Sync via `AudioPlayHead`:**
  - The plugin continuously reads DAW tempo, time signature, and playhead position. Riser and Suckback lengths automatically match the project bar grid ($0.5, 1, 2, 4, 8$ bars).

---

## 🎧 Importing into your DAW

### **FL Studio:**
1. Open **Options** -> **Manage plugins**.
2. Make sure `%LOCALAPPDATA%\Programs\Common\VST3` or `C:\Program Files\Common Files\VST3` is in your plugin search paths.
3. Click **Find installed plugins**.
4. Drag **AetherImpact** into your Channel Rack as an Instrument.

### **Ableton Live:**
1. Open **Preferences** -> **Plug-Ins**.
2. Turn ON **Use VST3 Plug-In System Folders** and **Use VST3 Plug-In Custom Folder**.
3. Click **Rescan Plug-Ins**.
4. Find **AetherAudio -> AetherImpact** in the browser under Plug-Ins -> VST3.

### **Reaper:**
1. Open **Preferences** -> **Plug-ins** -> **VST**.
2. Click **Re-scan** -> **Re-scan VST paths for new/modified plug-ins**.
3. Insert new virtual instrument track -> Select **VST3i: AetherImpact (AetherAudio)**.

### **Cubase / Nuendo / Studio One / Bitwig:**
- The plugin will be detected on startup in the standard VST3 path. Add as an **Instrument Track**.
