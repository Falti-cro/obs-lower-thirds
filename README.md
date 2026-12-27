# LowerThird

LowerThird is a native C++ OBS Studio source for transparent lower thirds. It targets OBS Studio 28.1.2 on Windows x64.

## Features

- 16 structurally varied design presets; the preset callback changes design tokens and keeps headline, subtitle, and logo intact.
- Native compositing with transparent pixels, headline and subtitle text, and an optional image or logo.
- Adaptive headline sizing, automatic or fixed width, padding, rounded corners, and accent thickness.
- Independent background, accent, headline and subtitle colors, plus opacity.
- Selectable font face, headline and subtitle size, normal or semi-bold weight, and left, center, or right alignment.
- Fade, slide, or staged reveal entrance and exit, duration and hold time (zero means no auto-hide), top-level IN / OUT buttons, and source hotkeys.
- Staged Reveal animates the panel, accent divider, logo, and text as cached GPU layers. Its component masks are eased and reverse from the current transition progress.
- Per-instance settings and texture lifetime.

The preset selector is a reliable labeled list. OBS 28.1.2's standard source properties do not provide a native custom thumbnail picker, so this version does not embed schematic preview thumbnails.

## Install

Download either CI ZIP. `LowerThird-v0.1.1.zip` contains only `LowerThird-Setup-v0.1.1.exe`; `OBS-LowerThird-v0.1.1.zip` contains the portable plugin/data tree for manual installation. Close OBS before installing or copying files, then restart it. In **Sources**, add **LowerThird**.

The Windows CI workflow produces two ZIP artifacts after an actual build and test pass:

- `OBS-LowerThird-v0.1.1.zip`: contains the staged plugin DLL, locale and effect data.
- `LowerThird-v0.1.1.zip`: contains only `LowerThird-Setup-v0.1.1.exe`.

## Build

The CMake project uses the OBS 28.1.2 source headers, generated configuration headers, `obs.lib`, and the Qt 6.3.1 package from the pinned OBS Windows dependency set. Configure with `OBS_SDK_ROOT` set to the OBS 28.1.2 checkout; on Windows, the workflow does this against a cached OBS SDK/dependency build. The `layout-tests` CTest executable covers preset shape variety, layout bounds, reversible transition timing, staged reveal masks, and compositing layer order.

```powershell
cmake -S . -B build-plugin -A x64 -DOBS_SDK_ROOT="$pwd/obs-sdk" -DPLUGIN_BUILD_VERSION="0.1.1"
cmake --build build-plugin --config Release
ctest --test-dir build-plugin -C Release --output-on-failure
```

## License

GPL-2.0-or-later.
