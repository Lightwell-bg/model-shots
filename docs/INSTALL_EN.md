# Model Shots: installation and first run (Windows)

Russian version: [INSTALL.md](INSTALL.md)

Developed by [centerAI.eu](https://centerai.eu). The program also has built-in help (in Russian): menu "Справка" → "Справка" (F1).

Model Shots turns a 3D model into product-page images: front, side, back, top, bottom and three-quarter angle. Nothing has to be installed: the program comes in an ordinary ZIP archive, you just unpack it and run `ModelShots.exe`. Windows 10 or 11 (64-bit) is required. The program interface is in Russian; button names are given below in quotes exactly as they appear on screen, with a translation.

![Model Shots main window](images/main.png)

## 1. Download

1. Open this page in your browser: <https://github.com/Lightwell-bg/model-shots/releases/latest>
2. Scroll down to the "Assets" block, under the version description.
3. Click the file `ModelShots-<version>-win64.zip` (the latest one, for example `ModelShots-1.0.1-win64.zip`; not "Source code"). What should happen: the browser starts downloading and this file appears in the downloads list (about 115 MB, because everything needed, including the F3D viewer, is inside).
4. Wait for the download to finish. The file lands in your "Downloads" folder.

If the browser says the file may be harmful, that is because the program is not digitally signed: choose "Keep". You can scan the file with your antivirus.

## 2. Unpack the archive

The program cannot run from inside the archive: unpack it first.

1. Open the "Downloads" folder (File Explorer, "Downloads" in the left list).
2. Right-click the downloaded `ModelShots-…-win64.zip` and choose "Extract All…".
3. In the "Extract Compressed (Zipped) Folders" window click "Browse…", pick a place for the program, for example "Documents", or create a folder `C:\Programs\ModelShots`. Do not choose "Program Files": the program would not be allowed to save its settings there.
4. Click "Extract". What should appear: a `ModelShots` folder opens, containing `ModelShots.exe`, `README.txt`, `vc_redist.x64.exe`, the `f3d` folder and more.

If Windows asks about replacing files, you are unpacking over an older version. Click "Replace the files in the destination".

## 3. Start the program

1. In the `ModelShots` folder double-click `ModelShots.exe` (the blue cube icon).
2. What should appear: a "Model Shots" window with four cards on the left ("1 Модель" = Model, "2 Ракурс" = Angle, "3 Виды" = Views, "4 Сохранение" = Saving) and an empty right part.

### If Windows says "Windows protected your PC"

The program is not digitally signed, so SmartScreen (Windows protection) shows a blue window on the first start. This is not a virus.

1. In the blue window click the "More info" link under the message text.
2. A "Run anyway" button appears at the bottom. Click it.
3. What should appear: the "Model Shots" window. The blue window normally does not appear again.

### If Windows says MSVCP140.dll (or VCRUNTIME140.dll) is missing

A clean computer lacks Microsoft libraries. Install them once:

1. In the same `ModelShots` folder double-click `vc_redist.x64.exe`.
2. If Windows asks "Do you want to allow this app to make changes?", click "Yes".
3. Tick "I agree to the license terms and conditions" and click "Install".
4. What should appear: "Setup Successful". Click "Close" and start `ModelShots.exe` again.

### Desktop shortcut (optional)

1. Right-click `ModelShots.exe`.
2. In Windows 11 choose "Show more options", then "Send to" and "Desktop (create shortcut)". In Windows 10 choose "Send to" and "Desktop (create shortcut)" right away.
3. What should appear: an "ModelShots.exe - Shortcut" icon on the desktop.

## 4. First images

1. Drag a model file (`.stl`, `.obj`, `.ply`, `.glb`, `.gltf`, `.3mf`, `.usdz`, `.fbx`, `.dae`, `.step`) into the program window. Or in card "1 Модель" click "Открыть модель…" (Open model…) and pick the file. What should appear: under the frame, the file name, folder, size and a colour hint.
2. Card "2 Ракурс" (Angle): check which side is the front. The default "По осям" (By axes) setting is usually right. If the model lies on its side or faces away, change "Верх модели" (Model up) and "Фронт смотрит в" (Front faces). Or click "Открыть 3D-просмотр" (Open 3D viewer), turn the model with the mouse in the F3D window that opens so that it looks the way the front should, and press Ctrl+Shift+S in that window. A green "Ракурс получен" (Angle received) message appears in the program.
3. Card "3 Виды" (Views): keep the checkmarks on the views you need (all six by default).
4. Card "4 Сохранение" (Saving): click "Выбрать папку…" (Choose folder…) and pick a folder for the images, for example "Documents". Then click "Сохранить рендеры" (Save renders).
5. What should appear: a progress bar, then six thumbnails on the right, and in the folder the files `<model name>_front.png`, `_side.png`, `_back.png`, `_top.png`, `_bottom.png`, `_angle.png` of 1080x1080 pixels. Click a thumbnail to open the image.
6. If files with these names already exist, the program shows a list and asks. "Перезаписать" (Overwrite) replaces them, "Отмена" (Cancel) leaves everything untouched.

### Model colours

Colours come from the model file. STL stores no colours, so it is grey. An OBJ from Fusion is often grey (it has a single material). For a coloured result export the model from Fusion as USDZ, 3MF or GLB ("File" → "Export", choose USDZ in the file type list). If a file with the same name in such a format lies next to the OBJ, the program shows a button "Открыть …usdz" under the frame: click it to open the coloured file.

## 5. Menu

![File menu](images/menu.png)

- "Файл" (File): "Открыть модель…" (Ctrl+O), "Недавние модели" (recent models), "Выбрать папку для рендеров…", "Сохранить рендеры" (Ctrl+S), "Открыть папку с рендерами", "Выход" (Exit).
- "Вид" (View): "3D-просмотр" (3D viewer, F5), "Журнал" (Log, Ctrl+L) shows detailed progress.
- "Настройки" (Settings): "Указать F3D…" (Set F3D…), "Сбросить настройки…" (Reset settings…).
- "Справка" (Help): "Справка" (F1) opens the built-in help inside the program (works offline, in Russian), "Сайт разработчика (centerAI.eu)" (developer website) and "Проект на GitHub" (project on GitHub) open pages in the browser, "О программе" (About), "О Qt".

## 6. Updating

1. Download the new version the same way as in step 1.
2. Unpack it into a new folder next to the old one, or over the old one (step 2). The program settings (output folder, recent models) are stored in the Windows registry, not in the program folder, so they are kept.
3. If you edited `config.ini` next to the program, copy your values into the new one.

## 7. Uninstalling

1. Optional: in the program choose "Настройки" → "Сбросить настройки…" and click "Да" (Yes) to clear the stored settings.
2. Close the program and delete the `ModelShots` folder (right-click → "Delete").
3. What should happen: the folder disappears. Nothing else needs removing (you can keep `vc_redist`, other programs use it).

## 8. Troubleshooting

| What you see | What to do |
|---|---|
| "F3D не найден" (F3D not found) at the bottom of the window, "Сохранить рендеры" is greyed out | Menu "Настройки" → "Указать F3D…", choose `f3d\bin\f3d.exe` inside the program folder, for example `C:\Programs\ModelShots\f3d\bin\f3d.exe`. If there is no `f3d` folder you downloaded the wrong archive or did not unpack everything: download the latest `ModelShots-…-win64.zip` again |
| The program does not start, "MSVCP140.dll was not found" | Run `vc_redist.x64.exe` (see step 3) |
| Blue "Windows protected your PC" window | "More info" → "Run anyway" (see step 3) |
| The model is grey | STL stores no colours. Export USDZ, 3MF or GLB for colour (see "Model colours") |
| The model lies on its side or faces away | Card "2 Ракурс": change "Верх модели" and "Фронт смотрит в", or turn the model in "Открыть 3D-просмотр" and press Ctrl+Shift+S |
| Antivirus deleted or blocked a file | The program is unsigned, so antivirus software is sometimes suspicious. Add the `ModelShots` folder to the antivirus exclusions and unpack the archive again. The source code is open: <https://github.com/Lightwell-bg/model-shots> |
| Error on start from the archive, files missing | Unpack the archive first (step 2) |
| Anything else | Menu "Вид" → "Журнал" shows details. Describe the problem at <https://github.com/Lightwell-bg/model-shots/issues> and attach the log text |
