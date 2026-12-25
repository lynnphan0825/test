# AoiSystem MVP v0.1.0 — Production Deploy Guide

## Quick start (Dev mode, no camera)

1. Extract `AoiSystem_v0.1.0_x64.zip` anywhere (e.g., `D:\AoiSystem\`).
2. Double-click `start.bat` (or run `aoi_app.exe` directly).
3. The window opens in **Dev mode** by default — the toolbar shows `[Dev]`.

### What works in Dev mode
- **Import → CSV**: choose `data\samples\products.csv` → lot count = 5, entries visible in InfoPanel.
- **Import → Image**: any `.bmp`, `.png`, `.jpg`, `.jpeg` in `data\samples\` (or browse elsewhere) → preview in MainPage.
- **Click Progress**: state cycles Idle → Capturing → Processing → **Pass/Fail** (random 80/20), banner changes color, OEE counters increment.
- **Diagnostics tab**: scrollable log of every action with [INFO]/[WARN]/[ERROR] tags.
- **Settings tab**: read-only display of camera config (placeholder, see HikCamera below).
- **Language combo**: Vietnamese / English / Chinese. Vietnamese strings show correctly (no mojibake).
- **Role combo**: Operator / Engineer. Engineer mode unlocks Camera + Settings nav items.
- **Camera/Settings nav**: disabled (greyed out) until mode = Prod AND role = Engineer.

## Switching to Prod mode (real Hikrobot GigE camera)

The default build does NOT include Hikrobot MVS SDK (laptop does not have it). To activate HikCamera on the production PC, an automated script is provided:

1. Install **Hikrobot MVS SDK** on the production PC (free download from hikrobotics.com).
2. Open a Developer Command Prompt for VS 2022.
3. Run the provided script:
   ```bat
   cd <extracted-folder>
   build_production.bat
   ```
   This configures CMake with `-DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=<auto-detected>`, builds Release, and runs `windeployqt` to gather Qt DLLs.
4. Launch the new binary at `build\app\Release\aoi_app.exe`. The toggle button switches to `[Prod]`, HikCamera backend activates.

## Camera configuration

In **Prod mode**, open **Settings** (Engineer role):
- Connection type: `file` (default), `gigE`, or `usb3`
- Camera model: `Hikrobot MV-CS200-10GC` (the deployed model) or generic GigE
- IP address, exposure (μs), gain (dB), black level, frame rate (fps)
- Click **Apply** → CameraConfig updated, FrameThread restarts with new settings.

In Dev mode, Settings page is read-only — same data display, but Apply is a no-op.

## OK/NG inspection (MVP scope)

The MVP **does not run real defect detection** (YOLO model not integrated yet — that's Phase 3 in the roadmap). It uses an **auto-random 80/20 PASS/FAIL split** for demo purposes so the state machine + counters + log can be exercised end-to-end.

When you click **Progress**, the banner transitions:
```
Idle → Capturing (400 ms) → Processing (400 ms) → Pass | Fail → Ready (1.5 s)
```
OEE counters (Total / OK / NG / A / P / Q / OEE) update accordingly. Diagnostics tab logs each transition.

## Sample data in `data/samples/`

Drop your product images here. FileCamera picks the **newest** file in the selected folder
(mtime descending). Supported formats: `.bmp`, `.png`, `.jpg`, `.jpeg`.

Layout convention used during development:
- `ok/<your_ok_image>.png`     — pass-condition samples
- `ng/<your_ng_image>.png`     — fail-condition samples
- `products.csv`               — 5 sample lots for CSV import test

When you change the contents of `data/samples/` on disk, rebuild and re-launch the app —
the deploy script copies the source directory into the output directory on every build.

## Files in this package

```
aoi_app.exe                 - main binary
Qt6*.dll                    - Qt 6.8 runtime DLLs
vc_redist.x64.exe           - VC++ runtime installer (needed on a fresh PC)
theme/                      - stylesheet (6 *.qss files merged by ThemeLoader)
i18n/                       - en/vi/zh translations
platforms/, imageformats/, ... - Qt plugins
data/samples/               - products.csv only (add your own images for Dev mode)
data/recipes/               - recipe JSON + logo templates
start.bat                   - launcher
README.txt                  - one-page summary
```

## Known limitations (MVP scope)

- No real defect detection (YOLO inference — Phase 3 in roadmap)
- No motion control (ADLINK APS SDK — Phase 5)
- No SFIS integration
- OCR is functional (Tesseract CLI) but ROI coords need tuning per product — see `data/recipes/`
- Recipe format is JSON (see `data/recipes/parrot_x100.json`); YAML migration deferred
- HikCamera only activates when MVS SDK is installed + cmake reconfigured

## Diagnostics — sending logs back to developer

After running the app on the production PC, you'll have logs at:

```
<package-dir>\logs\aoi-YYYY-MM-DD.log
```

(rotated daily; yesterday's becomes `aoi-YYYY-MM-DD.log.old`)

To bundle logs + manifest into a single zip to send back:

```bat
collect_logs.bat
```

This produces `support_bundle_YYYYMMDD.zip` in the package directory. Send that zip back and the developer can diagnose any issues remotely.

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| `FileCamera: failed to open` on launch | `data/samples` not in the search path | Run from package root, or pass path: `aoi_app.exe "D:\my\data"` |
| App crashes immediately | Missing VC++ runtime | Install `vc_redist.x64.exe` (already deployed beside the exe) |
| Vietnamese shows `?` instead of diacritics | Old build, pre-Moijibake-fix | Re-extract the new zip |
| HikCamera backend missing in Prod mode | MVS SDK not installed | Install Hikrobot MVS SDK, then rebuild with `-DAOI_WITH_HIKROBOT=ON` |
| Toggle Dev/Prod button doesn't enable Camera/Settings | Role is Operator | Switch role combo to Engineer |

## Where to find more info

- Full roadmap: `C:\Users\LYNN_PHAN\Desktop\opencode_project\.omo\plans\rebuild-parrot-aoi-roadmap.md`
- Executive summary: `C:\Users\LYNN_PHAN\Desktop\opencode_project\.omo\plans\rebuild-parrot-aoi-overview.md`
- Source code: same project (`app/`, `core/`, `hal/`, `vision/`, `ai/` — empty for now)
