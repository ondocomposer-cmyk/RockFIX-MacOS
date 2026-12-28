# Реестр целевых файлов, компонентов и словарь интерпретации DrumFIX

Этот документ связывает слова и предложения пользователя («человеческий язык») с точными файлами проекта, классами и методами C++. При любых дальнейших запросах агент сразу определяет целевой файл и метод без сканирования репозитория.

---

## 1. Таблица интерпретации понятий пользователя (Словарь маппинга)

| Что говорит пользователь | Целевой компонент | Исходный файл (`Source/`) | Целевой метод / секция |
|---|---|---|---|
| **Шапка, логотип, бренд** | `HeaderComponent` | `UI/HeaderComponent.cpp` & `.h` | `paint()` (отрисовка), `resized()` (позиция) |
| **Кнопка-ссылка логотипа** | `ClickableLogo` | `UI/HeaderComponent.h` | `mouseUp()`, `onClick` |
| **Селектор модуля (бочка/малый/...)** | `moduleCombo` | `UI/HeaderComponent.cpp` | `resized()`, `setLanguage()` |
| **Селектор пресета** | `presetCombo` | `UI/HeaderComponent.cpp` | `resized()`, `setPresetList()` |
| **Кнопка SAVE / Сохранить** | `saveBtn` | `UI/HeaderComponent.cpp` | `resized()`, `setLanguage()` |
| **Кнопки RUS / ENG, язык** | `langRusBtn`, `langEngBtn` | `UI/HeaderComponent.cpp`<br>`PluginEditor.cpp` | `setLanguage()`, `updateLanguage()` |
| **Кнопка BYPASS** | `bypassBtn` | `UI/HeaderComponent.cpp` | `resized()`, `setBypassState()` |
| **Кнопка масштаба / адаптивности (100%)** | `scaleBtn` | `UI/HeaderComponent.cpp`<br>`PluginEditor.cpp` | `scaleBtn.onClick`, `onScaleChanged` |
| **Название модуля под шапкой (KICK...)** | `ModuleTabBar` | `UI/ModuleTabBar.cpp` | `paint()` (шрифт, цвет), `setInstrument()` |
| **Иконка барабана рядом с названием** | `ModuleTabBar` | `UI/ModuleTabBar.cpp` | `paint()` (`drawImage`, бейдж) |
| **Вкладки GATE, LIMIT, EQ, SAT, COMP** | `ModuleTabBar` | `UI/ModuleTabBar.cpp` | `resized()` (центрирование), `paintTabButton()` |
| **Переключатель томов (Малый/Средний...)** | `ModuleTabBar` | `UI/ModuleTabBar.cpp` | `updateTomToggles()`, `setLanguage()` |
| **Экран первого запуска / 7 плиток** | `FirstBootScreen` | `UI/FirstBootScreen.cpp` & `.h` | `paint()` (фон, заголовки), `resized()` |
| **Плитка барабана на первом экране** | `InstrumentTile` | `UI/FirstBootScreen.cpp` | `paint()` (свечение, иконка, кнопка) |
| **Экран графика / волна / анализатор** | `VisualizerComponent` | `UI/VisualizerComponent.cpp` | `paint()`, `paintEqualizer()`, `paintWaveform()` |
| **Сетка частот EQ (25..11k) и dB** | `VisualizerComponent` | `UI/VisualizerComponent.cpp` | `paintEqualizer()` |
| **Узлы/точки эквалайзера (кружки)** | `VisualizerComponent` | `UI/VisualizerComponent.cpp` | `paintEqualizer()`, `mouseDown()`, `mouseDrag()` |
| **Полоса-баннер ("Эквализация бочки")** | `BannerComponent` | `UI/BannerComponent.h` | `paint()` (неоновая линия, заголовок) |
| **Отступ от баннера до фейдеров** | `KickView` ... `DrumBusView` | `UI/*View.cpp` | `resized()`: переменная `cardsY` |
| **Карточка фейдера (Тело, Муть и др.)** | `FaderCardComponent` | `UI/FaderCardComponent.cpp` | `paint()` (карточка, цветная плашка, заголовок) |
| **Металлический ползунок фейдера** | `FaderLookAndFeel` | `UI/DesignSystem.h` | `drawLinearSlider()` |
| **Цифровое значение внизу фейдера** | `FaderCardComponent` | `UI/FaderCardComponent.cpp` | `paint()`: блок `valBox` |
| **Блок OUTPUT / ВЫХОД справа** | `OutputCardComponent` | `UI/OutputCardComponent.cpp` | `paint()` (шкалы +12, INR, метры), `resized()` |
| **Лимитер (выбор WAV, Step 1, Step 2)** | `LimitCardComponent` | `UI/LimitCardComponent.cpp` | `paint()`, `resized()`, `setStep1Texts()` |
| **Инфо-карточка (описание Tape, Punch)** | `InfoCardComponent` | `UI/InfoCardComponent.h` | `paint()`, `addEntry()`, `setFooterText()` |
| **Цвета, шрифты, общие стили** | `DesignSystem` | `UI/DesignSystem.h` | `namespace Colors`, `getUnifiedFont()` |

