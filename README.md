<p align="center">
  <img src="assets/reconstructed/Delay%20Lama%20Logo%20Outline.svg" alt="Delay Lama Logo" width="600">
</p>

# Delay Lama Recreation

An open source recreation of **Delay Lama**, the singing-monk VST instrument released by
[AudioNerdz](http://www.audionerdz.nl/) in 2002. The original is only available as a 32-bit Windows
plugin, which modern DAWs are dropping; the goal is a 64-bit version that looks and sounds exactly
the same, built with clean-room reverse engineering on [DamSDK](https://github.com/Luca00casati/DamSDK).

The project was started by [Jor02](https://github.com/Jor02/DelayLama). For another take on the same
plugin, see [MonkSynth](https://github.com/JonET/monksynth) by JonET.

## How the original is built

Delay Lama is a C++ VST 2.x plugin built with **Visual C++ 6.0** and a VSTGUI-style interface. The
synth is a formant (vowel) synthesizer: grains of three formants shaped by an exponential decay are
summed with two fixed high formants, windowed, and placed at the voice's pitch period; a stereo
delay follows. MIDI drives pitch (with glide), vowel (pitch bend), vibrato (mod wheel) and head size.

This project:

1. annotates every function of the original binary in Ghidra
   ([docs/function_map.json](docs/function_map.json)),
2. rewrites them as C++, function by function, with the original's class layout,
3. checks the result against the original: its audio, its state, and (with Visual C++ 6.0) the
   compiled code itself.

The analysis is in [docs/analysis.md](docs/analysis.md) and [docs/class-analysis.md](docs/class-analysis.md).

## Building

```sh
git submodule update --init                                     # DamSDK
python extract_assets.py "Delay Lama.dll" --output assets/interface   # bitmaps from your own copy
cmake --preset vs2022-x64
cmake --build --preset vs2022-x64 --config Release              # 64-bit (for modern DAWs)
cmake --preset vs2022
cmake --build --preset vs2022 --config Release                  # 32-bit (like the original)
```

The plugin is written to `build/bin/vs2022/<x32|x64>/Release/DelayLama.dll`. Needs CMake 3.25 or
newer and Visual Studio 2022 or 2026, Python 3 with `pefile`, and a copy of the
original `Delay Lama.dll` for the interface bitmaps (they are not in the repository).

Both builds produce **the same samples as the original, bit for bit**, at any sample rate (checked
at 22.05 to 96 kHz), host block size, program and controller, and draw the same interface. The
original's synthesis tables come from x87 `fsin`/`fcos` and the CRT's `pow`; `src/core/X87.cpp`
reproduces those results exactly, so the SSE2 and 64-bit builds match too (see
[docs/analysis.md](docs/analysis.md#bit-exact-audio)).

## Tests

```sh
cmake --preset vs2022
cmake --build --preset vs2022 --target DelayLamaTests
ctest --test-dir build/vs2022 --output-on-failure
```

The unit tests compare the recreation with data recorded from the original: the synthesizer's
state after initialization, and its audio for a scripted performance (notes, glide, vibrato, pitch
bend, parameter changes) at 44.1 and 48 kHz, bit for bit. CI runs them for 32 and 64-bit.

## Reference audio

`tests/fixtures/ReferenceAudio*.f32` are renders of the original plugin (interleaved stereo
float32) for the scenario in `tests/helpers/RenderScenario.h`. To re-record (needs 32-bit Wine):

```sh
i686-w64-mingw32-g++ -O2 -static -I tests/helpers tools/render_reference.cpp -o render_reference.exe
wine render_reference.exe "Delay Lama.dll" tests/fixtures/ReferenceAudio.f32
wine render_reference.exe "Delay Lama.dll" tests/fixtures/ReferenceAudio48k.f32 48000
```

The renderer sets the x87 to 53-bit precision like a Windows host: the original's own output
depends on it at some sample rates.

## Matching the original binary

The `vc6` preset builds with Visual C++ 6.0, the compiler of the original, and
[reccmp](https://github.com/isledecomp/reccmp) compares every function with the original
(`GetProgress.bat`). The results are on the [progress page](https://jor02.github.io/DelayLama/progress.html).

## Repository structure

```
src/core/      the synthesizer (DelayLamaAudio), plugin entry point, presets, X87 helpers
src/gui/       the editor and Delay Lama's own controls (Monk, SplashScreen, ...)
src/damsdk/    DamSDK submodule: VST-compatible plugin interface and VSTGUI-style GUI
tests/         unit tests (GoogleTest) and fixtures recorded from the original
tools/         reference audio renderer, function map generator
docs/          analysis, class analysis, function map
original/      Ghidra exports, and the original manual and screenshots
```

## Roadmap
- [x] Annotate every function of the original binary in Ghidra.
- [x] Turn them into C++ code.
- [x] A working 32-bit build: its audio matches the original bit for bit and its interface is
  pixel-identical.
- [x] Clean up the code (names checked against the code and the manual, VSTGUI / VST SDK names),
  without changing what it does.
- [x] A 64-bit build, bit-exact too (testing in real DAWs welcome).
- [ ] A byte-accurate binary: Visual C++ 6.0 output that matches the original DLL.

## Licensing
This program is free software; you can redistribute it and/or modify it under the terms of the GNU
Lesser General Public License version 2.1, as published by the Free Software Foundation. See
[LICENSE](LICENSE) for the full text.

The recreated artwork in `assets/reconstructed/` is licensed separately under Creative Commons
Attribution 4.0 International (CC BY 4.0); see [assets/reconstructed/README.md](assets/reconstructed/README.md).
The reference renders in `tests/fixtures/` are recordings of the original plugin's output, kept
for testing only.

## Legal Notes
This is a reverse engineering project for educational and historical preservation purposes.
Delay Lama is a product of [AudioNerdz](http://www.audionerdz.nl/). This project is not affiliated
with or endorsed by AudioNerdz. The original's binary and bitmaps are not included; `original/docs`
keeps AudioNerdz's manual and screenshots for reference.

The VST 2.x SDK is no longer distributed by Steinberg; [DamSDK](https://github.com/Luca00casati/DamSDK)
handles host communication instead, so the project stays open source and distributable.
