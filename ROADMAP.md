# AoiSystem — Developer Roadmap & Architecture Notes

> Laser-engraved label AOI (Automated Optical Inspection) for the Parrot X100 line.
> C++20 + Qt 6.8.3 Widgets, CMake (Ninja for dev, Visual Studio for production).
> Last updated: 2026-12-24.

The app reads a camera frame (or a folder of sample images), crops recipe-defined
ROIs, checks engraved text with Tesseract OCR + rule engine, checks logos with a
template matcher, shows the OK/NG verdict, and reports PASS boards to MES.

---

## 1. Repository layout

| Path | What lives there |
|---|---|
| `core/` | Camera abstraction: `ICamera`, `FileCamera` (folder of images, GDI+ loader), `Frame`, `CameraConfig` (all camera defaults). |
| `hal/` | `HikCamera` — Hikrobot MV-CS200-10GC backend, compiled only with `AOI_WITH_HIKROBOT=ON` (needs MVS SDK headers). |
| `app/main.cpp` | Startup: language, theme, users, camera config load, LoginDialog ↔ MainWindow loop. |
| `app/ui/` | Widgets/pages: `MainWindow`, `MainPage`, `SettingsPage`, `BoundedPage`, `MotionPage`, `DiagnosticsPage`, `InfoPanel`, `FrameView`, `LoginDialog`, `Toast`. |
| `app/services/` | Business logic (static lib `aoi_services`): `FrameThread`, `InspectionRunner`, `Recipe`, `QtInspectionEngine`, `TextRules`, `InkRules`, `QtTemplateMatcher`, OCR engines, `MesClient`, `CameraSettingsStore`, `OeeCounter`, `CycleStats`, `AppLogger`, `ModeManager`, `ThemeLoader`, `LanguageManager`, `MotionService`, `ProductData`. |
| `app/auth/` | `AuthService` (users.json, SHA-256), `SessionManager` (current user/role). |
| `app/theme/` | Six QSS files merged in name order by `ThemeLoader` (`00_base` … `50_components`). |
| `app/i18n/` | `en.json`, `vi.json`, `zh.json` — **same key count in all three** (currently 156 keys). |
| `data/recipes/` | `parrot_x100.json` + template images (`logo_1.png`, `logo_2.png`, `serial_id.png`, `text_block.png`). |
| `data/mes_config.json` | MES endpoint + flags. |
| `data/samples/` | Demo frames (`ok/ok.png`, `ng/NG_0x.bmp`) and `products.csv`. |
| `tests/` | 16 ctest targets (rules, engine, recipe, ROI frame map, file camera, Hik mock, MES client, settings). |
| `*.bat` (root) | Build/test/deploy scripts — see §2. |
| `PRODUCTION_DEPLOY.md` | How to build and install on the AOI PC. |

## 2. Build & deploy scripts

| Script | Result |
|---|---|
| `build.bat Debug` / `build.bat Release` | Ninja tree in `out\build\x64-<Config>` (no Hikrobot, no ADLINK). |
| `test_all.bat Debug` | Runs all ctest targets, log in `out\logs\test_all.log`. |
| `build_production.bat "<MVS_SDK path>"` | Visual Studio tree in `build\app\Release` with `AOI_WITH_HIKROBOT=ON`. |
| `deploy.bat Release build\app` | Copies exe/DLLs/theme/i18n/recipes/Tesseract to `out\package`, zips to `out\AoiSystem_v0.1.0_x64.zip`. **Second argument is mandatory** for the production tree (default points at the dev tree without Hikrobot → "camera source 'gigE' not available in this build"). |

Deploy notes: `out\package` is patched in place (theme\, data\recipes are recreated),
stale `theme.qss` / `aoi_core.lib` / `aoi_tests.exe` / `camera_settings.json` are deleted,
sample images are removed (only `products.csv` ships), MVS and ADLINK DLLs are never bundled.

## 3. Runtime flow

