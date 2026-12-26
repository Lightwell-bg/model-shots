# Session handoff — Model Shots (2026-12-14)

Status: v1.0.0 — six views, front from 3D preview, colours from file (STL, OBJ, OBJ+MTL, PLY, GLTF, GLB, 3MF, DAE, USD/USDZ tested; FBX, STEP accepted but untested), OBJ hints (single material, coloured sibling file), standard menu, MIT licence, release packaging, CI workflow. Every significant stage got one completed Codex review (`codex exec --sandbox read-only`).
Git: repo `main`; public GitHub repo Lightwell-bg/model-shots (see Project rules for the publishing decision).

## Verified (Windows 11 dev machine)
- `ctest --preset msvc-release`: 10/10 (test_real_f3d, check_real_renders Skipped without `MODELSHOTS_F3D`); with `MODELSHOTS_F3D=D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`: 10/10.
- Real F3D, 13 cases × up to 6 views: geometry PASS, scale spread ≤ 0.14 %, margins ≥ 5 %, no mirroring; colour cases show red/green/blue parts.
- A real Fusion USDZ model renders in colour; the same model's Fusion OBJ has one grey material (the app shows an amber hint and a button for the coloured sibling file).
- Release package `dist\ModelShots-1.0.0-win64.zip` (≈115 MB, F3D, licences, README.txt, vc_redist.x64.exe). `bin\package.ps1` bundles F3D by default and refuses while the app from dist runs.

## Not verified
- Windows 10; a human pressing Ctrl+Shift+S and rotating with the mouse; clicking a thumbnail; clean machine without VC++ runtime; real FBX/STEP files; slicer 3MF files that use only `<basematerials>`; the ZIP-failure cleanup path in package.ps1 (code-reviewed only).

## Release v1.0.2 (published 2026-12-26 with the user's OK; ZIP and MSI attached)
- 1.0.2: Word user guides RU/EN (`tools/make_user_guide.py`), bundled into the ZIP; per-user MSI (`installer/`, `bin/make_msi.ps1`, WiX 3.14.1). Files: dist\ModelShots-1.0.2-win64.zip and .msi.
- Checked on Windows 11: ctest 10/10 with real F3D; final MSI installed, files equal to the ZIP by hash, started, uninstalled cleanly; upgrade/repair/downgrade tested on 1.0.1/1.0.9 test builds. One Codex review, findings resolved; choosing a portable ZIP folder as the MSI target is only warned about in the docs.

## Release v1.0.1 (published 2026-12-15)
- 1.0.1: built-in offline help (F1), developer centerAI.eu, AUTORCC fix (icon), QSplitter columns, scrollbar overlap fix, instant "?" HelpBadges. ZIP: dist\ModelShots-1.0.1-win64.zip.

## Published
- https://github.com/Lightwell-bg/model-shots (public, MIT); release v1.0.0 with ModelShots-1.0.0-win64.zip; CI run on d3d1cb1: success (warning: Node 20 actions deprecated → bump actions/checkout and msvc-dev-cmd later).
- D:\ModelShotsDemo (screenshot demo files) left on disk — Jev asked for human review; the user can delete it.

## Next (if asked)
1. Manual Win10 run of the release zip. 2. Code signing (the exe is unsigned → SmartScreen warning).
