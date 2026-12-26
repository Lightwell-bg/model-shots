# Changelog

## 1.1.0 - 2026-12-26

- English interface: menu "Настройки" → "Язык / Language" → "Русский" / "English". The language switches at once, without a restart, and keeps the open model, front view, selected views and results. It is saved; "Сбросить настройки…" keeps it.
- On the first start a new user gets Russian on a Russian Windows and English otherwise; users of earlier versions stay in Russian.
- Built-in help in English; the Russian help describes the language menu.
- Qt's standard buttons and context menus are in Russian in Russian mode.
- Word and PDF user guides updated: the English guide now describes the English interface with its own screenshots; both have a "Program language" section (`tools/make_user_guide.py --pdf` also builds the PDFs).
- Documentation (README, installation guides, quick start, package README) covers the two languages; building needs the Qt `qttools` and `qttranslations` packages.

## 1.0.2 - 2026-12-26

- Illustrated Word user guides in Russian and English (`Model_Shots_User_Guide_RU.docx`, `Model_Shots_User_Guide_EN.docx`), included in the program folder.
- Windows installer `ModelShots-1.0.2-win64.msi` in addition to the portable ZIP: per-user installation without administrator rights, Start menu and desktop shortcuts, Russian wizard, update keeps settings and an edited `config.ini`, no `vc_redist` needed.
- Installation guides and README describe both ways to get the program.

## 1.0.1 - 2026-12-14

- Built-in offline help (menu "Справка" → "Справка", F1): a non-modal window with a table of contents, covering the quick start, front view, views, colours and formats, saving, menu and hotkeys, settings and troubleshooting. It replaces the old "open GitHub" behaviour.
- Developer is now centerAI.eu: shown in "О программе", in the help, in the exe version information, in LICENSE and in the documentation.
- New menu items "Сайт разработчика (centerAI.eu)" and "Проект на GitHub" (open the pages in the browser); "О программе" shows clickable links.
- Installation guides and README tell to download the latest `ModelShots-<version>-win64.zip`.
- Saved settings are kept: the registry path of the settings is unchanged.
- The left and right columns are separated by a draggable divider (minimum widths keep nothing clipped); the divider position and the window geometry are remembered.
- Fixed the left column: cards, drop zone, combo boxes and the "Открыть 3D-просмотр" button were cut off at the right edge by the scroll bar; combo-box arrows are redrawn cleanly.
- Small "?" badges (`HelpBadge`) next to card titles and options show a short hint immediately on hover or click; tooltips have a light, readable style.
- Result thumbnails: the empty tile shows only a dash (the caption stays below it), and the tiles are square and evenly spaced at any window size.

## 1.0.0 - 2026-12-14

First public release.

- Open a 3D model (STL, OBJ, PLY, GLB/GLTF, 3MF, FBX, DAE, USD/USDZ/USDA/USDC, STEP) by file dialog or drag and drop; coloured models keep their own colours, STL gets a neutral grey material.
- Choose the front of the model by axes (up axis and front axis) or by rotating the model in the F3D 3D viewer and pressing Ctrl+Shift+S; optional snapping to the nearest model axes.
- Save up to six 1080x1080 PNG views: front, side, back, top, bottom and three-quarter angle, with an orthographic camera, identical scale in all views and equal margins.
- Safe saving: F3D renders to a temporary file, the PNG is validated, and the target is replaced atomically only after an overwrite confirmation; a failed render never damages an old file.
- Hints for models without colours (single-material OBJ from Fusion) and a one-click button to open a coloured sibling file (USDZ, 3MF, GLB ...).
- Menu bar with recent models, output folder shortcuts, log, settings reset and online help; settings are remembered in the Windows registry.
- Render settings in `config.ini` (resolution, background, STL material, frame fill, anti-aliasing, timeout).
- Windows release package: ZIP with Qt runtime, bundled F3D 4.0.1, `vc_redist.x64.exe`, licence files and a user README; app icon and Windows version information.
- User installation guides in Russian and English (`docs/INSTALL.md`, `docs/INSTALL_EN.md`).
- MIT licence, third-party notices (Qt LGPLv3, F3D BSD-3-Clause), GitHub Actions CI (build and tests).