```
main()
 ├─ LanguageManager (English) · loadFonts · ThemeLoader::applyTo
 ├─ AuthService::loadUsers  (users.json next to exe)
 ├─ camera config: defaults (CameraConfig.h) ← camera_settings.json ← CLI arg / data/samples
 └─ loop: LoginDialog ──accepted──► MainWindow ──logout──► LoginDialog
                                  └─ window X while logged in ──► quit
MainWindow
 ├─ setupToolBar / setupCentralWidget / setupStatusBar / connectSignals / initMes
 ├─ FrameThread(cfg_) ──frameReady──► onFrame()      (latestFrame_, preview, overlays, FPS)
 │                     ──failed─────► onFailed()     (status bar, log, preview error)
 │                     ──connected──► onCameraConnected()
 ├─ MainPage Trigger ──► InspectionRunner::startInspection(latestFrame_, product)
 │      Capturing (400 ms) → Processing (QtConcurrent) → Pass/Fail (1.5 s) → Ready
 │      engine: loadRecipeOrDefault(product) → QtInspectionEngine::inspect(frame, rois)
 │      result → InfoPanel + OeeCounter + MesClient + AppLogger
 ├─ SettingsPage Apply ──► cfg_ updated → camera_settings.json saved → FrameThread::applyConfig
 ├─ BoundedPage (admin, Prod+Engineer) ──► edits recipe, writes <recipesWriteDir>/<product>.json,
 │                                          emits overlaysChanged → MainPage overlay + recipeSaved
 └─ DiagnosticsPage: log list, camera stats, MES config/test/query/reload
```

**Threads:** GUI thread owns all widgets and `MainWindow::cfg_` / `latestFrame_`.
`FrameThread` owns the `ICamera` instance. `InspectionRunner` runs the engine on a
`QtConcurrent` worker and posts results back with a queued connection. `MesClient`
uses `QNetworkAccessManager` asynchronously (fire-and-forget, no retry).

**State ownership:**

| State | Owner |
|---|---|
| Camera config (live) | `MainWindow::cfg_` (copy handed to `FrameThread`) |
| Camera config (persisted) | `<appDir>/camera_settings.json` via `CameraSettingsStore` |
| Latest frame | `MainWindow::latestFrame_` |
| Product list | stems of `*.json` in the first existing recipes dir (loaded once at startup) |
| Recipe | JSON file in `data/recipes/<product>.json` (re-read on every Trigger) |
| OK/NG counters, OEE | `OeeCounter` singleton (in memory, reset on restart) |
| Cycle stats | `CycleStats` ring buffer (50) inside `InspectionRunner` |
| Current user / role | `SessionManager` (role) + `MainWindow::currentRole_` (Operator/Engineer UI switch, admin only) |
| Dev/Prod mode | `ModeManager` singleton, default **Dev** |
| MES config | `data/mes_config.json` loaded by `MainWindow::initMes()`; default `enabled=false` when missing/invalid |
| App settings | `data/app_settings.json` / `<appDir>/app_settings.json` via `AppSettingsStore` (`capturingDelayMs`, default 400) |
| Ink calibration log | `<appDir>/logs/ink_calibration.csv`, appended by `InkCalibrationLog` on every `inspectionCompleted` |

## 4. Recipe model and rule engine

`Recipe` = `productName`, `rois` (`QVector<RoiDef>`), `frameSize` (`frame.w/h`), `frameCropPct`.
Each `RoiDef`: `name`, `roi` (pixels), `type` (`text` | `logo`), `enabled`, `psm`,
`invert`, `whitelist`, `templatePath`, `matchThreshold`, `expectedText`, `format`,
`ambiguousFix`, `ignoreTrailingPunct`, `minMarginPx`, `minInkRatio`, `maxShiftPx`,
`refInkRatio`, `refInkWidth`, `faintInkFactor`.

