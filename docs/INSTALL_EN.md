# Model Shots: installation and first run (Windows)

Russian version: [INSTALL.md](INSTALL.md)

Developed by [centerAI.eu](https://centerai.eu). The program also has built-in help: menu "Help" → "Help" (F1).

Model Shots turns a 3D model into product-page images: front, side, back, top, bottom and three-quarter angle. Windows 10 or 11 (64-bit) is required. The program is available in English and Russian; button names below are those of the English interface. If your program shows Russian, open the menu "Настройки" (third from the left) → "Язык / Language" → "English". On a Russian Windows a new user starts in Russian, and users of earlier versions stay in Russian until they switch. The setup wizard is always in Russian.

A detailed illustrated Word guide: [Model_Shots_User_Guide_EN.docx](Model_Shots_User_Guide_EN.docx) (it is also in the program folder).

![Model Shots main window](images/en/main.png)

## Two ways to get the program

It is the same program with the same settings either way (settings are stored in the Windows registry).

- **The `.msi` installer (recommended for most people).** See the next section.
- **The portable ZIP archive.** Nothing is installed: unpack and run. Steps 1 to 3 below.

## The .msi installer

1. Open <https://github.com/Lightwell-bg/model-shots/releases/latest> in your browser and scroll down to the "Assets" block.
2. Click the file `ModelShots-1.1.0-win64.msi` (a newer version will have different numbers). It is about 75 MB and appears in your "Downloads" folder.
3. Double-click the downloaded file. The setup wizard opens; it is in Russian. No administrator rights are needed: the program is installed only for your user.
4. If the blue "Windows protected your PC" window appears (the program is not digitally signed), click "More info", then "Run anyway".
5. Click "Далее" (Next) to go through the pages. You can keep the suggested folder, `%LOCALAPPDATA%\Programs\Model Shots`. If you choose another one, take a new, separate folder, not the folder with the unpacked ZIP version: otherwise uninstalling would remove the program files there, including `config.ini`.
6. On the page that says the wizard is ready to install, click "Установить" (Install) and wait until it finishes.
7. On the last page the box that starts the program is already ticked (untick it if you do not want that). Click "Готово" (Finish). What should appear: "Model Shots" shortcuts in the Start menu and on the desktop.

You do not need `vc_redist`: the Microsoft libraries are included. F3D and both Word guides are in the program folder. If you chose another folder and want to find it (for example to edit `config.ini`), right-click the "Model Shots" desktop shortcut and choose "Open file location".

## 1. Download the ZIP archive

1. Open this page in your browser: <https://github.com/Lightwell-bg/model-shots/releases/latest>
2. Scroll down to the "Assets" block, under the version description.
3. Click the file `ModelShots-<version>-win64.zip` (the latest one, for example `ModelShots-1.1.0-win64.zip`; not "Source code"). What should happen: the browser starts downloading and this file appears in the downloads list (about 115 MB, because everything needed, including the F3D viewer, is inside).
4. Wait for the download to finish. The file lands in your "Downloads" folder.

If the browser says the file may be harmful, that is because the program is not digitally signed: choose "Keep". You can scan the file with your antivirus.

## 2. Unpack the archive

The program cannot run from inside the archive: unpack it first.

Already have an older version? If you changed its `config.ini`, first copy that file somewhere else, or unpack the new version into a new folder. If you unpack over the old one, Windows asks about replacing files: "Replace the files in the destination" replaces `config.ini` too.

1. Open the "Downloads" folder (File Explorer, "Downloads" in the left list).
2. Right-click the downloaded `ModelShots-…-win64.zip` and choose "Extract All…".
3. In the "Extract Compressed (Zipped) Folders" window click "Browse…", pick a place for the program, for example "Documents", or create a folder `C:\Programs\ModelShots`. Do not choose "Program Files": editing the `config.ini` settings file there would require administrator rights.
4. Click "Extract". What should appear: a `ModelShots` folder opens, containing `ModelShots.exe`, `README.txt`, `vc_redist.x64.exe`, the guides `Model_Shots_User_Guide_EN.docx` and `Model_Shots_User_Guide_RU.docx`, the `f3d` folder and more.

## 3. Start the program

1. In the `ModelShots` folder double-click `ModelShots.exe` (the blue cube icon).
2. What should appear: a "Model Shots" window with the cards "1 Model", "2 Front view" and "3 Views" on the left, and on the right an empty "Result" block with the card "4 Saving" below it.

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

1. Drag a model file (`.stl`, `.obj`, `.ply`, `.glb`, `.gltf`, `.3mf`, `.usdz`, `.fbx`, `.dae`, `.step`) into the program window. Or in card "1 Model" click "Open model…" and pick the file. What should appear: under the frame, the file name, folder, size and a colour hint.
2. Card "2 Front view": check which side is the front. The default "By axes" setting is usually right. If the model lies on its side or faces away, change "Model up" and "Front faces". Or click "Open 3D viewer", turn the model with the mouse in the F3D window that opens so that it looks the way the front should, and press Ctrl+Shift+S in that window. A green message starting with "Front view received:" appears in the program.
3. Card "3 Views": keep the checkmarks on the views you need (all six by default).
4. Card "4 Saving": click "Choose folder…" and pick a folder for the images, for example "Documents". Then click "Save renders".
5. What should appear: a progress bar, then six thumbnails on the right, and in the folder the files `<model name>_front.png`, `_side.png`, `_back.png`, `_top.png`, `_bottom.png`, `_angle.png` of 1080x1080 pixels. Click a thumbnail to open the image.
6. If files with these names already exist, the program shows a list and asks. "Overwrite" replaces them, "Cancel" leaves everything untouched.

### Model colours

Colours come from the model file. STL stores no colours, so it is grey. An OBJ from Fusion is often grey (it has a single material). For a coloured result export the model from Fusion as USDZ, 3MF or GLB ("File" → "Export", choose USDZ in the file type list). If a file with the same name in such a format lies next to the OBJ, the program shows a button "Open …usdz" under the frame: click it to open the coloured file.

## 5. Menu

![File menu](images/en/menu.png)

- "File": "Open model…" (Ctrl+O), "Recent models", "Choose folder for renders…", "Save renders" (Ctrl+S), "Open folder with renders", "Exit".
- "View": "3D viewer" (F5), "Log" (Ctrl+L) shows detailed progress.
- "Settings": "Язык / Language" ("Русский" or "English"; the language changes at once and is remembered), "Locate F3D…", "Reset settings…" (the language is kept).
- "Help": "Help" (F1) opens the built-in help inside the program (works offline, in the chosen language), "Developer website (centerAI.eu)" and "Project on GitHub" open pages in the browser, "About", "About Qt".

## 6. Updating

**`.msi` installation:** run the newer `.msi`. It replaces the old version; your settings and an edited `config.ini` are kept. The folder page is not shown during an update: the program stays in its previous folder.

**ZIP version:**

1. If you edited `config.ini` next to the program, first copy that file somewhere else.
2. Download the new version the same way as in step 1.
3. Unpack it into a new folder next to the old one (safer), or over the old one (step 2). The program settings (output folder, recent models) are stored in the Windows registry, not in the program folder, so they are kept.
4. If you edited `config.ini`, copy your values into the new file.

## 7. Uninstalling

**`.msi` installation:** Windows "Settings" → "Apps" → "Installed apps" (Windows 11) or "Apps & features" (Windows 10) → "Model Shots" → "Uninstall".

**ZIP version:**

1. Optional: in the program choose "Settings" → "Reset settings…" and click "Yes" to clear the stored settings.
2. Close the program and delete the `ModelShots` folder (right-click → "Delete").
3. What should happen: the folder disappears. Nothing else needs removing (you can keep `vc_redist`, other programs use it).

## 8. Troubleshooting

| What you see | What to do |
|---|---|
| "F3D not found — locate f3d.exe" at the bottom of the window; after you click "Save renders" no images are saved and "f3d.exe not found — set it with the “Locate f3d.exe…” button." appears | Menu "Settings" → "Locate F3D…", choose `f3d\bin\f3d.exe` inside the program folder, for example `C:\Programs\ModelShots\f3d\bin\f3d.exe`. If there is no `f3d` folder: after an `.msi` installation, run the `.msi` again and choose "Восстановить" (Repair), or uninstall the program and install it again. ZIP version: download the archive again and unpack all of it into a new folder |
| The program does not start, "MSVCP140.dll was not found" (ZIP version only) | Run `vc_redist.x64.exe` (see step 3) |
| Blue "Windows protected your PC" window | "More info" → "Run anyway" (see step 3) |
| The model is grey | STL stores no colours. Export USDZ, 3MF or GLB for colour (see "Model colours") |
| The model lies on its side or faces away | Card "2 Front view": change "Model up" and "Front faces", or turn the model in "Open 3D viewer" and press Ctrl+Shift+S |
| Antivirus deleted or blocked a file | The program is unsigned, so antivirus software is sometimes suspicious. Make sure the file came from the [official release page](https://github.com/Lightwell-bg/model-shots/releases), download it again and look at what exactly was detected. If it is a false alarm, restore only that file. If in doubt, do not run it and report it at <https://github.com/Lightwell-bg/model-shots/issues> |
| Error on start from the archive, files missing | Unpack the archive first (step 2) |
| Anything else | Menu "View" → "Log" shows details. Describe the problem at <https://github.com/Lightwell-bg/model-shots/issues> and attach the log text |
