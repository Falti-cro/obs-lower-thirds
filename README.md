# LowerThird

LowerThird is a native C++ OBS Studio source for transparent lower thirds. It targets OBS Studio 28.1.2 on Windows x64.

## Features

- 16 structurally varied design presets; the preset callback changes design tokens and keeps headline, subtitle, and logo intact.
- Two editable text lines with ten reusable, independently stored text sets. Existing v0.1.1 headline and subtitle values migrate to set 1.
- Fixed configured source dimensions; padding changes only internal spacing. The main panel spans x=0 through x=Width.
- Fixed own logo with aspect-fit sizing and its own alpha-enabled panel color; optional customer logo scene rendered through a transparent GPU texture with crop controls.
- Independent background, accent, headline and subtitle colors, plus opacity.
- Selectable font face, headline and subtitle size, normal or semi-bold weight, and left, center, or right alignment.
- Fade, slide, or staged reveal entrance and exit, independent IN / OUT easing (Smooth, Ease In/Out, Bounce, Back), duration and hold time, top-level IN / OUT buttons, and source hotkeys. Back overshoots only spatial motion; opacity and masks stay bounded.
- One internal vertical accent divider separates the own logo from text; presets do not add edge or bottom accent bars.
- Staged Reveal animates cached static layers and the live customer scene independently, reversing from current progress. The live scene path is API-checked but still needs a Windows OBS runtime test.
- Per-instance settings and texture lifetime.

The preset selector is a reliable labeled list. OBS 28.1.2's standard source properties do not provide a native custom thumbnail picker, so this version does not embed schematic preview thumbnails.

## Install

Download either CI ZIP. `LowerThird-v0.1.2.zip` contains only `LowerThird-Setup-v0.1.2.exe`; `OBS-LowerThird-v0.1.2.zip` contains the portable plugin/data tree for manual installation. Close OBS before installing or copying files, then restart it. In **Sources**, add **LowerThird**.

The Windows CI workflow produces two ZIP artifacts after an actual build and test pass:

- `OBS-LowerThird-v0.1.2.zip`: contains the staged plugin DLL, locale and effect data.
- `LowerThird-v0.1.2.zip`: contains only `LowerThird-Setup-v0.1.2.exe`.

## Build

The CMake project uses the OBS 28.1.2 source headers, generated configuration headers, `obs.lib`, and the Qt 6.3.1 package from the pinned OBS Windows dependency set. Configure with `OBS_SDK_ROOT` set to the OBS 28.1.2 checkout; on Windows, the workflow does this against a cached OBS SDK/dependency build. The `layout-tests` CTest executable covers preset-to-setting mapping and overrides, ten-slot migration and persistence, fixed canvas bounds across padding/text lengths, crop and aspect-fit bounds, easing and reversal endpoints, staged masks, and layer order.

```powershell
cmake -S . -B build-plugin -A x64 -DOBS_SDK_ROOT="$pwd/obs-sdk" -DPLUGIN_BUILD_VERSION="0.1.2"
cmake --build build-plugin --config Release
ctest --test-dir build-plugin -C Release --output-on-failure
```

## License

GPL-2.0-or-later.