- **OCR preprocessing + Tesseract** (ported from the Phase 1 bench; pure `QImage` in
  `OcrPreprocess.h/.cpp`, no OpenCV in the app):
  - Polarity normalised per field (`invert`), median blur (3×3 for multi-line text,
    5×5 for single-line fields) — no 2 %–98 % contrast stretch any more.
  - Multi-line `textBlock` (`expectedText.size() > 1`): rows are split into line
    bands by horizontal projection (`detectLineBands`), each band is scaled to a
    ~38 px cap height (area-average downscale) and padded 20 px with the band's
    median gray (`fitLineImage`), then every line is recognised **in parallel**
    (`QtConcurrent::blockingMapped`, one Tesseract call per line, `--psm 7 --oem 1
    -l eng --dpi 300`, single process writing `.hocr` + `.tsv`,
    `-c lstm_choice_mode=2 hocr tsv`). Per-line whitelist is built from character
    **classes** present in the expected line (`whitelistForLine`: A–Z if any
    uppercase, a–z if any lowercase, 0–9 if any digit, the punctuation marks used),
    never only the letters that happen to appear in `expectedText`.
  - Single-line fields (`serialId`): native size, 5×5 median, 20 px median padding,
    recipe `psm`/`whitelist`.
  - Token filter (`OcrParsing.h/.cpp`): keep token when `area ≥ 16 px²` and
    (`TSV word conf ≥ 60` **or** mean hOCR per-char conf ≥ 60) — TSV word conf is 0
    for correct out-of-dictionary tokens, the char confs come from hOCR.
  - **Text-block ink gate** (`InkRules::analyzeTextBlockInk`, checked before the
    OCR verdict, OCR still runs so product name / FCC can be filled):
    `minInkRatio` → `TEXT_NOT_PRINTED`; `inkRatio < faintInkFactor × refInkRatio`
    → `TEXT_FAINT`. Recipe `textBlock`: `minInkRatio 0.03`, `refInkRatio 0.1445`
    (measured on `ok.png`), `faintInkFactor 0.90`. This keeps faint boards
    (e.g. `NG_02`) NG on `textBlock` even though the cleaner OCR can read them.
  - Debug images (`debug_textBlock.png`, `debug_textBlock_line<N>.png`,
    `debug_<name>.png`) are written **only** when `AOI_OCR_DEBUG` is set
    (`set AOI_OCR_DEBUG=1`); default is off (no disk writes on the line).
  - **One OCR batch per board**: `QtInspectionEngine` prepares every text job first
    (N line images of the text block + the serial field) and runs them in a single
    `QtConcurrent::blockingMapped` wave. Temp per-line image is `line.bmp` (BMP,
    cheap to encode) in a `QTemporaryDir`. Results still fill `RoiResult` in recipe
    order; `RoiResult::inkRatio` / `inkWidth` carry the measured values.
  - **Calibration CSV**: `logs/ink_calibration.csv` gets one row per Trigger
    (`timestamp,serial,verdict,textBlock.inkRatio,serial.inkRatio,serial.inkWidth,errors`).
- **Text fields** (`TextRules`): Tesseract per ROI → lines aligned to `expectedText`
  (difflib-style, avoids cascade), confusable repair `I↔1, l↔1, L→1, O↔0, S→5, B→8, Z→2`
  only where expected proves a digit, `format` regex for serial (`^BN[A-Z0-9]{7}$`),
  trailing punctuation optional. `ignoreTrailingPunct=false` for `textBlock`
  (`BONX INC.` keeps its dot).
- **Ink geometry** (`InkRules`): serial must sit inside the white pill with
  `minMarginPx`; `SERIAL_PARTIAL` (inkRatio < 0.6×`refInkRatio` or width < 0.85×`refInkWidth`)
  is checked before `SERIAL_OFFSET`. `minInkRatio` gates "nothing printed".
- **Logo fields** (`QtTemplateMatcher`): template image must be a tight crop;
  ROI supplies slack; coarse stride 4 + refine; reports `matchDx/matchDy`;
  passes when score ≥ `matchThreshold`, shift ≤ `maxShiftPx`, ink ≥ `minInkRatio`.
- **Verdict**: any failing ROI or invalid result → NG; `InspectionRunner` records it
  in `OeeCounter` and emits `inspectionCompleted`.
