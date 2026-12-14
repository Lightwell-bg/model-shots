# Session handoff — Model Shots (2026-12-14)

Status: v0.1.0 + "six views / front from 3D preview / new UI" + "colours from file" (STL, OBJ, OBJ+MTL, PLY, GLTF, GLB, 3MF, DAE tested; FBX, STEP accepted but untested). Each stage got one completed Codex review (`codex exec --sandbox read-only`): review 1 — 8 findings, review 2 — 4 findings + test gaps, review 3 (colours) — 4 P2 findings + test gaps. All fixed and re-verified.
Git: repo `main`, local only (no remote). Commits: c112dc4 (first version), fa678f3 (six views, preview front, UI, colours).

## Verified (Windows 11 dev machine)
- `ctest --preset msvc-release`: 10/10 (test_real_f3d, check_real_renders Skipped without `MODELSHOTS_F3D`); with `MODELSHOTS_F3D=D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`: 10/10.
- Real F3D, 11 cases × up to 6 views: geometry PASS, scale spread ≤ 0.14 %, margins ≥ 5 %, no mirroring; colour cases (PLY, OBJ+MTL, GLTF, 3MF, GLB with node transform, DAE) show red/green/blue parts.
- Real viewer: Ctrl+Shift+S (replayed via `--interaction-test-play`) writes the statefile.
- Package `dist\ModelShots-0.1.0-8.zip` (dev shell, with vc_redist.x64.exe). Earlier zips are outdated.

## Not verified
- Windows 10; a human pressing Ctrl+Shift+S and rotating with the mouse; clicking a thumbnail; clean machine without VC++ runtime; real FBX/STEP files; slicer 3MF files that use only `<basematerials>`.

## Next (if asked)
1. Manual Win10 run of the -8 zip. 2. Push only if the user adds a remote and asks.
