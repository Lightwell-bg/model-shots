# Быстрый старт Model Shots

Все команды — для PowerShell. Подробности — в [README_RU.md](../README_RU.md).

1. Откройте PowerShell: меню «Пуск», введите `PowerShell`, нажмите «Windows PowerShell». Перейдите в папку проекта:

   ```powershell
   cd D:\1PythonProjects\1_C++\render
   ```

   Что должно появиться: строка приглашения заканчивается на `...\render>`.

2. Создайте и включите виртуальное окружение Python:

   ```powershell
   python -m venv .venv
   .venv\Scripts\Activate.ps1
   ```

   Что должно появиться: в начале строки `(.venv)`. Если PowerShell пишет про запрет запуска скриптов, выполните `Set-ExecutionPolicy -Scope Process Bypass` и повторите вторую команду.

3. Установите зависимости (aqtinstall, он скачивает Qt):

   ```powershell
   pip install aqtinstall
   ```

   Что должно появиться: `Successfully installed aqtinstall ...`.

4. Установите Qt 6.8.3 (скачивание займёт несколько минут):

   ```powershell
   aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O D:\Qt
   ```

   Что должно появиться: папка `D:\Qt\6.8.3\msvc2022_64`. Эта команда ставит и нужные сборке `qttools` (программы `lrelease` и `lupdate` для перевода) и `qttranslations`. Проверьте:

   ```powershell
   Test-Path D:\Qt\6.8.3\msvc2022_64\bin\lrelease.exe, D:\Qt\6.8.3\msvc2022_64\translations\qtbase_ru.qm
   ```

   Что должно появиться: дважды `True`.

5. Скачайте F3D 4.0.1: откройте <https://github.com/f3d-app/f3d/releases/tag/v4.0.1>, внизу в списке «Assets» нажмите `F3D-4.0.1-Windows-x86_64.zip`. Затем распакуйте архив в папку `D:\Tools\F3D` (правая кнопка на файле, «Извлечь всё...»). Проверьте:

   ```powershell
   Test-Path D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe
   ```

   Что должно появиться: `True`. Если `False`, откройте `D:\Tools\F3D` и посмотрите, в какой вложенной папке лежит `bin\f3d.exe` — этот путь понадобится в шаге 11.

6. Включите среду сборки Visual Studio в этом окне PowerShell (нужны установленные «Visual Studio Build Tools 2026» с набором «Разработка классических приложений на C++»):

   ```powershell
   & 'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
   ```

   Что должно появиться: заголовок «Visual Studio 2026 Developer PowerShell». Это нужно делать в каждом новом окне PowerShell.

7. Настройте проект:

   ```powershell
   cmake --preset msvc-release
   ```

   Что должно появиться: `Build files have been written to: .../build/msvc-release`.

8. Соберите приложение:

   ```powershell
   cmake --build --preset msvc-release
   ```

   Что должно появиться: сборка доходит до конца без слов `error`; создан файл `build\msvc-release\ModelShots.exe`.

9. Запустите тесты:

   ```powershell
   ctest --preset msvc-release
   ```

   Что должно появиться: `100% tests passed, 0 tests failed out of 11` (два теста с настоящим F3D покажутся как Skipped, пока не задан `MODELSHOTS_F3D`).

10. Создайте тестовые модели (по желанию, чтобы было что открыть):

    ```powershell
    python tools\make_test_models.py D:\temp\models
    ```

    Что должно появиться: `written to D:\temp\models`; в папке файлы `asym_zup.stl`, `asym_yup.obj` и цветные `asym_colors.ply`, `asym_colors.obj` (+ `asym_colors.mtl`), `asym_colors.gltf`, `asym_colors.3mf`, `asym_colors_transformed.glb` (+ `asym_glb_transformed.obj`), `asym_colors.dae`, `asym_colors.usda`, `asym_colors.usdz`.

11. Запустите приложение:

    ```powershell
    .\build\msvc-release\ModelShots.exe
    ```

    (Сборка сама копирует библиотеки Qt рядом с exe через windeployqt, Qt в PATH не нужен.) Что должно появиться: окно «Model Shots» (на русской Windows по-русски, на любой другой по-английски; сменить язык: меню «Настройки» / «Settings» → «Язык / Language» → «Русский»; дальше в этой инструкции русские названия). Если внизу написано, что `f3d.exe` не найден, нажмите «Указать f3d.exe…» и выберите `D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`.

