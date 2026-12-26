"""English text of the Model Shots user guide (rendered by make_user_guide.py).

Interface labels are quoted exactly as the English interface shows them
(translations/modelshots_en.ts). Only the setup wizard is Russian, so its labels keep
a translation. See user_guide_ru.py for the block format. Keep the block structure
identical to it (the generator checks it).
"""

META = {
    "lang": "en-US",
    "output": "Model_Shots_User_Guide_EN.docx",
    "title": "Model Shots: user guide",
    "subtitle": "User guide",
    "version_line": "Version {version} · centerAI.eu",
    "toc_heading": "Contents",
    "figure": "Figure",
}

IMAGES = {
    "main": (
        "The main window with letter markers",
        "Model Shots main window: the Model, Front view and Views cards on the left, six finished images and "
        "the Saving card on the right, the F3D line at the bottom. Letters A to I mark the parts.",
    ),
    "card1": (
        "Card \"1 Model\" after a file has been opened",
        "Model card: drop area, the \"Open model…\" button, the file name and a colour hint.",
    ),
    "card2": (
        "Card \"2 Front view\"",
        "Front view card: the By axes and As in 3D viewer modes, the Model up and Front faces lists, and the "
        "Open 3D viewer button.",
    ),
    "card4": (
        "Card \"4 Saving\"",
        "Saving card: the output folder, the Choose folder button, the large Save renders button, the "
        "progress bar and the status line.",
    ),
    "result": (
        "The \"Result\" panel with six finished images",
        "Result panel: thumbnails of the Front, Side (right), Back, Top, Bottom and Angle ¾ views.",
    ),
    "menu": (
        "The \"File\" menu",
        "The open File menu: Open model, Recent models, Choose folder for renders, Save renders, Open folder "
        "with renders and Exit.",
    ),
    "views": (
        "Card \"3 Views\" with all six views ticked",
        "Views card: six ticked boxes Front, Side (right), Back, Top, Bottom, Angle ¾, and the line "
        "\"Selected 6 of 6\".",
    ),
    "viewer": (
        "The F3D window with an opened model",
        "A separate F3D window: a coloured demo model, with the model file name in the title bar.",
    ),
    "language": (
        "Choosing the interface language",
        "The open Settings menu with the submenu \"Язык / Language\" offering \"Русский\" and \"English\".",
    ),
    "msi_welcome": (
        "Setup wizard: the first page",
        "The \"Установка Model Shots\" (Model Shots Setup) window with a welcome text and the Back, Next and "
        "Cancel buttons, all in Russian.",
    ),
    "msi_folder": (
        "Setup wizard: choosing the folder (the path in the picture is only an example)",
        "The destination folder page: the installation path field and the Change, Back, Next and Cancel "
        "buttons, all in Russian.",
    ),
    "msi_finish": (
        "Setup wizard: the last page",
        "The last page of the wizard: the ticked box that starts Model Shots and the Finish button, in Russian.",
    ),
}