- **OCR engine**: `createOcrEngine()` in `TesseractCliEngine.cpp` finds `tesseract.exe`
  (bundled in `Tesseract-OCR\`) or returns nullptr (the old `StubOcrEngine.cpp` was
  removed). Interface is `IOcrEngine::recognizeLine(lineImage, OcrLineOptions)` →
  `OcrLineResult` (text, per-char conf log, dropped tokens). Planned: YOLO ONNX behind `IOcrEngine`
  (`aoi_yolo_training` repo, handover `laser_ocr.onnx` + `labels.txt` + `model_card.json`).

**Coordinate space:** ROIs are pixel coordinates of the frame they were authored
against (`recipe.frameSize` + `frameCropPct`). MVS crops are centred on the same
sensor, so when the live frame has another size the ROIs are shifted by half the
size delta (`dx=(actualW−refW)/2`, `dy=(actualH−refH)/2`, w/h unchanged) through
`translateRectToFrame()` / `translateRoisToFrame()` (`Recipe.h`):
- `InspectionRunner` translates `recipe.rois` before calling the engine and logs
  `[Inspection] ROIs translated …`; enabled ROIs that fall outside the live frame
  are logged as `ROI '<name>' is outside the live frame`.
- `BoundedPage` keeps the in-memory recipe in the live frame's pixels
  (`applyLiveFrameToRecipe()` on recipe load and on every real frame-size change),
  shows a `warningBanner` listing enabled ROIs that do not fit the live frame, and
  Save re-anchors `frame.w/h/cropPct` to the live frame.
No scaling is applied: a different sensor resolution/binning still needs new ROIs.

## 5. UI map, gating, theme, i18n

`stackedWidget_` order: **0 Main, 1 Settings, 2 Motion, 3 Diagnostics, 4 Bounded**.
Nav actions carry `setData(index)`; `onPageChanged` checks `navGroup_->actions().at(index)`.

Visibility (login role, `applyRoleToUi`): operator sees **Main + Diagnostics** only;
admin also sees Settings, Motion, Bounded, Import, Mode toggle, Role combo.
Enablement (`applyModeToUi`): Settings/Motion/Bounded + Main Start/Stop are enabled
**only in Prod mode with Engineer role**; otherwise a tooltip explains why and the
app jumps back to Main if the current page became locked.
Import: Dev allows CSV/BMP; Prod BMP only. Capture saves
`<appDir>/captures/cap_yyyyMMdd_HHmmss_zzz.bmp`.

`BoundedPage` (admin): edits all recipe fields (17-row detail form, incl. `faintInkFactor`); writes
`Recipe::recipesWriteDir()/currentProduct_.json`, records live frame size/cropPct,
warns on overlapping text ROIs, can draw overlays on Main. Product lifecycle buttons
sit next to the product selector: **New product** (clones the recipe on screen into
a new `<name>.json`, memory only until Save), **Rename** (renames the recipe file in
source + build-mirror dirs, updates the JSON `productName`), **Delete product**
(moves the recipe file(s) to the Recycle Bin via `QFile::moveToTrash`). Product names
are `[A-Za-z0-9_-]{1,48}`, unique case-insensitively, and double as file stem and
MES `productId`. `productsChanged()` makes `MainWindow` refresh the InfoPanel
product selector without a restart.

**Theme:** `app/theme/00_base … 50_components.qss` — user-authored; any UI/widget
change must be checked in all three languages and styled there. The product-name
dialog (`QDialog#productNameDialog`) and product buttons
(`#newProductButton/#renameProductButton/#deleteProductButton`) have their own
section in `50_components.qss`.
**i18n:** add/remove a key in `en.json`, `vi.json` and `zh.json` together
(177 keys each today).

## 6. Camera settings persistence & reconnect policy

- Settings → Apply updates `cfg_`, saves **`camera_settings.json`** next to
  `aoi_app.exe` (JSON: `source`, `ip`, `exposureUs`, `gainDb`, `blackLevel`,
  `autoWhiteBalanceOnce`, `frameRateFps`, `frameRateEnabled`, `gigePacketSize`,
  `grabImageNodeNum`, `width`, `height`, `cropMode`, `cropPct`; **not** `filePattern`).
  On next launch `main.cpp` loads it over the built-in defaults; a CLI image/folder
  argument still forces `source=file`. `deploy.bat` never ships this file.
- **Reconnect** (`FrameThread`): a hardware source (`gigE`) that fails to open is
  retried 3 times with waits of 1 s, 2 s, 3 s, then gives up (`failed` +
  `connected(false)`) until the user presses Apply again. Three consecutive `grab()`
  failures are treated as a lost link: the camera is closed and the same retry chain
  runs. The file source fails immediately (no retry).
- `FileCamera` plays every image in the folder in a loop at `frameRateFps` (default
  5 fps), newest mtime first. For deterministic tests pass a single file on the
  command line: `aoi_app.exe path\to\frame.bmp`.

## 7. MES integration

`data/mes_config.json`: `enabled`, `sendOnPassOnly`, `failOnMesReject`,
`ignoreSslErrors`, `url`, `payloadFormat` (`json` | `xml` | form/SFIS variants),
`timeoutMs`, `programId`, `device`, `tsp`, `password`.
On a valid result `MainWindow::onInspectionCompleted` posts `serial`, `productId`,
`fccId`, `frameId`, `status` (OK/NG), `processingMs`, defects for failed ROIs
(skipped when `sendOnPassOnly` and NG, or when serial is empty). MES rejection with
`failOnMesReject=true` flips the on-screen result banner to Fail (OEE keeps OK).
Diagnostics page can test-send, query a serial and reload the config.
XML parsing is token-based (handles any root wrapper).
Safety: when `mes_config.json` is missing or invalid (also on a failed reload) the
client falls back to `MesConfig{}` (`enabled=false`) so nothing is sent to the
default URL; the startup log says `[MES] ...; MES disabled (enabled=false)`.
Every send/query outcome is written to the log (`[MES] send OK ...` / `[MES] send
FAILED ...`, `[MES] query OK/FAILED ...`) in addition to the toast.

## 8. Tests

`test_all.bat Debug` → **21/21** (file_camera, productdata, oeecounter, camera_settings, appsettings, inkcalibration,
roiframe, applogger, test_recipe, test_textrules, test_cyclestats, inspectionrunner,
test_inkrules, test_templatematcher, test_toast, hikcamera_compiles,
hikcamera_integration, test_mesclient, test_ocrpreprocess, test_ocrparsing,
ocrsamples). `ocrsamples` runs the real engine on the 4 sample frames and needs
`tesseract.exe` (found as in the app); without it, it prints SKIP and exits 0.
They cover services/rules/matcher/MES/Hik-mock/OCR pipeline. **UI, gating, MES end-to-end and real
camera behaviour are verified manually** — keep the manual checklist in the team notes.

## 9. Known risks & real-environment notes

| # | Issue | Status |
|---|---|---|
| R1 | **Recipe coordinate space.** ROIs are absolute pixels for the recipe's `frame.w/h` (e.g. `3280×2188`, 60 % centred sensor crop). Different centred crop size is handled: ROIs shift by `((actualW−refW)/2, (actualH−refH)/2)` at runtime (`InspectionRunner`) and in Bounded (`applyLiveFrameToRecipe`, with `warningBanner` + log warning when an enabled ROI ends up outside the frame). Still open: a different sensor resolution / binning needs new ROIs (no scaling). | done for centered crop; scaling out of scope |
| R2 | **Trigger timing.** `latestFrame_` is whatever frame arrived last; no PLC/hardware trigger yet, and a Trigger pressed during the 1.5 s Pass/Fail dwell is accepted (only Capturing/Processing are blocked). | pending PLC phase |
| R3 | **MES offline.** Send is fire-and-forget: a failed POST is not queued or retried. `mes_config.json` is enabled and points at `127.0.0.1:5000`, so with no server every PASS shows MES ERROR and the banner flips to Fail. | open (discuss later) |
| R4 | **Counters persistence.** OK/NG/OEE counters reset on restart; no per-shift/per-day data file yet. OEE availability/performance stay 100 % because `addRunSeconds` is never called (OEE = yield today). | planned (per shift/day) |
| R5 | **Relative `templatePath`.** Recipes store `data/recipes/logo_1.png`, which Qt resolves relative to the **current working directory**, not the exe folder. Starting from a shortcut with a different "Start in" breaks logo loading (`cannot load template`). Fix: resolve relative template paths against the recipes/exe dir. | open |
| R6 | **Production tree freshness.** `build\app\Release` must be rebuilt (`build_production.bat`) after rule/UI changes before `deploy.bat Release build\app`. | per release |
| R7 | **Password hashing.** `users.json` uses unsalted SHA-256. Accepted for offline internal use; study/salt later. | noted |
| R8 | **Duplicate OCR factory.** `StubOcrEngine.cpp` and `TesseractCliEngine.cpp` both defined `createOcrEngine()` (LNK4006). | done (stub removed) |
| R9 | **Product list refresh.** The product combo is filled only at startup; a newly saved recipe is not listed until restart. | done (`BoundedPage::productsChanged` → MainWindow refreshes InfoPanel) |
| R10 | **CSV / ProductData.** Imported CSV only updates the lot count label; not used in MES or checks. | open |
| R11 | **Disk usage.** Each Capture writes a 20 MB BMP; logs and captures accumulate with no rotation. | noted |
| R12 | **FileCamera demo race.** With a mixed folder the frame changes every 200 ms, so verdicts vary per Trigger; deterministic runs need a single file argument. | by design |
| R13 | **Camera IP default.** `CameraConfig` default IP `192.168.100.10` may not match the station camera (`192.168.1.100` in tests); the station's own IP is now saved once via Settings → Apply. | mitigated by §6 |

## 10. Roadmap / backlog

**Done (recent):** camera tab removed; role/mode gating for Settings/Motion/Bounded;
XML MES parsing; deploy zip fixed (theme dir, stale files, vc_redist); camera settings
persistence; camera reconnect with 1/2/3 s backoff; R1 centred-crop ROI translation
(runtime + Bounded banner/log); multi-product lifecycle in Bounded (New product =
clone, Rename, Delete to Recycle Bin, R9 combo refresh); Phase-1 OCR pipeline ported to
C++ (per-line parallel Tesseract with hOCR/TSV confidence filter, textBlock ink gate
with recipe `faintInkFactor`, `AOI_OCR_DEBUG` flag, R8 stub removed); ink calibration
CSV (`logs/ink_calibration.csv`, one row per Trigger); MES safe default
(`enabled=false` when config missing/invalid) + send/query result logging; single
parallel OCR batch per board with BMP temp line images; configurable capturing delay
(`data/app_settings.json` `capturingDelayMs`, default 400); 21 unit tests.

**Next (planned):**
1. R5 — resolve recipe/template relative paths against exe/recipes dir.
2. R4 — persist counters per shift/day (CSV/JSON log + reset on new shift).
3. OEE design once real production data exists (availability/performance inputs).
4. Scan a batch of real OK/NG boards and recalibrate `refInkRatio` / `faintInkFactor`
   / serial geometry references from `logs/ink_calibration.csv` (live OK ink was
   0.139-0.141 vs static ref 0.1445; live serial ink 0.063-0.073 vs ref 0.0858).

**Later:**
- YOLO OCR: `YoloOcrEngine` + ONNX Runtime (replace Tesseract; training repo
  `D:\Users\alger_pham\Desktop\AOI\aoi_yolo_training\`: label 100–150 boards, split 70/20/10,
  train, export `laser_ocr.onnx`; install cv2/ultralytics/onnx only after licence check).
- MES: retry/queue on failure, real server schema (R3).
- PLC/hardware trigger.
- ADLINK motion (`AOI_WITH_ADLINK`, MotionPage exists, untested).
- User management (change password, add users), security hardening (R7).

## 11. Developer conventions

- Do **not** commit/push — the owner commits himself.
- Any UI change: keep `app/theme/*.qss` in sync and `en/vi/zh.json` key counts equal.
- After code changes: `build.bat Debug` then `test_all.bat Debug` (21/21).
- Release: `build_production.bat "<MVS_SDK>"` → `deploy.bat Release build\app`.
- Project files/scratch stay in the repo (or `./.scratch/`), not `%TEMP%`.
- Installing software on company machines requires the licence-check skill first.