---

## 2. Карта модулей инструментов (Views)

| Инструмент | Файл разметки и логики | Вкладки модуля |
|---|---|---|
| **Бочка (Kick)** | `Source/UI/KickView.cpp` & `.h` | GATE (0), LIMIT (1), EQ (2), SAT (3), COMP (4) |
| **Малый (Snare)** | `Source/UI/SnareView.cpp` & `.h` | GATE (0), LIMIT (1), EQ (2), SAT (3), COMP (4) |
| **Томы (Toms)** | `Source/UI/TomsView.cpp` & `.h` | GATE (0), DE-BLEED (1), EQ (2), SAT (3), COMP (4) |
| **Хэт (Hi-Hat)** | `Source/UI/HiHatView.cpp` & `.h` | LIMIT (0), EQ (1), COMP (2) |
| **Оверхеды (Overheads)** | `Source/UI/OverheadsView.cpp` & `.h` | START (0), DE-BLEED (1), EQ (2), COMP (3) |
| **Рум (Room)** | `Source/UI/RoomView.cpp` & `.h` | START (0), EQ (1), COMP (2), LIMIT (3) |
| **Мастер (Drum Bus)** | `Source/UI/DrumBusView.cpp` & `.h` | START (0), EQ (1), SAT (2), COMP (3), LIMIT (4) |

---

## 3. Карта DSP-алгоритмов и параметров звука

| Модуль DSP | Папка | Файлы обработки |
|---|---|---|
| **KickFixer** | `Source/SubPlugins/KickFixer/DSP/` | `GateDSP.h`, `EqualizerDSP.h`, `TapeSaturationDSP.h`, `CompressorDSP.h`, `LimiterDSP.h` |
| **SnareFix** | `Source/SubPlugins/SnareFix/DSP/` | `GateDSP.h`, `EqualizerDSP.h`, `TapeSaturationDSP.h`, `CompressorDSP.h`, `LimiterDSP.h` |
| **TomFix** | `Source/SubPlugins/TomFix/DSP/` | `GateDSP.h`, `DeBleedDSP.h`, `EqualizerDSP.h`, `TapeSaturationDSP.h`, `CompressorDSP.h` |
| **HatFix** | `Source/SubPlugins/HatFix/DSP/` | `EqualizerDSP.h`, `CompressorDSP.h`, `LimiterDSP.h` |
| **OverFix** | `Source/SubPlugins/OverFix/DSP/` | `DeBleedDSP.h`, `EqualizerDSP.h`, `CompressorDSP.h` |
| **RoomFix** | `Source/SubPlugins/RoomFix/DSP/` | `EqualizerDSP.h`, `CompressorDSP.h`, `LimiterDSP.h` |
| **DrumBusFix** | `Source/SubPlugins/DrumBusFix/DSP/` | `EqualizerDSP.h`, `TapeSaturationDSP.h`, `CompressorDSP.h`, `LimiterDSP.h`, `BalanceDSP.h` |

---

## 4. Правила инкрементальной сборки (Incremental Build)

1. **Никакой очистки кэша CMake:** Никогда не удалять папку `build` и не запускать полную реконфигурацию без добавления новых файлов.
2. **Точечная перекомпиляция:**
   ```powershell
   cmake --build F:\DrumFIX\build --config Release
   ```
   Ninja автоматически компилирует только измененные `.cpp` (занимает 2–4 секунды).
3. **Безопасное развертывание VST3:**
   Копирование в `C:\Program Files\Common Files\VST3\DrumFIX (ASANOV-SOUND.RU).vst3\Contents\x86_64-win\` выполняется атомарной заменой без блокировок хоста.
