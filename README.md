# Model Shots

Russian version: [README_RU.md](README_RU.md) | Quick start (Russian): [docs/QUICK_START.md](docs/QUICK_START.md)

Model Shots is a small Windows desktop app. You open an STL or OBJ model, check it in a 3D viewer, and save three product PNG images (1080x1080): front, side and angle (three-quarter) views. Rendering is done by the [F3D](https://f3d.app/) command-line tool; the app only prepares the camera, runs F3D and safely saves the results.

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
  ViewPresets.*                     axes, camera math, F3D command lines
  ModelBounds.*                     model bounding box (STL/OBJ)
  RenderJob.*                       rendering, PNG validation, safe saving
  AppConfig.*                       config.ini loading
  F3dLocator.*                      f3d.exe lookup and version check
  MainWindow.*, main.cpp            user interface
tests/                              Qt tests, fake F3D, real F3D test
tools/                              make_test_models.py, check_renders.py
bin/package.ps1                     packaging script
docs/QUICK_START.md                 quick start (Russian)
```

## Build and run (PowerShell on Windows)

All commands are for PowerShell. The app has no `.env` and no secrets (see "External services").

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

Result: the folder `D:\Qt\6.8.3\msvc2022_64`.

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

`ctest` should report `100% tests passed, 0 tests failed out of 8`; without `MODELSHOTS_F3D` the two real-F3D tests are listed as skipped, never as passed (see Testing). The build runs `windeployqt` after linking (CMake option `MODELSHOTS_DEPLOY_ON_BUILD`, default ON), so `build\msvc-release\ModelShots.exe` starts from a plain PowerShell window without Qt on PATH. `config.ini` is copied next to `ModelShots.exe` on the first configure only and is never overwritten afterwards; edit it to change render settings.

## How to point the app to f3d.exe

The app looks for `f3d.exe` in this order:

1. the path saved earlier with the button "Указать f3d.exe…";
2. `<app folder>\f3d\bin\f3d.exe`;
3. `<app folder>\f3d.exe`;
4. PATH.

If nothing is found, click "Указать f3d.exe…" and choose `f3d.exe` (for example `D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`). The path is remembered. The tested version is 4.0.1; with another version the app shows a warning.

## User guide: open a model, look at it, save three PNGs

1. Start `ModelShots.exe`.
2. Click "Открыть модель…" and choose an `.stl` or `.obj` file. Alternative: drag a single file into the window. The model name appears in the "Модель" box.
3. Check "Верх модели" (which axis points up) and "Фронт смотрит в" (which axis the front of the model faces). The defaults are usually right (see "Views and axes"). The choice is remembered per file extension.
4. Click "Открыть 3D-просмотр" to inspect the model in a separate F3D window. Rotate it with the mouse; close that window when done.
5. Click "Выбрать папку…" and choose the folder where the PNGs go.
6. Click "Сохранить рендеры". Wait for the status line; "Отменить" stops the export.
7. If files with the same names already exist, a dialog lists them. "Перезаписать" replaces them, "Отмена" cancels the export and leaves them untouched.
8. A result dialog lists every view with a check mark or a cross and the reason. Files are named `<model>_front.png`, `<model>_side.png`, `<model>_angle.png`.

## Views and axes

- **U** ("Верх модели"): the model's up axis. +Z by default for STL, +Y for OBJ.
- **F** ("Фронт смотрит в"): the axis the front of the model faces; only axes perpendicular to U are offered. Defaults: -Y when U is +Z, +Z when U is +Y.
- **R = U x F**: the model's right side as seen by a viewer standing in front of it.

| View | Camera position |
|---|---|
| front | on axis F |
| side | on axis R (view from the right side) |
| angle | at `normalize(normalize(F + R) * cos25 + U * sin25)`: three-quarter from front-right, 25 degrees above |

| Format | U (up) | F (front faces) |
|---|---|---|
| STL | +Z | -Y |
| OBJ | +Y | +Z |

Rendering parameters per view: orthographic camera, background `#F2F2F2`, FXAA; STL gets a neutral material (`#B8BCC2`, metallic 0, roughness 0.6), OBJ keeps its own `.mtl` materials.

## Same scale and margins

All three views use one camera reset (looking along -F) and are rotated with `--camera-azimuth-angle 90` (side) / `45` (angle) and `--camera-elevation-angle 25` (angle). One shared zoom is used: `zoom = frame_fill * E_front / max(E_front, E_side, E_angle)`, where E is the larger side of the projected bounding box. So the scale is identical in all views and the largest view fills `frame_fill` (0.9) of the frame, leaving at least 5 % margin on each side.

Measured with `tools/check_renders.py`: the scale differs by at most 0.14 % between views for STL +Z/-Y, OBJ +Y/+Z and STL +Z/+X.

## Error handling

- Missing or invalid `f3d.exe`, or a different F3D version: a message or a version warning; export is blocked until `f3d.exe` is found.
- F3D crashes or returns an error: the view is marked failed with the reason; other views continue.
- F3D hangs: it is killed after `timeout_sec` (default 120 s) and the view is marked failed.
- F3D writes a broken file: the PNG is validated (signature, decoding, exact size) before saving; invalid output is rejected.
- Existing files: overwritten only after the "Перезаписать" confirmation. A file that appears during the export is reported as a conflict and not overwritten.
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

After a successful build, in the same PowerShell window where the Visual Studio developer shell is enabled (step 4; without it windeployqt cannot find the MSVC runtime and prints "VCINSTALLDIR is not set"), from the project root:

```powershell
# without F3D (the user points the app to f3d.exe)
.\bin\package.ps1

# with F3D bundled as f3d\bin\f3d.exe
.\bin\package.ps1 -F3dDir D:\Tools\F3D\F3D-4.0.1-Windows-x86_64
```

Result: folder `dist\ModelShots\` (exe, `config.ini`, Qt libraries via windeployqt) and `dist\ModelShots-<version>.zip`. An existing ZIP is never overwritten: `-2`, `-3` ... is appended. The version is taken from `project(VERSION ...)` in `CMakeLists.txt`. Optional parameter `-QtDir` (default `D:\Qt\6.8.3\msvc2022_64`).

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

`test_real_f3d` renders three models and keeps the results in `build\msvc-release\real_renders`; `check_real_renders` then runs `tools\check_renders.py` on them (a_stl_zup +Z/-Y, b_obj_yup +Y/+Z, c_stl_frontX +Z/+X) and passes only if all three PASS. To measure a single case by hand: `python tools\check_renders.py MODEL --up=+Z --front=-Y --dir DIR --stem NAME`; test models can be generated with `python tools\make_test_models.py D:\temp\models`.

## Verification status

- Built and tested on Windows 11 (dev machine): ctest 7/7, real F3D renders measured.
- Windows 10 is NOT verified until a real run on Windows 10 (Qt 6.8 officially supports Windows 10 1809+, but this was not run).
- Not automated (manual check left): the real file dialog and mouse rotation in the F3D window.
