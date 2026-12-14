# Session handoff — Model Shots (2026-12-14)

Status: first version done. Final Codex review completed (`codex exec --sandbox read-only`, 8 findings), all 8 fixed and re-verified.
Git: repo `main`, **no commits yet** (waiting for the user's OK).

## Verified (Windows 11 dev machine)
- `ctest --preset msvc-release`: 8/8 passed (test_real_f3d, check_real_renders show Skipped without `MODELSHOTS_F3D`).
- With `MODELSHOTS_F3D=D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`: 8/8 passed; check_renders PASS ×3, scale spread 0.14 %.
- test_mainwindow "no Qt platform plugin" fixed: tests moved to build/msvc-release/tests/bin (see CLAUDE.md Project rules).
- `dist\ModelShots\ModelShots.exe` (package `dist\ModelShots-0.1.0-3.zip`, with F3D, built in dev shell) starts from a plain PowerShell with no QT_* vars and no Qt on PATH: window "Model Shots" on qwindows.

## Not verified
- Windows 10 (no Win10 machine run). Real file dialog and mouse rotation in the F3D window (manual).
- Clean machine without the VC++ runtime: package ships vc_redist.x64.exe (documented).
- Non-Windows branch of renameNoClobber (untested; app is Windows-only).
- Old packages `dist\ModelShots-0.1.0.zip`, `-2.zip` predate the review fixes; `-2` lacks the dev-shell runtime step — use `-3`.

## Next (fresh session, if asked)
1. Commit (after user OK).
2. Manual Win10 run of `dist\ModelShots-0.1.0-3.zip`: install vc_redist → open STL → «Открыть 3D-просмотр» → «Сохранить рендеры» → 3 PNG.
