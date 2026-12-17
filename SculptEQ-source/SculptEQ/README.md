# SculptEQ

A linear-phase spline equalizer. Drag points on a smooth curve and the plugin designs a matching FIR filter in real time.
Original code and design (inspired by the *idea* of a curve-drawn linear-phase EQ, not derived from any other product).

## Features

- Up to 32 draggable curve points, monotone (no overshoot) or flowing spline
- Linear-phase (latency = taps / 2) or minimum-phase (zero latency) filtering
- 2048 to 32768 taps, with latency reported to the host
- Process Stereo, Mid only or Side only
- Depth (scales the whole curve), Tilt (dB/oct around 1 kHz), Mix, Output, Auto gain
- Delay-compensated bypass
- Pre/post spectrum analyzer with slope compensation and a capturable reference line
- Undo/redo, A/B compare, 11 factory presets, save/load `.sculpt` presets
- Resizable UI; note name and cents readout on every point

## Mouse and keyboard

| Action | Result |
|---|---|
| Drag point | Move frequency and gain |
| Shift-drag | 10x finer |
| Alt-drag / Ctrl-drag | Lock frequency / lock gain |
| Drag on the curve line | Insert a point and drag it |
| Double-click empty space / on point | Add / delete point |
| Mouse wheel over a point | Adjust gain (Shift = finer) |
| Arrow keys, Delete | Nudge or remove selected point |
| Ctrl/Cmd+Z, Ctrl+Y | Undo, redo |
| Right-click | Context menu (snap to note, flatten, invert, ...) |

## Building

Requires CMake 3.22+ and a C++17 compiler. JUCE 8.0.8 is fetched automatically (or place it in `./JUCE`).

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Output is in `build/SculptEQ_artefacts/Release/VST3/SculptEQ.vst3` (copy to `C:\Program Files\Common Files\VST3` on Windows).

No compiler handy? Push this folder to GitHub: the included workflow (`.github/workflows/build.yml`) builds Windows, macOS and Linux and attaches the plugins as downloadable artifacts.

Note: JUCE does not support MinGW, so use Visual Studio 2022 (or the workflow) on Windows. Formats are VST3 and Standalone (AU on macOS). VST2 is not offered because Steinberg no longer licenses it.

## Tests

`Tests/dsp_test.cpp` checks the spline and filter design against the target curve with no dependencies:

```
g++ -O2 -std=c++17 Tests/dsp_test.cpp -o dsp_test && ./dsp_test
```

## Layout

- `Source/Core/Dsp.h` : FFT, spline, linear/minimum-phase FIR design, spectrum estimator
- `Source/PluginProcessor.*` : parameters, convolution engine, state, presets, undo
- `Source/UI/CurveGraph.*` : interactive curve and analyzer
- `Source/PluginEditor.*`, `Source/UI/LookAndFeel.h` : layout and styling
