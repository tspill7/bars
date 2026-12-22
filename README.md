# Bars

A broadcast and AV test card generator for Windows and macOS. Build accurate test patterns, brand them, send them live to any display, or export them as stills.

## What's in v0.1

**Accurate patterns.** Every pattern renders at exact code values for the chosen signal (BT.709 / BT.2020 / BT.601, narrow or full range, 8/10/12/16-bit). Automated tests check the SMPTE bars against the published standard.

| Pattern | Use |
|---|---|
| SMPTE HD bars (RP 219) | Standard HD bars, 75% or 100%, with the ±I/+Q options, ramp and PLUGE |
| Full-height bars (EBU) | 100/0/75/0, 100/0/100/0 or custom |
| PLUGE & clipping | Monitor black level, plus near-black and near-white steps |
| Greyscale steps, ramps | Linearity, grey tracking, banding and bit-depth checks |
| Full-field colour | Uniformity, dead pixels, LED module matching |
| Crosshatch & geometry | Geometry, scaling, overscan, projector alignment |
| Checkerboard | 1:1 pixel mapping |
| Zone plate | Resolution, aliasing, scaler quality |
| LED cabinet map | LED wall tile numbering and mapping |

**Branding and layers.**
- Layer types: text (with `{tokens}`), logos (PNG/JPEG/SVG, embedded in the card file), boxes, circles, safe areas & aspect markers, and a motion bar.
- **Centre motion element**: a star or other shape that rotates, pulses or orbits, and can hold logo and text layers inside it. If the motion stops, the feed has frozen.
- **Brand kits**: colours, font and logos. Layers refer to "brand" values, so swapping the kit rebrands every card. Kits can be saved to a library and shared as `.barsbrand` files.
- **Protected measurement zones**: Bars warns when branding covers bars, PLUGE or other measurement areas. You can override per layer.

**Live output.** Fullscreen on any connected display, at the display's native resolution. Each display can show a different card and its own output name. Each output can run at full (PC/LED) or narrow (video) range. Press Esc on an output to take it down.

**Export.** PNG or TIFF at any number of resolutions in one go, including custom LED canvas sizes. Signals above 8-bit are written as 16-bit files with the code values MSB-aligned.

**Built-in explanations.**
- Explain mode (F1): click any part of a card to see what it's for.
- Three skill levels (Basic, Operator, Engineer) control how many settings are shown and how detailed the explanations are.
- A searchable glossary covers the broadcast terms used in the app.

**Code-value readout.** Hover anywhere on the preview to read the exact R'G'B' and Y'CbCr values.

## Getting the app

Every push to `main` builds Windows and macOS versions automatically. Open the repository's **Actions** tab, choose the latest run of **Build**, and download `Bars-windows-x64` or `Bars-macos` under *Artifacts*. Pushing a tag such as `v0.1.0` also publishes them as a GitHub Release.

- **Windows:** unzip and run `Bars.exe`. SmartScreen may warn because the app isn't code-signed yet: choose *More info → Run anyway*.
- **macOS:** open the DMG and drag Bars to Applications. The app isn't notarised yet, so the first time, right-click it and choose *Open*.

## Building from source

Requires CMake 3.21+, a C++17 compiler and Qt 6.4 or newer (Core, Gui, Widgets, Svg).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure   # accuracy tests
```

### Command-line rendering

```sh
Bars --list-cards
Bars --render "SMPTE HD bars" --size 3840x2160 --bits 10 --out bars.png
Bars --render mycard.bars --output-name "LED Wall L" --out ident.tif
```

## Project layout

```
src/core     Rendering engine (no UI): signal encoding, patterns, layers, renderer,
             brand kits, templates, export. Shared by preview, live output and export.
src/app      Desktop app (Qt Widgets): editor, properties, layers, live outputs, dialogs.
resources    Explanation content (explain.json), built-in logo, icons.
tests        Accuracy tests (SMPTE RP 219 code values, geometry, files, templates).
```

New patterns and layer types register themselves and describe their settings with a schema. The properties panel, saving and explanations pick them up automatically.

## Roadmap

- **v2:** video export (ProRes/DNxHR/H.265), audio line-up tone and stereo ident, AV-sync test, NDI and Blackmagic DeckLink output, remote control (OSC/HTTP) and a Bitfocus Companion module.
- **v3:** HDR (ITU-R BT.2111 PQ/HLG bars), projection blend/warp grids, AJA and SMPTE ST 2110 output, and a pattern plugin SDK.

## Standards referenced

SMPTE RP 219-2002 (RP 219-1:2014), ITU-R BT.709 / BT.2020 / BT.601, ITU-R BT.814 (PLUGE), SMPTE ST 2046-1 and EBU R 95 (safe areas), EBU Tech 3325 (bar notation), SMPTE 12M (drop-frame timecode).