12. В карточке «1 Модель» нажмите «Открыть модель…» и выберите `D:\temp\models\asym_zup.stl` (или перетащите файл в пунктирную рамку или в любое место окна). Что должно появиться: под рамкой жирным имя файла, ниже серым его папка, размер и подсказка про цвет. Поддерживаются форматы и цвета из файла так: STL — цвета нет, нейтральный серый; PLY — цвета вершин; OBJ — цвета через файл `.mtl` (он должен лежать рядом с `.obj` в той же папке); GLB/GLTF, 3MF, FBX, DAE, USDZ/USD/USDA/USDC, STEP — материалы и цвета из файла. Для STL, 3MF, PLY и STEP «Верх модели» по умолчанию `+Z`, «Фронт» `-Y`; для OBJ, GLB/GLTF, FBX, DAE и USD/USDZ — `+Y` и `+Z`. Нет цветов в OBJ из Fusion: экспорт OBJ в Fusion пишет в `.mtl` один материал, поэтому модель серая (приложение покажет янтарное предупреждение); экспортируйте USDZ (Fusion: File → Export, тип USDZ) или 3MF/GLB. Если рядом с `.obj` лежит файл с тем же именем (например `Model.usdz`), под предупреждением появится строка «Рядом есть Model.usdz — в нём могут быть цвета.» и кнопка «Открыть Model.usdz» — нажмите её, чтобы загрузить цветной файл. Те же действия есть в меню «Файл» (Открыть модель Ctrl+O, Недавние модели, Сохранить рендеры Ctrl+S), «Вид» (3D-просмотр F5, Журнал Ctrl+L), «Настройки» и «Справка» (Быстрый старт F1). Попробуйте открыть `D:\temp\models\asym_colors.gltf` — кадры получатся с синим основанием, красным столбом и зелёной башней.

13. Карточка «2 Ракурс» — выберите, что считать фронтом (два способа):
    - Оставьте «По осям» — для файла STL «Верх модели» `+Z`, «Фронт смотрит в» `-Y` подходят сразу.
    - Или выберите «Как в 3D-просмотре»: нажмите «Открыть 3D-просмотр», в окне F3D поверните модель мышью так, как она должна выглядеть спереди, и нажмите там **Ctrl+Shift+S**. Что должно появиться: в карточке зелёная надпись «Ракурс получен: фронт ..., верх ...». Флажок «Выровнять по ближайшей оси» (включён) делает кадры ровными по осям; выключите его, если нужна точная камера. Если надписи нет, нажмите Ctrl+Shift+S ещё раз, держа окно F3D активным (щёлкните по нему).

14. Карточка «3 Виды» — оставьте отмеченными все шесть видов (Спереди, Сбоку (справа), Сзади, Сверху, Снизу, Под углом ¾) или снимите ненужные. Что должно появиться: надпись «Выбрано 6 из 6» (если снять все галочки, кнопка «Сохранить рендеры» станет неактивной).

15. Карточка «4 Сохранение»: нажмите «Выбрать папку…» и выберите или создайте папку, например `D:\temp\out`. Что должно появиться: путь к папке в поле слева от кнопки.

16. Нажмите «Сохранить рендеры» и дождитесь окончания. Если спросит про существующие файлы, нажмите «Перезаписать». Что должно появиться: окно «Готово» с шестью галочками; справа в блоке «Результат» шесть миниатюр (щелчок по миниатюре открывает PNG); в папке шесть файлов `asym_zup_front.png`, `asym_zup_side.png`, `asym_zup_back.png`, `asym_zup_top.png`, `asym_zup_bottom.png`, `asym_zup_angle.png`. Подробный журнал открывается кнопкой «▸ Журнал» справа внизу.

17. (По желанию) Проверьте рендеры настоящим F3D автоматическим тестом. Для проверки масштаба нужен Pillow:

    ```powershell
    pip install pillow
    $env:MODELSHOTS_F3D='D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe'
    ctest --preset msvc-release -R "test_real_f3d|check_real_renders"
    ```

    Что должно появиться: `100% tests passed, 0 tests failed out of 2` (оба теста пройдены; без `MODELSHOTS_F3D` они показываются как Skipped).

18. (По желанию) Соберите пакет для передачи другому человеку (в том же окне, где выполнен шаг 6):

    ```powershell
    .\bin\package.ps1 -F3dDir D:\Tools\F3D\F3D-4.0.1-Windows-x86_64 -Release
    ```

    Что должно появиться: строка `ZIP: ...\dist\ModelShots-1.1.0-win64.zip`. Если такой файл уже есть, скрипт остановится и не станет его перезаписывать.

    Затем соберите из этого архива установщик `.msi` (при первом запуске нужен интернет: скрипт скачает инструмент WiX):

    ```powershell
    .\bin\make_msi.ps1
    ```

    Что должно появиться: строка `MSI: ...\dist\ModelShots-1.1.0-win64.msi`.

    Только для ZIP-пакета (в `.msi` библиотеки Microsoft уже внутри): на другом компьютере без «Microsoft Visual C++ 2015–2022 Redistributable (x64)» сначала один раз запустите `vc_redist.x64.exe` из папки пакета и нажмите «Установить» («Install»). Если пропустить этот шаг, Windows сообщит об отсутствии `MSVCP140.dll`.

19. (Только если вы меняли тексты программы.) Обновите файл перевода. Русский текст в коде — исходный, английский лежит в `translations\modelshots_en.ts`:

    ```powershell
    D:\Qt\6.8.3\msvc2022_64\bin\lupdate.exe -extensions cpp,h -locations none -source-language ru_RU -target-language en_GB src -ts translations\modelshots_en.ts
    ```

    Что должно появиться: строка `Found ... source text(s) (... new and ... already existing)`. Переведите новые записи (программой `D:\Qt\6.8.3\msvc2022_64\bin\linguist.exe` или текстовым редактором), повторите команду (новых быть не должно: `0 new`), затем повторите шаги 8 и 9.
