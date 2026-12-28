# Портирование RockFIX под macOS (Universal VST3 / AU / Standalone)

Исходный код всех пяти плагинов (`DrumFIX`, `GuitarFIX`, `MasterFIX`, `OthersFIX`, `VocalFIX`) полностью адаптирован к сборке под **macOS (Apple Silicon `arm64` + Intel `x86_64`, macOS 10.15+)** при сохранении 100% идентичности с версией для Windows.

## Что было портировано

1. **Единый кроссплатформенный слой разделяемой памяти (`Shared/RockFixPlatformSHM.h`):**
   - Под Windows сохранена исходная реализация на базе `CreateFileMappingA("Local\\...")` / `MapViewOfFile`.
   - Под macOS/POSIX реализован перенос всех 38 заголовков межплагинных шин на `shm_open` + `mmap` с безопасной длиной имён `<= 30` байт (ограничение Darwin XNU `PSHMNAMLEN`), ожиданием `ftruncate()` со стороны создателя сегмента и fallback на `mmap`-файл в `TMPDIR` / `/tmp` при ограничениях App Sandbox.
   - Межплагинные атомарные счётчики (`InterPluginOfflineScanner.h`, `InterPluginPhaseHub.h`) переведены с Win32 `Interlocked*` на общие атомарные примитивы (`rockfixAtomic*`, под POSIX используются `__atomic_*` с барьером `__ATOMIC_SEQ_CST`).
   - В `InterPluginOfflineScanner.h` для macOS добавлен поиск папок проектов DAW (`~/Music/Logic`, `~/Documents/REAPER Media`, `~/Documents/Steinberg`, `~/Documents/Studio One/Songs`, `~/Music`).
2. **Встроенные 3D-иконки без привязки к дискам Windows (`F:\` / `D:\`):**
   - В `DrumFIX`, `OthersFIX` и `VocalFIX` (`FirstBootScreen.cpp`, `ModuleTabBar.cpp`) добавлен прямой fallback на встроенные C++-массивы PNG-иконок (`DrumIconImages`, `OthersIconImages`, `getVocalIconForMode`), как в `GuitarFIX`.
3. **Кроссплатформенная типографика (`DesignSystem.h`, `UI/*`, `GlobalLearnButton.h`, `TabButtonLookAndFeel.h`):**
   - На macOS (`JUCE_MAC`) используется системный `"Helvetica Neue"`, на Windows остаётся `"Segoe UI"`.
4. **Кроссплатформенная конфигурация CMake (`*/CMakeLists.txt`):**
   - Добавлены `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"`, `CMAKE_OSX_DEPLOYMENT_TARGET="10.15"`, форматы `VST3 AU Standalone` на macOS (`VST3 Standalone` на Windows), `BUNDLE_ID`, гибкий поиск JUCE 8.0.4 (с авто-скачиванием через `FetchContent`, если JUCE не задан локально) и исправление флагов Clang/AppleClang (убраны несовместимые с AppleClang `-fexec-charset=utf-8` / `-finput-charset=utf-8`).

## Как собрать готовые бинарники под macOS

### Вариант 1: Автоматически в облаке (без Mac) через GitHub Actions
1. Загрузите каталог `F:\RockFIX` в приватный или публичный репозиторий на GitHub (включая скрытую папку `.github/workflows/build-macos.yml`).
2. Во вкладке **Actions** запустите workflow **Build RockFIX for macOS**.
3. Скачайте готовый архив `RockFIX-macOS-Universal` (`RockFIX_macOS_Universal.dmg` и `RockFIX_macOS_Universal.zip`).

### Вариант 2: На любом Mac с Xcode Command Line Tools и CMake
```bash
chmod +x build_macos.sh
./build_macos.sh
```
Готовые `.vst3`, `.component` (AU), `.app`, скрипт установки `Install_RockFIX_macOS.command`, `.zip` и `.dmg` появятся в папке `Releases_macOS/`.
