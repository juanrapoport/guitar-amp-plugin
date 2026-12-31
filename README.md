# ToneForge — Electric Guitar Audio Plugin (JUCE / C++)

Audio plugin for electric guitar built with **JUCE 8**, **NeuralAmpModelerCore** (`.nam` neural captures), and **Rubber Band** (real-time pitch shifting), compilable as **VST3**, **AU** (macOS), and **Standalone**.

## Features

### Signal Chain (User-Reorderable)
- **Fixed Input Stage**: Input Gain, Input Peak Meter, Smart Noise Gate (Threshold / Attack / Release with hysteresis), and Chromatic Pitch Tuner (YIN autocorrelation).
- **Dynamic Drag & Drop Chain**: Every stompbox, Amplifier, EQ, and Cabinet is an interchangeable `ChainNode`. Drag blocks in the top signal-chain bar or drag pedals by their headers to reorder (e.g., Delay pre-amp or Reverb post-cab). Chain order persists in DAW state and presets.
- **10 Stompboxes** (each with bypass footswitch, LED, and MIDI Learn):
  1. **Compressor** (Threshold, Ratio, Attack, Release + auto makeup)
  2. **OD-1 Overdrive** (2x/4x oversampled asymmetric soft clipping: Drive, Tone, Level)
  3. **TS808 Tube Screamer** (2x/4x oversampled 720 Hz HPF mid-hump + symmetric soft clipping: Drive, Tone, Level)
  4. **RAT-style DIST** (2x/4x oversampled gain, reverse tone filter, and level)
  5. **Auto-Wah / Expression** (Envelope-controlled resonant sweep, MIDI CC base position)
  6. **Chorus** (Quadrature stereo LFO modulated fractional delay: Rate, Depth, Mix)
  7. **Delay** (Feedback delay with host tempo sync via `AudioPlayHead` BPM)
  8. **Reverb** (`juce::dsp::Reverb`: Size, Damping, Mix)
  9. **Freeze / Sustain** (Overlap-add Hann-windowed granular loop freezer with Hold toggle)
  10. **Doubler / Looper** (Stereo ADT Haas/modulated doubler + 30s Record / Play / Overdub / Clear stereo looper)
- **Amplifier Section (2 Engines)**:
  - **NAM Neural Engine**: Loads `.nam` models from disk via `NeuralAmpModelerCore` with loudness compensation.
  - **3 Internal Emulated Amps** (2x/4x oversampled with model-specific stages and tone stacks):
    - *Jazz Chorus 120* (bright clean solid-state + optional integrated stereo JC Chorus)
    - *EVH 5150* (four biased triode stages, sagging power amp, and 5150 voicing)
    - *Mesa Dual Rectifier* (three-stage modern preamp, stronger sag, and mid-scooped voicing)
- **4-Band Post EQ**: Biquad Bass / Mid / Treble / Presence with bypass.
- **Dual-Mic Cabinet IR**: Parallel `juce::dsp::Convolution` engines (Mic A + Mic B) with 3 embedded speaker IRs (`4x12 V30 SM57`, `4x12 Greenback U87`, `2x12 Jazz R121`), disk `.wav` IR loaders for each mic, A/B Mix, Mic Position/Tone, and Cab Bypass.
- **Fixed Output Stage**: Real-time **Rubber Band** Pitch Shifter (±12 semitones, zero-latency bypass at 0 st), Master Volume, safety ceiling, and Output Peak Meter.

### MIDI & Presets
- **MIDI Learn**: Assign any stompbox footswitch (CC toggle) or Wah expression pedal (CC 0–127) directly from each pedal's `MIDI` button.
- **Presets**: 8 factory presets across all amps/styles + Save/Load user `.tfpreset` files storing full APVTS parameters, chain order, `.nam` path, Mic A/B `.wav` IR paths, Tone Match profile/IR, and MIDI CC mappings.

### Blind Tone Matching (`TONE MATCH` Tab)
- **Offline Reference Analysis (`Source/ReferenceAnalyzer.h/.cpp`)**: Load any processed guitar recording (`WAV`, `MP3`, `FLAC`, `OGG`) in a background thread (`juce::Thread`):
  - Hann-windowed 4096-pt FFT (50% overlap) for target spectral curve (10 EQ bands + 64-bin visualizer).
  - Minimum-phase **cepstral deconvolution** (quefrency liftering) to extract an approximate ~2048-tap cabinet IR.
  - **Distortion estimation**: THD and even/odd harmonic ratio mapped to an oversampled `tanh` + asymmetric polynomial waveshaper.
  - **Compression estimation**: Crest factor and RMS envelope analysis mapped to compressor threshold/ratio.
- **Real-Time Matching Chain**: `Compressor → 2x/4x Oversampled WaveShaper → 10-Band Matching EQ (Target − Learned Input) → Partitioned Cepstral IR Convolution`, with individual stage bypasses, **Learn Input** DI calibration, real-time dual spectrum visualization, DAW latency reporting (`setLatencySamples`), and full XML/Base64 state persistence.
- **Important Note (Blind Estimation)**: Because Tone Match analyzes only a finished guitar audio file *without* a paired dry DI track, it performs **blind estimation** rather than an exact black-box capture (like Kemper, ToneX, or NAM training). The result is an approximation of the reference's tonal balance, cabinet coloration, harmonic saturation, and dynamics.

## Building

All C++ dependencies (**JUCE 8.0.8**, **NeuralAmpModelerCore v0.6.2**, **Eigen 3.4.0**, **Rubber Band v3.3.0**) are fetched automatically via CMake `FetchContent`.

### Prerequisites
- CMake ≥ 3.22
- C++20 compiler (GCC 11+, Clang 14+, Apple Clang / Xcode 14+, or MSVC 2022)
- **Linux (Ubuntu/Debian)** system packages for JUCE:
  ```bash
  sudo apt-get install -y cmake ninja-build pkg-config \
    libasound2-dev libfreetype6-dev libx11-dev libxcomposite-dev \
    libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
    libxrender-dev libgl1-mesa-dev libglu1-mesa-dev libfontconfig1-dev
  ```

### Configure & Build

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

On **macOS**, this builds **VST3**, **AU**, and **Standalone** targets automatically (`build/ToneForge_artefacts/Release/`).  
On **Linux / Windows**, this builds **VST3** and **Standalone** targets.

### Run Verification Tests

```bash
./build/ToneForgeTests_artefacts/Release/ToneForgeTests
```
