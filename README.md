# Model Shots

[![CI](https://github.com/Lightwell-bg/model-shots/actions/workflows/ci.yml/badge.svg)](https://github.com/Lightwell-bg/model-shots/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

Developed by [centerAI.eu](https://centerai.eu).

Russian version: [README_RU.md](README_RU.md) | Developer quick start (Russian): [docs/QUICK_START.md](docs/QUICK_START.md) | Changelog: [CHANGELOG.md](CHANGELOG.md)

![Model Shots main window](docs/images/en/main.png)

## Download & install

Version 1.1.0 for Windows 10/11 (64-bit). Two ways, with the same program and settings (Windows registry): the `.msi` installer (recommended for most people) or the portable ZIP. The interface is available in English and Russian (see "Interface language"), with built-in offline help in the chosen language: "Help" → "Help" (F1). Drag the divider between the left and right columns to resize them (the layout is remembered); hover or click a small "?" badge next to a title for a quick hint.

**Installer (`.msi`).** Download `ModelShots-1.1.0-win64.msi` from the [latest release](https://github.com/Lightwell-bg/model-shots/releases/latest) ("Assets" list) and run it. It installs for the current user only, needs no administrator rights, default folder `%LOCALAPPDATA%\Programs\Model Shots` (can be changed in the wizard). The wizard is in Russian ("Далее" = Next, "Установить" = Install, "Готово" = Finish) and creates "Model Shots" shortcuts in the Start menu and on the desktop. No `vc_redist` needed. Update: run a newer `.msi` (settings and an edited `config.ini` are kept). Remove: Windows Settings → Apps → Installed apps (Windows 11) or Apps & features (Windows 10) → Model Shots → Uninstall.

**Portable ZIP.** Download `ModelShots-1.1.0-win64.zip` from the same list, unpack it (right-click, "Extract All…") and start `ModelShots.exe`. On a clean computer run `vc_redist.x64.exe` from the program folder once.

F3D and the Word guides are in the program folder either way.

User documentation:

- User guide (Word): [docs/Model_Shots_User_Guide_EN.docx](docs/Model_Shots_User_Guide_EN.docx) (English) | [docs/Model_Shots_User_Guide_RU.docx](docs/Model_Shots_User_Guide_RU.docx) (Russian). The same guides in PDF: [English](docs/Model_Shots_User_Guide_EN.pdf) | [Russian](docs/Model_Shots_User_Guide_RU.pdf).
- Step-by-step installation guide: [docs/INSTALL_EN.md](docs/INSTALL_EN.md) (English) | [docs/INSTALL.md](docs/INSTALL.md) (Russian).

## Interface language

Menu "Settings" → "Язык / Language" → "English" or "Русский" (in the Russian interface the menu is "Настройки"). The language switches at once, without a restart, and keeps the open model, front view, selected views and results; it cannot be changed while images are being saved. It is remembered, and "Reset settings…" keeps it. On the first start a new user gets Russian on a Russian Windows and English otherwise; users of earlier versions stay in Russian. The setup wizard is in Russian only.

The program and the installer are unsigned, so Windows SmartScreen may warn: "More info" → "Run anyway".

## About

Model Shots is a small Windows desktop app. You open a 3D model (STL, OBJ, PLY, GLB/GLTF, 3MF, FBX, DAE, USD/USDZ, STEP; coloured models are rendered in their own colours), check it in a 3D viewer, choose which way is "front" (by axes or simply by rotating the model in the preview), and save up to six product PNG images (1080x1080): front, side, back, top, bottom and angle (three-quarter) views. Rendering is done by the [F3D](https://f3d.app/) command-line tool; the app only prepares the camera, runs F3D and safely saves the results.

## Stack and verified versions

| Component | Version | Notes |
|---|---|---|
| Language | C++17 | |
| UI / framework | Qt 6.8.3 (msvc2022_64) | installed to `D:\Qt` with aqtinstall |
| Compiler | MSVC 14.50 x64 (VS Build Tools 2026) | Windows SDK 10.0.26100 |
| Build | CMake 4.2.3 + Ninja 1.12.1 | bundled with VS Build Tools |
| Renderer | F3D 4.0.1 (portable ZIP) | `D:\Tools\F3D`; other versions show a warning |
| Tests | Qt Test + ctest, Python 3 + Pillow for render checks | |

## Project structure

```
CMakeLists.txt, CMakePresets.json   build configuration (preset msvc-release)
config.ini.example                  render settings template (copied next to the exe)
src/                                application code
  ViewPresets.*                     axes, camera math, six views, F3D command lines
  CameraState.*                     reads the camera saved by the F3D viewer (Ctrl+Shift+S)
  ModelBounds.*                     model bounding box (STL/OBJ)
  ModelFormats.*                    supported formats, material mode, bounds of other formats from F3D output
  RenderJob.*                       rendering, PNG validation, safe saving
  AppConfig.*                       config.ini loading
  F3dLocator.*                      f3d.exe lookup and version check
  MainWindow.*, main.cpp            user interface
  HelpDialog.*                      built-in help window (pages: res/help/help_ru.html, help_en.html)
  HelpBadge.*                       small round "?" badge with an instant tooltip
  Theme.*                           light theme (Fusion style + one stylesheet)
  Language.*                        interface language (Russian, English): choice and translator
  LazyText.h                        texts that are translated when shown
translations/modelshots_en.ts       English translation (Russian is the source text)
res/                                app icon, help pages, Windows version resource template, Qt resource
tests/                              Qt tests, fake F3D, real F3D test
tools/                              make_test_models.py, check_renders.py, check_colors.py, make_icon.py
  make_user_guide.py                builds the Word guides (text: user_guide_ru.py, user_guide_en.py)
  make_installer_art.py             draws the MSI wizard pictures (installer/*.bmp)
installer/                          MSI sources: Product.wxs, Russian strings, wizard bitmaps
bin/package.ps1                     packaging script (release ZIP)
bin/make_msi.ps1                    builds the .msi installer from the release ZIP
licenses/                           LGPL-3.0 and GPL-3.0 texts (Qt)
docs/QUICK_START.md                 developer quick start (Russian)
docs/INSTALL.md, docs/INSTALL_EN.md user installation guides (Russian, English)
docs/Model_Shots_User_Guide_*.docx  illustrated Word user guides (Russian, English), also in the package
docs/Model_Shots_User_Guide_*.pdf   the same guides as PDF
docs/images/, docs/images/en/       screenshots (Russian, English)
LICENSE, THIRD_PARTY_NOTICES.md     MIT licence of the project; Qt, F3D, vc_redist notices
.github/workflows/ci.yml            CI: build + tests on windows-latest
```

## Build and run (PowerShell on Windows)

This section is for developers. All commands are for PowerShell. If Qt is installed elsewhere than `D:\Qt\6.8.3\msvc2022_64`, set the environment variable `QT_ROOT_DIR` to your Qt folder (the one that contains `bin` and `lib`) before `cmake --preset msvc-release`; it takes priority over the preset default (CI uses this too). The app has no `.env` and no secrets (see "External services").

### 1. Virtual environment and dependencies

The only Python dependency is `aqtinstall` (it downloads Qt). Run in the project folder:

```powershell
python -m venv .venv
.venv\Scripts\Activate.ps1
pip install aqtinstall
```

The prompt should start with `(.venv)`. If PowerShell refuses to run the script, run `Set-ExecutionPolicy -Scope Process Bypass` once in that window and repeat.

For the render check script you also need Pillow: `pip install pillow`.

### 2. Install Qt

```powershell
aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O D:\Qt
```

Result: the folder `D:\Qt\6.8.3\msvc2022_64`. The command installs all base Qt archives, including `qttools` (LinguistTools: `lrelease`, `lupdate`) and `qttranslations` (Qt's own Russian texts); the build needs both and stops with a message if one is missing. If you limit the download with `--archives`, use `--archives qtbase qttools qttranslations`.

### 3. Download F3D

Download `F3D-4.0.1-Windows-x86_64.zip` from <https://github.com/f3d-app/f3d/releases/tag/v4.0.1> (SHA256 `7C36B7ABC2929DAFB7D93FC132354D69DBC1EA05C6BF858E7C70D75676CA56F8`) and unpack it to `D:\Tools\F3D`. The executable is then `D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`. Nothing is added to the system PATH.

### 4. Build tools: Visual Studio developer shell

Install "Visual Studio Build Tools 2026" with the "Desktop development with C++" workload (MSVC, Windows SDK, CMake, Ninja). Then, in each new PowerShell window, enable the build environment for that window:

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
```

A banner "Visual Studio 2026 Developer PowerShell" appears (a harmless "vswhere.exe" message may precede it); after it `cmake` is on PATH for that window. Verified to work in PowerShell.

### 5. Configure, build, test, run

```powershell
cmake --preset msvc-release
cmake --build --preset msvc-release
ctest --preset msvc-release
.\build\msvc-release\ModelShots.exe
```

`ctest` should report `100% tests passed, 0 tests failed out of 11`; without `MODELSHOTS_F3D` the two real-F3D tests are listed as skipped, never as passed (see Testing). The build runs `windeployqt` after linking (CMake option `MODELSHOTS_DEPLOY_ON_BUILD`, default ON), so `build\msvc-release\ModelShots.exe` starts from a plain PowerShell window without Qt on PATH. `config.ini` is copied next to `ModelShots.exe` on the first configure only and is never overwritten afterwards; edit it to change render settings.

## Translations

Russian is the source language of every `tr()` text; English is `translations/modelshots_en.ts`, compiled into the exe at build time. After adding or changing texts refresh the file (PowerShell, project root; the command is also in `CMakeLists.txt`):

```powershell
D:\Qt\6.8.3\msvc2022_64\bin\lupdate.exe -extensions cpp,h -locations none -source-language ru_RU -target-language en_GB src -ts translations\modelshots_en.ts
```

Translate the new entries (Qt Linguist `D:\Qt\6.8.3\msvc2022_64\bin\linguist.exe` or a text editor), run the command again (it must report no new and no obsolete strings), then build and run the tests (`test_language` checks the translation). The help pages `res/help/help_ru.html` and `help_en.html` are edited by hand, both together.

## How to point the app to f3d.exe

The app looks for `f3d.exe` in this order:

1. the path saved earlier with the button "Locate f3d.exe…";
2. `<app folder>\f3d\bin\f3d.exe`;
3. `<app folder>\f3d.exe`;
4. PATH.

If nothing is found, click "Locate f3d.exe…" and choose `f3d.exe` (for example `D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`). The path is remembered. The tested version is 4.0.1; with another version the app shows a warning.

## User guide: open a model, choose the front, save the PNGs

The window has numbered cards 1-3 on the left; on the right are the result (six thumbnails and a collapsed "Log") and, under it, card "4 Saving".

1. Start `ModelShots.exe`.
2. Card "1 Model": click "Open model…" and choose a model file (`.stl .obj .ply .glb .gltf .3mf .fbx .dae .stp .step .usdz .usd .usda .usdc`), or drag a single file anywhere into the window (the dashed frame "Drag a 3D model here (STL, OBJ, PLY, GLB, 3MF, USDZ, STEP…)" turns blue while you drag). The file name, its folder, size and a colour hint ("STL has no colour — neutral grey" or "Colours and materials from the file") appear below the frame. For an OBJ whose `.mtl` is missing or defines only one material, an amber warning appears under the hint (and in the log): the model will be grey / one-coloured. If the same folder holds a file with the same name and a colour-capable format (`.usdz`, `.3mf`, `.glb`, `.gltf`, `.usd`, `.usda`, `.usdc`, `.fbx`, `.dae`, `.ply`, searched in this order), a line "Model.usdz is next to it — it may have colours." and the button "Open Model.usdz" appear under the OBJ hints; the button loads that file exactly like "Open model…".
3. Card "2 Front view": choose what counts as the front of the model.
   - "By axes" (default): set "Model up" (which axis points up) and "Front faces" (which axis the front faces). The defaults are usually right (see "Views and axes"); the choice is remembered per file extension.
   - "As in 3D viewer": click "Open 3D viewer", rotate the model in the F3D window so that it looks the way the front should look, then press **Ctrl+Shift+S** in that window. The app picks the camera up within a moment, switches to this mode and shows "Front view received: ..." in green. The F3D window can stay open: rotate and press Ctrl+Shift+S again to change the front. The viewer opens at the current front. Loading another model clears the received camera and returns to "By axes". If you start a save in this mode before a camera was received, the app asks you to rotate the model in F3D and press Ctrl+Shift+S first.
   - Checkbox "Snap to the nearest axis" (on by default, remembered): the received camera is rounded to the nearest model axes, so the images are straight even if the model was rotated slightly by hand. Switch it off to use the exact camera; toggling it re-calculates the front immediately.
4. Card "3 Views": tick the views to render (all six by default, remembered). The label shows "Selected N of 6"; with nothing ticked "Save renders" is disabled.
5. Card "4 Saving": click "Choose folder…" and choose the folder for the PNGs, then click "Save renders". The thin progress bar and the status line show the progress; "Cancel" (visible only while rendering) stops the export.
6. If files with the same names already exist (only the selected views are checked), a dialog lists them. "Overwrite" replaces them, "Cancel" cancels the export and leaves them untouched.
7. The right panel shows each saved image as a thumbnail (click it to open the PNG); a failed, skipped or conflicting view shows a red "✘" with a short reason (full text in the tooltip). A result dialog lists every view with a check mark or a cross. The button "▸ Log" expands the full log.
8. At the bottom: the F3D version, the path to `f3d.exe` and the button "Locate f3d.exe…".

Files are named `<model>_<view>.png`, see the table below.

## Menu

The menu bar duplicates the buttons and adds a few extras (an action is greyed out exactly when its button is).

- "File": "Open model…" (Ctrl+O); "Recent models" (last 8 models, newest first, a missing file is greyed out, "Clear list" empties the list); "Choose folder for renders…"; "Save renders" (Ctrl+S); "Open folder with renders" (opens the output folder in Explorer); "Exit" (Ctrl+Q).
- "View": "3D viewer" (F5); "Log" (Ctrl+L, shows or hides the log).
- "Settings": "Язык / Language" ("Русский" or "English"); "Locate F3D…"; "Reset settings…" (after a confirmation clears all stored settings except the interface language: output folder, F3D path, selected views, orientations, recent models; F3D is searched again).
- "Help": "Help" (F1: the built-in offline help window in the interface language, non-modal, one window at a time: quick start, front view, views, colours and formats, saving, menus and shortcuts, settings, troubleshooting, about; sources `res/help/help_ru.html` and `res/help/help_en.html`, compiled into the exe); "Developer website (centerAI.eu)" and "Project on GitHub" (open the pages in the default browser); "About" (version, F3D and Qt versions, developer centerAI.eu, GitHub link, licences: Qt LGPLv3, F3D BSD-3-Clause); "About Qt".

## Views and axes

- **U** ("Model up"): the model's up axis. +Z by default for STL, 3MF, PLY and STEP, +Y for OBJ, GLB/GLTF, FBX, DAE and USD/USDZ (see the table below).
- **F** ("Front faces"): the axis the front of the model faces; only axes perpendicular to U are offered. Defaults: -Y when U is +Z, +Z when U is +Y.
- **R = U x F**: the model's right side as seen by a viewer standing in front of it.

In "As in 3D viewer" mode F and U come from the camera saved in F3D (F = direction from the focal point to the camera, U = view-up made perpendicular to F); with snapping both become the nearest axes.

| View | File | Camera position |
|---|---|---|
| front ("Front") | `<model>_front.png` | on axis F |
| side ("Side (right)") | `<model>_side.png` | on axis R (view from the right side) |
| back ("Back") | `<model>_back.png` | opposite to F |
| top ("Top") | `<model>_top.png` | above, along U; the model's back is at the top of the image |
| bottom ("Bottom") | `<model>_bottom.png` | below, along -U; the model's front is at the top of the image |
| angle ("Angle ¾") | `<model>_angle.png` | at `normalize(normalize(F + R) * cos25 + U * sin25)`: three-quarter from front-right, 25 degrees above |

| Format | Colours from the file | U (up) | F (front faces) |
|---|---|---|---|
| STL | no, neutral grey | +Z | -Y |
| PLY | yes, vertex colours | +Z | -Y |
| OBJ | yes, via the `.mtl` next to the file | +Y | +Z |
| GLB / GLTF | yes, materials of the file | +Y | +Z |
| 3MF | yes, materials / colours of the file | +Z | -Y |
| FBX | yes, materials of the file | +Y | +Z |
| DAE | yes, materials of the file | +Y | +Z |
| STEP / STP | yes, colours of the file | +Z | -Y |
| USDZ / USD / USDA / USDC | yes, colours and materials of the file | +Y | +Z |

An OBJ needs its `.mtl` file (and any textures it references) in the same folder as the `.obj`, otherwise it is rendered without colours. The up axis is only a default: pick another one in the "Front view" card if the model comes out lying on its side.

No colours in an OBJ from Fusion: Fusion's OBJ export writes a single material into the `.mtl` (one `newmtl` used by every body), so the model is grey or one-coloured in any viewer. The app shows an amber warning in this case. For a coloured result export from Fusion as USDZ ("File → Export", file type "USDZ"), or as 3MF / GLB, and open that file instead.

3MF colour note: colours from `<m:colorgroup>` are shown. Slicer files that only use `<basematerials>`, or per-triangle colours with just `p1` (without `p2`/`p3`), may render in one colour or with white gradients. This is a limitation of assimp inside F3D 4.0.1 and the app cannot fix it.

Formats checked with real F3D renders (geometry and scale measured, colours checked where the format has them): STL, OBJ, OBJ + MTL, PLY, GLTF, GLB (including a root node transform: translation and scale), 3MF, DAE, USDA and USDZ (colour per mesh via `primvars:displayColor`; USD files are read by the USD plugin of F3D 4.0.1, and a real Fusion USDZ was also rendered by hand). FBX and STEP/STP are only accepted by the app (F3D can open them) and are NOT tested: there is no generator for test files in the repository.

Rendering parameters per view: orthographic camera, background `#F2F2F2`, FXAA. STL has no colours, so it gets a neutral material (`#B8BCC2`, metallic 0, roughness 0.6). PLY is rendered with `--coloring-mode=direct` (vertex colours; F3D shows a PLY grey otherwise). All other formats keep the materials of the file. For formats the app cannot read itself (everything except STL/OBJ) the bounding box is taken from the output of `f3d --no-config --no-render --verbose=debug <model>` ("Scene bounding box: ..."); if F3D cannot load the model, all views fail with "Cannot read the model".

## Same scale and margins

All views use one camera reset (looking along -F) and are rotated with `--camera-azimuth-angle` (side 90, back 180, angle 45) and `--camera-elevation-angle` (top +90, bottom -90, angle 25). One shared zoom is used: `zoom = frame_fill * E_front / max(E_v over the selected views)`, where E is the larger side of the projected bounding box. So the scale is identical in all selected views and the largest view fills `frame_fill` (0.9) of the frame, leaving at least 5 % margin on each side. The zoom depends on the set of selected views, so a subset may be scaled slightly differently from the full set.

Measured with `tools/check_renders.py` (all six views, `--views=front,side,back,top,bottom,angle`): the scale agrees between views within the 1 % tolerance of the check for STL +Z/-Y, OBJ +Y/+Z and STL +Z/+X (an earlier three-view measurement gave at most 0.14 %).

## Error handling

- Missing or invalid `f3d.exe`, or a different F3D version: a message or a version warning; export is blocked until `f3d.exe` is found.
- F3D crashes or returns an error: the view is marked failed with the reason; other views continue.
- F3D hangs: it is killed after `timeout_sec` (default 120 s) and the view is marked failed.
- F3D writes a broken file: the PNG is validated (signature, decoding, exact size) before saving; invalid output is rejected.
- Existing files: overwritten only after the "Overwrite" confirmation. A file that appears during the export is reported as a conflict and not overwritten.
- A failed view never damages an old file: F3D writes into a per-run temporary folder and the target is replaced atomically only after validation.
- Unsupported or multiple dropped files: a hint in the status line.

## config.ini

Place `config.ini` next to `ModelShots.exe` (copy from `config.ini.example`). Section `[render]`; invalid values fall back to the defaults.

| Key | Default | Range / meaning |
|---|---|---|
| `resolution` | 1080 | square output, 256..4096 px |
| `background` | #F2F2F2 | background colour `#RRGGBB` |
| `stl_color` | #B8BCC2 | STL material colour |
| `stl_metallic` | 0 | 0..1 |
| `stl_roughness` | 0.6 | 0..1 |
| `frame_fill` | 0.9 | share of frame filled by the largest view, 0.3..0.98 |
| `anti_aliasing` | fxaa | none, fxaa, ssaa, taa |
| `timeout_sec` | 120 | per-view timeout, 5..1800 s |

## External services

The only external component is F3D, a local program: no accounts, no API keys, no network access and no secrets. There is therefore no `.env` file. F3D docs: <https://f3d.app/docs/>.

## Packaging

After a successful build, in the same PowerShell window where the Visual Studio developer shell is enabled (step 4; without it windeployqt cannot find the MSVC runtime and prints "VCINSTALLDIR is not set"; the script then stops because `vc_redist.x64.exe` or `dxcompiler.dll` is missing), from the project root:

```powershell
# default: F3D from D:\Tools\F3D\F3D-4.0.1-Windows-x86_64 bundled as f3d\bin\f3d.exe
.\bin\package.ps1

# F3D from another folder (the one that contains bin\f3d.exe)
.\bin\package.ps1 -F3dDir D:\Tools\F3D\F3D-4.0.1-Windows-x86_64

# without F3D (the user points the app to f3d.exe)
.\bin\package.ps1 -NoF3d

# release archive dist\ModelShots-<version>-win64.zip (fails if it already exists)
.\bin\package.ps1 -Release
```

The package also contains the two Word guides from `docs\`. To build the `.msi` installer, run after `.\bin\package.ps1 -Release` (the first run downloads the pinned WiX 3.14.1 tools into `build\tools`):

```powershell
.\bin\make_msi.ps1
```

To regenerate the guides (needs `python-docx` and `pillow`; `--update-toc` and `--pdf` need installed Microsoft Word; `--pdf` also rewrites the tracked `docs\*.pdf`):

```powershell
.venv\Scripts\Activate.ps1
pip install python-docx pillow
python tools\make_user_guide.py --update-toc --pdf
```

The English screenshots come from `docs\images\en\`, the Russian ones from `docs\images\` (the F3D viewer and setup wizard pictures are shared). Both sets are made by `test_mainwindow docScreenshots` (see "Verification status"; `MODELSHOTS_SHOT_LANG=en` makes the English set).

Close `ModelShots.exe` started from `dist\ModelShots\` first: the script stops with "Close the programs running from ..." and deletes nothing while it runs.

Result: folder `dist\ModelShots\` (exe, `config.ini`, `README.txt` for users, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses\`, Qt libraries via windeployqt, F3D) and `dist\ModelShots-<version>.zip`. An existing ZIP is never overwritten: `-2`, `-3` ... is appended. With `-Release` the name is fixed, `dist\ModelShots-<version>-win64.zip`, and the script fails if that file exists. To publish: upload that ZIP as an asset of a GitHub release tagged `v<version>`. The version is taken from `project(VERSION ...)` in `CMakeLists.txt`. Optional parameter `-QtDir` (default `D:\Qt\6.8.3\msvc2022_64`).

**Microsoft Visual C++ runtime:** windeployqt puts the installer `vc_redist.x64.exe` into the package instead of the runtime DLLs. On a computer without the "Microsoft Visual C++ 2015–2022 Redistributable (x64)" (check: Settings → Apps → search "Visual C++"), double-click `vc_redist.x64.exe` in the package folder once and click "Install" before starting `ModelShots.exe`; otherwise Windows reports a missing `MSVCP140.dll`/`VCRUNTIME140.dll`.

## Testing

```powershell
ctest --preset msvc-release
```

Real F3D tests (need Python 3 + Pillow: `pip install pillow`). Both are reported as **skipped** when `MODELSHOTS_F3D` is not set:

```powershell
$env:MODELSHOTS_F3D='D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe'
ctest --preset msvc-release -R "test_real_f3d|check_real_renders"
```

`test_real_f3d` renders eleven models (six views each, except one top-only case) and keeps the results in `build\msvc-release\real_renders`; `check_real_renders` then runs `tools\check_renders.py` on them (a_stl_zup +Z/-Y, b_obj_yup +Y/+Z, c_stl_frontX +Z/+X, d_stl_free, e_stl_toponly, and the coloured f_ply +Z/-Y, g_objmtl +Y/+Z, h_gltf +Y/+Z, i_3mf +Z/-Y, j_glb_transformed +Y/+Z with a node transform, k_dae +Y/+Z) and passes only if all PASS. Every run recreates the case folders and writes `manifest.json` (run id + completed cases); with `MODELSHOTS_F3D` set, a missing manifest, case or PNG is a FAIL, never a skip. For the coloured models it also runs `tools\check_colors.py` (Pillow) on the front and angle PNGs: every expected colour (red pole, green tower, blue base) must cover at least 0.3 % of the image by hue (+-15 degrees, saturation above 0.25). The grey STL cases are never judged by colour. To measure a single case by hand: `python tools\check_renders.py MODEL --up=+Z --front=-Y --dir DIR --stem NAME --views=front,side,back,top,bottom,angle` (without `--views` only front, side and angle are checked); test models can be generated with `python tools\make_test_models.py D:\temp\models`.

## License

Model Shots is released under the [MIT License](LICENSE) (copyright centerAI.eu). Third-party components of the release package: Qt 6.8.3 (LGPLv3, linked dynamically, the DLLs may be replaced), F3D 4.0.1 (BSD-3-Clause) and the Microsoft Visual C++ Redistributable. Details and source links: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md); licence texts: [licenses/](licenses/).

## Verification status

- Built and tested on Windows 11 (dev machine): ctest 11/11 with real F3D (without `MODELSHOTS_F3D`: 9 passed + 2 skipped), real F3D renders measured. Documentation screenshots (`docs/images`, `docs/images/en`) come from `test_mainwindow docScreenshots` run with `QT_QPA_PLATFORM=windows`, `MODELSHOTS_REAL_SHOTS`, `MODELSHOTS_F3D` and `MODELSHOTS_SHOT_MODEL` set. The UI tests run offscreen with a fake `f3d.exe`; set `MODELSHOTS_SCREENSHOT=<file.png>` to make `test_mainwindow` save a screenshot of the finished window.
- Windows 10 is NOT verified until a real run on Windows 10 (Qt 6.8 officially supports Windows 10 1809+, but this was not run).
- Not automated (manual check left): the real file dialog, mouse rotation in the F3D window and pressing Ctrl+Shift+S there (tests feed a statefile of the documented format instead).