BLOCKS = [
    # 1
    ("h1", "What the program does and what you need"),
    ("p", "Model Shots turns a 3D model into images for a product page: front, side, back, top, bottom and "
          "three-quarter angle. You open a model file, show the program which side is the front, and get up "
          "to six PNG files (PNG is an ordinary picture format)."),
    ("p", "The images are drawn by a free program called F3D. It is already included, so you do not have to "
          "download it separately. The interface is available in English and Russian; this guide describes "
          "the English one. If your program shows Russian, open the third menu from the left, "
          "\"Настройки\", choose \"Язык / Language\" and click \"English\"."),
    ("p", "You need:"),
    ("bullets", [
        "A computer with Windows 10 or 11 (64-bit).",
        "An internet connection to download the program once (the ZIP archive is about 115 MB).",
        "A 3D model file: STL, OBJ, PLY, GLB, GLTF, 3MF, FBX, DAE, STEP (STP) or USD, USDA, USDC, USDZ.",
    ]),
    ("p", "You can install the program with an ordinary installer (an `.msi` file) or take the ZIP archive "
          "(a packed folder), which only needs unpacking."),

    # 2
    ("h1", "Installing and first start"),
    ("p", "There are two ways to get the program. It is the same program either way, with the same settings "
          "(they are stored in the Windows registry, the settings database of the system)."),
    ("bullets", [
        "The `.msi` installer (recommended for most people): it puts everything in place and creates shortcuts.",
        "The portable ZIP archive: nothing is installed, you unpack a folder and run the program from it.",
    ]),
    ("h2", "First way: the .msi installer"),
    ("steps", [
        "In your browser open [github.com/Lightwell-bg/model-shots/releases/latest]"
        "(https://github.com/Lightwell-bg/model-shots/releases/latest) and scroll down to the \"Assets\" block.",
        "Click the file `ModelShots-{version}-win64.msi` (a newer version will have different numbers). It "
        "is about 75 MB and appears in your \"Downloads\" folder.",
        "Double-click the downloaded file. The setup wizard opens; it is in Russian (the program itself can "
        "be in English). No administrator rights are needed: the program is installed only for your user.",
        ("image", "msi_welcome"),
        "On the first page click \"Далее\" (Next).",
        "The \"Конечная папка\" (Destination folder) page opens. Keep the suggested folder: on your computer "
        "it is `%LOCALAPPDATA%\\Programs\\Model Shots` (a programs folder inside your user profile). To choose "
        "another one, click \"Изменить…\" (Change…). Choose a new, separate folder, not the folder with the "
        "unpacked ZIP version: otherwise uninstalling would remove the program files there, including "
        "`config.ini`. The path `C:\\ModelShots\\` in the picture is only an example. Then click \"Далее\" (Next).",
        ("image", "msi_folder"),
        "On the page that says the wizard is ready to install, click \"Установить\" (Install) and wait until "
        "the installation finishes.",
        "On the last page the box \"Запустить Model Shots\" (Start Model Shots) is already ticked (untick it "
        "if you do not want that). Click \"Готово\" (Finish). "
        "\"Model Shots\" shortcuts appear in the Start menu and on the desktop.",
        ("image", "msi_finish"),
    ]),
    ("p", "With the `.msi` you do not have to install the Microsoft libraries (`vc_redist`): they are already "
          "included. F3D and both guides are in the program folder."),
    ("h2", "If Windows says \"Windows protected your PC\""),
    ("p", "This is the blue SmartScreen window (Windows protection). It appears because the installer and the "
          "program are not digitally signed."),
    ("steps", [
        "Click the \"More info\" link under the message. A new button appears at the bottom.",
        "Click \"Run anyway\". The installation or the program continues.",
    ]),
    ("h2", "Second way: download the ZIP archive"),
    ("steps", [
        "In your browser open [github.com/Lightwell-bg/model-shots/releases/latest]"
        "(https://github.com/Lightwell-bg/model-shots/releases/latest). The page of the latest version opens.",
        "Scroll down to the \"Assets\" block. It is under the version description and lists the files.",
        "Click the file `ModelShots-{version}-win64.zip` (a newer version will have different numbers). Do not "
        "choose \"Source code\". The browser starts downloading and the file appears in the downloads list.",
        "Wait for the download to finish. The file is in your \"Downloads\" folder.",
    ]),
    ("note", "If the browser says the file may be harmful, that is because the program is not digitally "
             "signed. Choose \"Keep\". You can scan the file with your antivirus."),
    ("h2", "Unpack the archive"),
    ("p", "The program cannot be run from inside the archive, so unpack it first."),
    ("note", "Already have an older version? If you changed its `config.ini`, first copy that file somewhere "
             "else, or unpack the new version into a new folder. If you unpack over the old one, Windows asks "
             "about replacing files: \"Replace the files in the destination\" replaces `config.ini` too."),
    ("steps", [
        "Open File Explorer (the yellow folder icon on the taskbar) and click \"Downloads\" on the left.",
        "Right-click `ModelShots-{version}-win64.zip` and choose \"Extract All…\". The \"Extract Compressed "
        "(Zipped) Folders\" window opens.",
        "Click \"Browse…\" and choose a place for the program, for example \"Documents\". Do not choose "
        "\"Program Files\": editing the `config.ini` settings file there would require administrator rights.",
        "Click \"Extract\". A `ModelShots` folder opens with `ModelShots.exe`, `README.txt`, "
        "`vc_redist.x64.exe`, this guide (`Model_Shots_User_Guide_EN.docx` and "
        "`Model_Shots_User_Guide_RU.docx`), the `f3d` folder and other files.",
    ]),
    ("h2", "Start the program"),
    ("steps", [
        "In the `ModelShots` folder double-click `ModelShots.exe` (the blue cube icon).",
        "Wait for the \"Model Shots\" window. On the left are the cards \"1 Model\", \"2 Front view\" and "
        "\"3 Views\"; on the right are the \"Result\" panel and the card \"4 Saving\". On a Russian Windows "
        "a new user sees the program in Russian: see \"Program language\" in the section \"Settings\".",
    ]),
    ("p", "If the blue SmartScreen window appears on start, do the same as described above."),
    ("h2", "If Windows cannot find MSVCP140.dll or VCRUNTIME140.dll"),
    ("p", "This applies to the portable ZIP only. The computer lacks some Microsoft libraries, and you "
          "install them once."),
    ("steps", [
        "In the `ModelShots` folder double-click `vc_redist.x64.exe`.",
        "If Windows asks \"Do you want to allow this app to make changes?\", click \"Yes\".",
        "Tick \"I agree to the license terms and conditions\" and click \"Install\".",
        "Wait for \"Setup Successful\", click \"Close\" and start `ModelShots.exe` again.",
    ]),
    ("h2", "Desktop shortcut for the ZIP version (optional)"),
    ("steps", [
        "Right-click `ModelShots.exe`.",
        "In Windows 11 choose \"Show more options\". In Windows 10 skip this step.",
        "Choose \"Send to\", then \"Desktop (create shortcut)\". A shortcut to the program appears on the desktop.",
    ]),

    # 3
    ("h1", "The program window"),
    ("p", "This is the window after the images have been saved. The letters on the picture were added for "
          "this guide only; the program does not show them."),
    ("image", "main"),
    ("table", [1.6, 4.4, 11.0], [
        ["Mark", "Part of the window", "What it is for"],
        ["A", "Menus \"File\", \"View\", \"Settings\", \"Help\"",
         "The same actions as the buttons, plus a few extra ones."],
        ["B", "Card \"1 Model\"", "Open a model file and see its name, folder, size and a colour hint."],
        ["C", "Card \"2 Front view\"", "Say which way is up and which side is the front."],
        ["D", "Card \"3 Views\"", "Tick the images you need. The picture shows only its top: scroll the "
                                  "left column down."],
        ["E", "\"Result\" panel", "Thumbnails of the finished images. Click one to open the file."],
        ["F", "Card \"4 Saving\"", "Choose a folder and save the images. The progress bar is here."],
        ["G", "\"Log\"", "Detailed progress and error messages. Click to open."],
        ["H", "F3D line at the bottom", "F3D version, path to `f3d.exe` and the button \"Locate f3d.exe…\"."],
        ["I", "Column divider", "Drag it with the mouse to change the column widths. The program remembers them."],
    ]),
    ("p", "Card titles and some options have a small round \"?\" badge next to them. Point at it or click it "
          "to see a short hint."),
    ("note", "The path `D:\\Tools\\F3D\\…` in the picture belongs to the computer where the picture was "
             "taken. On your computer F3D is normally in the `f3d\\bin` folder inside the program folder, and "
             "the program finds it by itself."),

    # 4
    ("h1", "Your first images, step by step"),
    ("h2", "First: open the model"),
    ("steps", [
        "In card \"1 Model\" (top left) click \"Open model…\". A file selection window opens. You can also "
        "drag the model file into the program window.",
        "Select the file and click \"Open\". Under the dashed frame the file name, folder, size and a colour "
        "hint appear.",
        ("image", "card1"),
    ]),
    ("h2", "Second: check the front view"),
    ("steps", [
        "Look at card \"2 Front view\" (below the first one). The selected mode \"By axes\" is usually right.",
        ("image", "card2"),
        "If the model later lies on its side or faces away in the images, change the lists \"Model up\" and "
        "\"Front faces\", or set the front view with the mouse as described in \"Choosing the front of the "
        "model\".",
    ]),
    ("h2", "Third: choose the views"),
    ("steps", [
        "Scroll the left column down to card \"3 Views\".",
        "Keep the ticks on the views you need: \"Front\", \"Side (right)\", \"Back\", \"Top\", \"Bottom\", "
        "\"Angle ¾\" (three-quarter angle). All six are ticked by default, and the line below reads "
        "\"Selected 6 of 6\".",
        ("image", "views"),
    ]),
    ("h2", "Fourth: choose a folder and save"),
    ("steps", [
        "In card \"4 Saving\" (bottom right) click \"Choose folder…\". The window \"Folder for images\" opens.",
        "Select a folder for the images, for example \"Documents\", and confirm. The folder path appears in "
        "the field to the left of the button.",
        "Click the large blue button \"Save renders\". The progress bar fills up, and the \"Cancel\" button "
        "is visible while the program works.",
        ("image", "card4"),
        "If files with these names already exist, the window \"Files already exist\" appears. Click "
        "\"Overwrite\" to replace them or \"Cancel\" to change nothing.",
        "Wait for the window \"Done\" with the list of saved files and close it. The line under the save "
        "button reads \"Done: all images saved.\".",
    ]),
    ("h2", "Fifth: look at the result"),
    ("steps", [
        "Look at the \"Result\" panel at the top right: it shows thumbnails of the finished images.",
        ("image", "result"),
        "Click a thumbnail. The image opens in your picture viewer.",
        "To see the files themselves, open the \"File\" menu and choose \"Open folder with renders\".",
    ]),

    # 5
    ("h1", "Choosing the front of the model"),
    ("p", "The front view decides which side of the model counts as the front. All other views are based "
          "on it. There are two ways to set it."),
    ("h2", "By axes"),
    ("p", "This is the default mode, \"By axes\". The X, Y and Z axes are the directions stored inside the "
          "model file."),
    ("table", [4.5, 12.5], [
        ["Field", "What to choose"],
        ["\"Model up\"", "The axis that points up: `+Y` or `+Z (CAD, Fusion)`. STL, 3MF, PLY and STEP files "
         "usually have +Z up; OBJ, GLB, GLTF, FBX, DAE and USD, USDZ files have +Y up."],
        ["\"Front faces\"", "The axis the front of the model faces. The list offers only axes at a right "
         "angle to the up axis."],
    ]),
    ("bullets", [
        "The model lies on its side: change \"Model up\".",
        "The model faces away: change \"Front faces\".",
        "The program remembers your choice separately for each file type (STL, OBJ and so on).",
    ]),
    ("h2", "As in 3D viewer"),
    ("p", "The mode \"As in 3D viewer\" helps when you do not know the axes of the model or want an unusual "
          "front."),
    ("steps", [
        "Open a model, then in card \"2 Front view\" click \"Open 3D viewer\", or press F5. A separate F3D "
        "window opens with your model.",
        ("image", "viewer"),
        "Turn the model with the mouse so that it looks the way the front should look.",
        "Without closing the F3D window, press Ctrl+Shift+S in it.",
        "Go back to the Model Shots window. A green message starting with \"Front view received:\" should "
        "appear, and the \"As in 3D viewer\" mode switches on by itself.",
    ]),
    ("p", "You can leave the F3D window open: turn the model differently and press Ctrl+Shift+S again. If the "
          "message does not appear, click inside the F3D window to make it active and press the keys again."),
    ("p", "The tick box \"Snap to the nearest axis\", on by default, rounds the view to the nearest axes of "
          "the model, so the images are straight even if you did not turn the model perfectly. Switch it off "
          "if you need exactly the view of the F3D window."),
    ("note", "Opening another model discards the received front view and returns to \"By axes\". If you click "
             "\"Save renders\" in the 3D viewer mode before a front view was received, the program asks you "
             "to turn the model and press Ctrl+Shift+S."),

    # 6
    ("h1", "The six views"),
    ("p", "In the file name, `<model>` stands for the name of your file. For example, `Case.stl` gives "
          "`Case_front.png`."),
    ("table", [3.6, 5.0, 8.4], [
        ["View", "File name", "What the image shows"],
        ["\"Front\"", "`<model>_front.png`", "The side the front of the model faces."],
        ["\"Side (right)\"", "`<model>_side.png`", "The right side of the model as you look at it from the front."],
        ["\"Back\"", "`<model>_back.png`", "The side opposite to the front."],
        ["\"Top\"", "`<model>_top.png`", "Seen from above. The back of the model is at the top of the image."],
        ["\"Bottom\"", "`<model>_bottom.png`", "Seen from below. The front of the model is at the top of the image."],
        ["\"Angle ¾\"", "`<model>_angle.png`", "Three-quarter view: from the front right and slightly from above (about 25 degrees)."],
    ]),
    ("h2", "Same scale and margins"),
    ("p", "There is no perspective distortion: far parts of the model do not become smaller. All selected "
          "views share one scale, so the model has the same size on every image. The largest view fills about "
          "90 % of the picture, leaving at least 5 % margin on each side."),
    ("p", "The scale is calculated from the selected views. If you select only two views, for example, it may "
          "differ slightly from the set of all six. The default image size is 1080×1080 pixels (dots)."),

    # 7
    ("h1", "Colours and file formats"),
    ("p", "Colours come from the model file. The default up and front axes depend on the format."),
    ("table", [4.6, 6.4, 3.0, 3.0], [
        ["Format", "Colours from the file", "Up", "Front"],
        ["STL", "no, neutral grey", "+Z", "-Y"],
        ["PLY", "yes (colours of the model points)", "+Z", "-Y"],
        ["OBJ", "yes, if the `.mtl` file is next to it", "+Y", "+Z"],
        ["GLB, GLTF", "yes", "+Y", "+Z"],
        ["3MF", "yes", "+Z", "-Y"],
        ["FBX, DAE", "yes", "+Y", "+Z"],
        ["STEP, STP", "yes", "+Z", "-Y"],
        ["USD, USDA, USDC, USDZ", "yes", "+Y", "+Z"],
    ]),
    ("h2", "Why a model may be grey"),
    ("bullets", [
        "STL files store no colours at all, so they are drawn in neutral grey.",
        "An OBJ keeps its colours in a separate `.mtl` file. That file, and the texture pictures it refers to, "
        "must be in the same folder as the `.obj`.",
        "An OBJ from Fusion is often grey or single-coloured: Fusion writes only one material into the `.mtl`. "
        "The program shows a yellow warning.",
        "3MF files from slicers (programs that prepare 3D printing) that set colours only through "
        "\"basematerials\" or separately for each triangle may look single-coloured. This is a limitation of F3D.",
    ]),
    ("h2", "How to get a coloured file from Fusion"),
    ("steps", [
        "In Fusion open the \"File\" menu and choose \"Export\".",
        "In the file type list choose USDZ (3MF or GLB also work) and save the file.",
        "Open the saved file in Model Shots with \"Open model…\". Under the frame you should see \"Colours "
        "and materials from the file\".",
    ]),
    ("h2", "The shortcut button for a coloured file"),
    ("p", "If a file with the same name in a coloured format (USDZ, 3MF, GLB, GLTF, USD, USDA, USDC, FBX, DAE "
          "or PLY) lies next to an OBJ, a hint and a button such as \"Open Model.usdz\" appear under the "
          "frame. Click the button to open the coloured file."),

    # 8
    ("h1", "Saving and overwriting files"),
    ("bullets", [
        "Images are saved to the folder chosen with \"Choose folder…\". The program remembers it.",
        "To open that folder in File Explorer use the \"File\" menu, \"Open folder with renders\".",
        "Files are overwritten only after you confirm. Only the selected views are checked: the program lists "
        "the existing files and asks. \"Overwrite\" replaces them, \"Cancel\" leaves everything untouched.",
        "A failure does not damage an old file. The image is first drawn into a temporary file, checked, and "
        "only then replaces the old one. If a view fails, the old image stays as it was.",
        "If one view fails, the others are still saved. The failed view gets a red cross with the reason in the "
        "final window and among the thumbnails.",
        "The \"Cancel\" button is visible only while the program works and stops saving.",
    ]),

    # 9
    ("h1", "Menus and keyboard shortcuts"),
    ("p", "The menu bar is at the very top of the window. A keyboard shortcut lets you press the keys instead "
          "of opening the menu."),
    ("image", "menu"),
    ("table", [3.4, 10.4, 3.2], [
        ["Menu", "Item", "Keys"],
        ["File", "\"Open model…\"", "Ctrl+O"],
        ["File", "\"Recent models\": the last 8 models and \"Clear list\"", ""],
        ["File", "\"Choose folder for renders…\"", ""],
        ["File", "\"Save renders\"", "Ctrl+S"],
        ["File", "\"Open folder with renders\"", ""],
        ["File", "\"Exit\"", "Ctrl+Q"],
        ["View", "\"3D viewer\"", "F5"],
        ["View", "\"Log\": show or hide", "Ctrl+L"],
        ["Settings", "\"Язык / Language\": \"Русский\" or \"English\"", ""],
        ["Settings", "\"Locate F3D…\"", ""],
        ["Settings", "\"Reset settings…\"", ""],
        ["Help", "\"Help\": built-in help in the chosen language, works offline", "F1"],
        ["Help", "\"Developer website (centerAI.eu)\": opens in the browser", ""],
        ["Help", "\"Project on GitHub\": opens in the browser", ""],
        ["Help", "\"About\"", ""],
        ["Help", "\"About Qt\": the library the window is built with", ""],
    ]),
    ("p", "A menu item is greyed out (unavailable) whenever the matching button is, for example while images "
          "are being saved."),

    # 10
    ("h1", "Settings"),
    ("h2", "Program language"),
    ("p", "The program speaks English and Russian. On the first start a new user gets Russian on a Russian "
          "Windows and English on any other. If you used an earlier version, the program stays in Russian "
          "until you switch. The setup wizard is always in Russian."),
    ("steps", [
        "Click the \"Settings\" menu at the top of the window (in Russian it is called \"Настройки\").",
        "Point at \"Язык / Language\" (the first item).",
        "Click \"English\" or \"Русский\". The language changes at once, without a restart; the open model, "
        "the front view, the selected views and the images stay. The program remembers the choice.",
        ("image", "language"),
    ]),
    ("p", "The language cannot be changed while images are being saved."),
    ("h2", "The config.ini file"),
    ("p", "The image parameters are in the text file `config.ini` next to `ModelShots.exe`. You do not have "
          "to change it."),
    ("steps", [
        "Close Model Shots.",
        "Open the program folder in File Explorer and find the file `config.ini` (Windows may show it "
        "simply as \"config\"). After an `.msi` installation paste `%LOCALAPPDATA%\\Programs\\Model Shots` "
        "into the address bar of File Explorer and press Enter; with the ZIP it is the `ModelShots` folder. "
        "If you chose another folder during installation, right-click the \"Model Shots\" desktop shortcut and "
        "choose \"Open file location\".",
        "Right-click it and choose \"Open with\", then \"Notepad\". If a double click opens Notepad directly, "
        "that is fine too.",
        "Change only the value after the \"=\" sign, for example `resolution=2000`.",
        "Press Ctrl+S in Notepad, close it and start `ModelShots.exe` again.",
    ]),
    ("table", [3.8, 2.6, 10.6], [
        ["Key", "Default", "Meaning and allowed values"],
        ["`resolution`", "1080", "Size of the square image in pixels, 256 to 4096."],
        ["`background`", "#F2F2F2", "Background colour as #RRGGBB (a six-character colour code)."],
        ["`stl_color`", "#B8BCC2", "Colour of a model from an STL file."],
        ["`stl_metallic`", "0", "Metallic look of an STL model, 0 to 1."],
        ["`stl_roughness`", "0.6", "Matte look (roughness) of an STL model, 0 to 1."],
        ["`frame_fill`", "0.9", "Share of the picture filled by the largest view, 0.3 to 0.98."],
        ["`anti_aliasing`", "fxaa", "Edge smoothing: none, fxaa, ssaa or taa."],
        ["`timeout_sec`", "120", "Seconds to wait for one view, 5 to 1800."],
    ]),
    ("p", "An invalid value is replaced by the default."),
    ("h2", "What the program remembers by itself"),
    ("p", "The output folder, the path to F3D, the selected views, the axes for each file type, the \"Snap to "
          "the nearest axis\" tick, the interface language, the list of recent models and the column widths. "
          "These are stored in the Windows registry (the settings database of your user), not in the program "
          "folder, so they survive an update."),
    ("h2", "Setting the F3D location"),
    ("p", "Normally you do not need this: F3D is in the `f3d\\bin` folder next to the program and is found "
          "automatically. If not, open the \"Settings\" menu, choose \"Locate F3D…\", or click \"Locate "
          "f3d.exe…\" at the bottom of the window, and select the file `f3d.exe`. The bottom of the window "
          "then shows \"F3D 4.0.1\". Another F3D version produces a warning: the program was tested with 4.0.1."),
    ("h2", "Resetting the settings"),
    ("p", "Menu \"Settings\", item \"Reset settings…\". After you answer \"Yes\" the program forgets everything "
          "it remembered, except the interface language. The `config.ini` file is not changed."),

    # 11
    ("h1", "Updating and uninstalling"),
    ("h2", "Updating an .msi installation"),
    ("steps", [
        "Close Model Shots.",
        "Download the new `.msi` file and run it. The new version replaces the old one; your settings and an "
        "edited `config.ini` are kept. The folder page is not shown during an update: the program stays in its "
        "previous folder.",
    ]),
    ("h2", "Updating the ZIP version"),
    ("steps", [
        "If you changed `config.ini`, first copy that file somewhere else.",
        "Close Model Shots.",
        "Download the new archive as you did the first time (section \"Installing and first start\").",
        "Unpack it into a new folder next to the old one (safer), or over the old one. The settings the program "
        "remembered by itself are kept.",
        "If you changed `config.ini`, copy your values into the new file.",
    ]),
    ("h2", "Removing an .msi installation"),
    ("steps", [
        "Close Model Shots.",
        "Open Windows \"Settings\" and choose \"Apps\".",
        "Open \"Installed apps\" in Windows 11, or \"Apps & features\" in Windows 10.",
        "Find \"Model Shots\", click \"Uninstall\" (in Windows 11 it is in the \"…\" menu on the right) and "
        "confirm.",
    ]),
    ("h2", "Removing the ZIP version"),
    ("steps", [
        "Optional: in the \"Settings\" menu choose \"Reset settings…\" and click \"Yes\". This clears the "
        "stored settings.",
        "Close the program.",
        "Right-click the `ModelShots` folder and choose \"Delete\". The folder disappears; nothing else needs "
        "to be removed.",
    ]),
    ("note", "You can keep the Microsoft libraries installed by `vc_redist.x64.exe`: other programs use them too."),

    # 12
    ("h1", "Troubleshooting"),
    ("table", [6.0, 11.0], [
        ["What you see", "What to do"],
        ["\"F3D not found — locate f3d.exe\" at the bottom",
         "Menu \"Settings\", \"Locate F3D…\": choose `f3d\\bin\\f3d.exe`. No `f3d` folder? `.msi`: run it again "
         "and choose \"Восстановить\" (Repair), or reinstall. ZIP: download again and unpack into a new folder."],
        ["\"Save renders\" is greyed out", "Tick at least one view in card \"3 Views\". The button is also "
         "unavailable while images are being saved."],
        ["\"Choose a folder to save the images to.\"", "Click \"Choose folder…\" in card \"4 Saving\"."],
        ["\"Windows protected your PC\" window", "\"More info\", then \"Run anyway\"."],
        ["MSVCP140.dll or VCRUNTIME140.dll was not found (ZIP version)", "Run `vc_redist.x64.exe` from the program folder "
         "once and click \"Install\"."],
        ["An error when starting straight from the archive", "Unpack first: right-click the ZIP, \"Extract All…\"."],
        ["The model is grey", "STL stores no colours, and an OBJ from Fusion is often single-coloured. Save "
         "the model as USDZ, 3MF or GLB (section \"Colours and file formats\")."],
        ["The model lies on its side or faces away", "Change \"Model up\" and \"Front faces\", or turn the model "
         "in the 3D viewer and press Ctrl+Shift+S."],
        ["\"Cannot read the model\"", "Check that the file is not damaged and opens in another program, and "
         "that an OBJ has its `.mtl` next to it. See \"Log\" (Ctrl+L)."],
        ["Saving takes very long", "Each view is given 120 seconds, then it is marked as failed. For a heavy "
         "model increase `timeout_sec` in `config.ini`. You can stop with \"Cancel\"."],
        ["The program is in the wrong language", "Menu \"Settings\" (\"Настройки\"), \"Язык / Language\"."],
        ["Antivirus deleted or blocked a file", "The program is not signed. Check that the file came from the "
         "official [releases](https://github.com/Lightwell-bg/model-shots/releases) page, download it again and "
         "see what exactly was detected. False alarm: restore only that file. In doubt: do not run it, report it "
         "on the [issues](https://github.com/Lightwell-bg/model-shots/issues) page."],
    ]),
    ("p", "If nothing helps, open \"Log\" (Ctrl+L), copy the text and describe the problem at "
          "[github.com/Lightwell-bg/model-shots/issues](https://github.com/Lightwell-bg/model-shots/issues)."),

    # 13
    ("h1", "Contacts and licence"),
    ("bullets", [
        "Developer: [centerAI.eu](https://centerai.eu).",
        "Source code: [github.com/Lightwell-bg/model-shots](https://github.com/Lightwell-bg/model-shots).",
        "New versions: [github.com/Lightwell-bg/model-shots/releases](https://github.com/Lightwell-bg/model-shots/releases).",
        "Report a problem: [github.com/Lightwell-bg/model-shots/issues](https://github.com/Lightwell-bg/model-shots/issues).",
    ]),
    ("p", "MIT licence. Uses Qt (LGPLv3) and F3D (BSD-3-Clause). Licence texts are in the program folder: "
          "`LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses`."),
    ("p", "© 2026 centerAI.eu"),
]
