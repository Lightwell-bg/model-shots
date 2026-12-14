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

   Что должно появиться: папка `D:\Qt\6.8.3\msvc2022_64`.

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

   Что должно появиться: `100% tests passed, 0 tests failed out of 8` (два теста с настоящим F3D покажутся как Skipped, пока не задан `MODELSHOTS_F3D`).

10. Создайте тестовые модели (по желанию, чтобы было что открыть):

    ```powershell
    python tools\make_test_models.py D:\temp\models
    ```

    Что должно появиться: `written to D:\temp\models`; в папке файлы `asym_zup.stl` и `asym_yup.obj`.

11. Запустите приложение:

    ```powershell
    .\build\msvc-release\ModelShots.exe
    ```

    (Сборка сама копирует библиотеки Qt рядом с exe через windeployqt, Qt в PATH не нужен.) Что должно появиться: окно «Model Shots». Если внизу написано, что `f3d.exe` не найден, нажмите «Указать f3d.exe…» и выберите `D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe`.

12. Нажмите «Открыть модель…» и выберите `D:\temp\models\asym_zup.stl` (или перетащите файл в окно). Что должно появиться: имя файла в блоке «Модель».

13. Нажмите «Выбрать папку…» и выберите или создайте папку, например `D:\temp\out`. Что должно появиться: путь к папке в блоке «Папка для кадров».

14. Нажмите «Сохранить рендеры» и дождитесь окончания. Если спросит про существующие файлы, нажмите «Перезаписать». Что должно появиться: окно «Готово» с тремя галочками, в папке три файла `asym_zup_front.png`, `asym_zup_side.png`, `asym_zup_angle.png`.

15. (По желанию) Проверьте рендеры настоящим F3D автоматическим тестом. Для проверки масштаба нужен Pillow:

    ```powershell
    pip install pillow
    $env:MODELSHOTS_F3D='D:\Tools\F3D\F3D-4.0.1-Windows-x86_64\bin\f3d.exe'
    ctest --preset msvc-release -R "test_real_f3d|check_real_renders"
    ```

    Что должно появиться: `100% tests passed, 0 tests failed out of 2` (оба теста пройдены; без `MODELSHOTS_F3D` они показываются как Skipped).

16. (По желанию) Соберите пакет для передачи другому человеку (в том же окне, где выполнен шаг 6):

    ```powershell
    .\bin\package.ps1 -F3dDir D:\Tools\F3D\F3D-4.0.1-Windows-x86_64
    ```

    Что должно появиться: строка `ZIP: ...\dist\ModelShots-0.1.0.zip` (если файл уже есть, будет `-2`, `-3`).

    На другом компьютере без «Microsoft Visual C++ 2015–2022 Redistributable (x64)» сначала один раз запустите `vc_redist.x64.exe` из папки пакета и нажмите «Установить» («Install»). Если пропустить этот шаг, Windows сообщит об отсутствии `MSVCP140.dll`.
