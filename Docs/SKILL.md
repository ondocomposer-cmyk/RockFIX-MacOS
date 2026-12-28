---
name: vst-fix-series
description: >-
  Официальный производственный стандарт и мастер-скилл для разработки VST3/Standalone
  плагинов серии FIX от ASANOV-SOUND.RU (JUCE 7/8, C++20). Включает готовый шаблон CMake,
  архитектуру DSP, дизайн-систему UI, правила локализации, реестр антипаттернов (DAW crash-prevention)
  и регламент инкрементальной сборки.
---

# МАСТЕР-СТАНДАРТ РАЗРАБОТКИ VST3 ПЛАГИНОВ СЕРИИ FIX (ASANOV-SOUND.RU)

> **Статус документа:** Строгий системный стандарт архитектуры, DSP и интерфейса для линейки плагинов ASANOV-SOUND (DrumFIX, GuitarFIX, VocalFIX, BassFIX и др.).  
> Любой новый плагин серии создается **строго** по данному шаблону. Отсебятина, изменение цветовой палитры, нарушение деструкции таймеров или аллокации в аудио-потоке **категорически запрещены**.

---

## 1. СТРУКТУРА ПРОЕКТА И ШАБЛОН CMAKE

### 1.1. Стандартная иерархия каталогов плагина
Каждый плагин серии FIX обязан иметь строго следующую структуру файлов:

```text
[PluginName]FIX/
├── CMakeLists.txt                      # Единый сборочный манифест CMake
├── TARGET_REGISTRY.md                  # Реестр терминов звукорежиссера <-> файлов и методов
├── REVISIONS.md                        # Сквозной реестр версий и история изменений
├── deploy.ps1                          # Скрипт синхронного деплоя в User и System VST3
├── Source/
│   ├── PluginProcessor.h / .cpp        # Ядро AudioProcessor, APVTS, сериализация
│   ├── PluginEditor.h / .cpp           # Главное окно, таймер синхронизации (30 Гц), роутинг
│   ├── Common/
│   │   ├── DesignSystem.h              # Единые цвета, шрифты Segoe UI, LookAndFeel
│   │   ├── Localization.h              # Переключение языков (RUS / ENG) и UTF-8 макросы
│   │   ├── InstanceRegistry.h          # Межплагинный потокобезопасный реестр инстансов
│   │   ├── InterPluginLearnHub.h       # Shared Memory машина состояний калибровки/пресетов
│   │   ├── KitPresetManager.h          # Пресеты жанров (Default, Modern Rock, Metal и др.)
│   │   └── [Plugin]IconImages.h        # C++ бинарные массивы 3D-иконок инструментов
│   ├── DSP/
│   │   ├── InterPluginKickBus.h        # Приемник сайдчейн-сигнала бочки из DrumFIX
│   │   ├── DynamicResonanceDucker.h    # Сайдчейн-подавление частотных конфликтов
│   │   └── [ModuleSpecific]DSP.h       # Алгоритмы обработки (эквалайзер, сатурация, компрессия)
│   ├── UI/
│   │   ├── HeaderComponent.h / .cpp    # Шапка: Хром-логотип, Модуль, Пресет, Сохранить, Язык, Bypass
│   │   ├── ModuleTabBar.h / .cpp       # Название (22pt) + 34x34 3D-иконка + горизонтальные табы
│   │   ├── FirstBootScreen.h / .cpp    # Стартовый экран выбора инструмента (сетка карточек)
│   │   ├── VisualizerComponent.h / .cpp# График EQ с узлами / осциллограф / шкалы GR
│   │   ├── BannerComponent.h / .cpp    # Тонкий акцентный баннер режима обработки
│   │   ├── FaderCardComponent.h / .cpp # Карточки фейдеров с подсветкой трека и значениями
│   │   ├── OutputCardComponent.h / .cpp# Мастер-выход: фейдер + стереопикметр
│   │   ├── InfoCardComponent.h / .cpp  # Информационные карточки с цветными подсказками
│   │   ├── LimitCardComponent.h / .cpp # Блок лимитера (загрузка WAV + SMART/HARD/OFF)
│   │   └── LogoImageData.h             # C++ байт-массив хромированного логотипа FIX
│   └── Resources/
│       ├── Icons/                      # 256x256 RGBA 3D-рендеры на прозрачном фоне (*.png)
│       └── Images/                     # Графические ресурсы и логотипы
```

---

### 1.2. Универсальный шаблон CMakeLists.txt
При создании нового плагина меняются **ТОЛЬКО 3 переменные** в шапке:
1. `SET_PLUGIN_NAME` (например, `"GuitarFIX"` или `"VocalFIX"`)
2. `SET_PLUGIN_CODE` (4 уникальных символа, например, `'Gfxx'`)
3. `SET_PLUGIN_DESC` (описание для DAW)

```cmake
cmake_minimum_required(VERSION 3.22)

# ==============================================================================
# 1. ПЕРЕМЕННЫЕ ПЛАГИНА (МЕНЯЮТСЯ ТОЛЬКО ОНИ)
# ==============================================================================
set(SET_PLUGIN_NAME "GuitarFIX")
set(SET_PLUGIN_CODE "Gfxx")
set(SET_PLUGIN_DESC "GuitarFIX - ASANOV-SOUND.RU Audio Suite")
set(SET_PLUGIN_MANUFACTURER "ASANOV-SOUND.RU")
set(SET_PLUGIN_MANUFACTURER_CODE "Asnd")

project(${SET_PLUGIN_NAME} VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==============================================================================
# 2. ПОДКЛЮЧЕНИЕ JUCE
# ==============================================================================
if(NOT TARGET juce::juce_core)
    if(EXISTS "D:/JUCE/CMakeLists.txt")
        add_subdirectory("D:/JUCE" JUCE)
    elseif(EXISTS "C:/JUCE/CMakeLists.txt")
        add_subdirectory("C:/JUCE" JUCE)
    else()
        find_package(JUCE CONFIG REQUIRED)
    endif()
endif()

# ==============================================================================
# 3. ДЕКЛАРАЦИЯ ПЛАГИНА JUCE
# ==============================================================================
juce_add_plugin("${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})"
    COMPANY_NAME "${SET_PLUGIN_MANUFACTURER}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ${SET_PLUGIN_MANUFACTURER_CODE}
    PLUGIN_CODE ${SET_PLUGIN_CODE}
    FORMATS VST3 Standalone
    PRODUCT_NAME "${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})"
    DESCRIPTION "${SET_PLUGIN_DESC}"
)

# ==============================================================================
# 4. СБОР ИСХОДНЫХ ФАЙЛОВ
# ==============================================================================
file(GLOB_RECURSE Plugin_Sources CONFIGURE_DEPENDS
    "Source/*.cpp"
    "Source/*.h"
)

target_sources("${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})" PRIVATE ${Plugin_Sources})

# ==============================================================================
# 5. МОДУЛИ JUCE И ЗАВИСИМОСТИ
# ==============================================================================
target_link_libraries("${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})" PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_graphics
    juce::juce_data_structures
    juce::juce_events
    juce::juce_core
)

# ==============================================================================
# 6. ОПТИМИЗАЦИЯ И ФЛАГИ КОМПИЛЯТОРА
# ==============================================================================
if(MSVC)
    target_compile_options("${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})" PRIVATE
        /utf-8 /O2 /fp:fast /W3 /MP
    )
else()
    target_compile_options("${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})" PRIVATE
        -O3 -ffast-math -Wall -Wno-deprecated-declarations -Wno-pedantic
    )
endif()

target_include_directories("${SET_PLUGIN_NAME} (${SET_PLUGIN_MANUFACTURER})" PRIVATE
    Source
)
```

---

## 2. АРХИТЕКТУРА DSP И AUDIOPROCESSOR

### 2.1. Золотой стандарт Real-Time потока
Внутри `processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)` действуют **абсолютные правила**:

```cpp
void PluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals; // Защита от денормализованных чисел CPU
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples == 0 || numChannels == 0)
        return;

    // 1. Проверка глобального Bypass (плавный переход)
    if (masterBypassParam != nullptr && masterBypassParam->load(std::memory_order_relaxed) > 0.5f)
        return;

    // 2. DSP обработка строго без динамических выделений памяти (Zero Heap Allocation)
    // Все временные буферы — предвыделенные члены класса или статические массивы на стеке.
    
    // 3. Sub Mono Lock (принудительное моно низких частот ниже кроссовера)
    applySubMonoLock(buffer, numSamples, 180.0f);

    // 4. Защитный Sample-Clipper на выходе плагина (Soft-Knee или Hard-Ceiling 1.0)
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            // Мягкое ограничение превышений без резких цифровых щелчков
            data[i] = std::clamp(data[i], -1.0f, 1.0f);
        }
    }

    // 5. Потокобезопасная телеметрия для UI (Lock-Free Atomics)
    outputPeakL.store(buffer.getMagnitude(0, 0, numSamples), std::memory_order_relaxed);
    outputPeakR.store((numChannels > 1) ? buffer.getMagnitude(1, 0, numSamples) : outputPeakL.load(), std::memory_order_relaxed);
}
```

### 2.2. Запрет на аллокации в аудиопотоке (Zero Heap Allocations)
- **ЗАПРЕЩЕНО:** `new`, `delete`, `malloc`, `free`, `std::vector::push_back`, `std::string`, `juce::String`, `juce::Array::add`.
- **ЗАПРЕЩЕНО:** Захват мьютексов (`juce::CriticalSection`, `std::mutex`, `std::lock_guard`) в аудиопотоке.
- **ОБЯЗАТЕЛЬНО:** Все фильтры, буферы FFT, линии задержки и огибающие инициализируются и ресайзятся **только** в `prepareToPlay(sampleRate, samplesPerBlock)`.
- **ОБЯЗАТЕЛЬНО:** В `releaseResources()` выполняется `reset()` всех DSP-структур.

### 2.3. Алгоритм жесткого моно-саба (Sub Mono Lock)
Все низкие частоты ниже заданной границы (например, 180 Гц для бас-гитары или 120 Гц для бочки) обязаны блокироваться в строгое моно через Mid/Side кроссовер, предотвращая сдвиг стереопанорамы:

$$Mid = 0.5f \times (L + R), \quad Side = 0.5f \times (L - R)$$
$$Low_{Mono} = 0.7071f \times Low_{Mid}$$
$$L_{Out} = Low_{Mono} + High_L, \quad R_{Out} = Low_{Mono} + High_R$$

### 2.4. Межплагинный протокол (Inter-Plugin Shared Memory)
Для передачи сайдчейна (бочка -> бас) и пресетов между экземплярами плагинов в DAW используется `CreateFileMappingA` с изоляцией по PID текущего процесса DAW:
```cpp
DWORD pid = GetCurrentProcessId();
std::string mapName = "Local\\Asanov_Suite_" + std::to_string(pid);
// Обязателен in-process fallback singleton на случай запрета создания Shared Memory в Sandbox DAW
```

### 2.5. Сериализация состояния (DAW State Persistence)
Чтобы DAW (Cakewalk Sonar, Cubase, REAPER) не сбрасывала настройки при сохранении проекта:
```cpp
void PluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("welcomeDismissed", welcomeDismissed.load(std::memory_order_relaxed), nullptr);
    state.setProperty("activeMode", activeMode.load(std::memory_order_relaxed), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void PluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(vt);
        if (vt.hasProperty("welcomeDismissed"))
            welcomeDismissed.store((bool)vt.getProperty("welcomeDismissed"), std::memory_order_relaxed);
        if (vt.hasProperty("activeMode"))
            setActiveMode((int)vt.getProperty("activeMode"), false);
    }
}
```

---

## 3. ДИЗАЙН-СИСТЕМА И GUI (ASANOV-SOUND DESIGN SYSTEM)

### 3.1. Размеры окна
- **Базовый размер:** `1100 x 700` px (для линейки инструментов) или `1040 x 780` px (для барабанов).
- **Минимальный размер:** `960 x 600` px.
- **Максимальный размер:** `1600 x 1050` px.
- **Поддержка масштабирования:** Ресайзинг с сохранением пропорций, векторная отрисовка элементов.

### 3.2. Фирменная палитра (`Source/Common/DesignSystem.h`)
```cpp
namespace DesignSystem::Colors
{
    inline const juce::Colour bgTop        { 0xff15191e }; // Тёмно-графитовый градиент (верх)
    inline const juce::Colour bgBottom     { 0xff101317 }; // Глубокий тёмный (низ)
    inline const juce::Colour cardBg       { 0xff181d24 }; // Фон карточек инструментов/фейдеров
    inline const juce::Colour cardBorder   { 0xff273341 }; // Тонкая матовая окантовка карточек
    inline const juce::Colour cardHover    { 0xff1e2632 }; // Подсветка при наведении
    
    // Неоновые функциональные акценты:
    inline const juce::Colour neonCyan     { 0xff00e5ff }; // Фирменный циановый (активность, логотип, трек)
    inline const juce::Colour accentCyan   { 0xff4efaf8 }; // Яркий бирюзовый блик
    inline const juce::Colour accentRed    { 0xffef4444 }; // Дисторшн, клиппинг, агрессия
    inline const juce::Colour accentAmber  { 0xfff59e0b }; // Теплота, лампа, винтаж, релиз
    inline const juce::Colour accentGreen  { 0xff34d399 }; // Гейт, калибровка, читаемость
    inline const juce::Colour accentPurple { 0xffa855f7 }; // Спектральный срез, High Cut
    inline const juce::Colour accentOrange { 0xfff97316 }; // Тело баса, фундаментал
    
    // Типографика:
    inline const juce::Colour textMuted    { 0xff8c9ba5 }; // Приглушенные подсказки и подписи
    inline const juce::Colour textWhite    { 0xffdbe2ea }; // Заголовки инструментов
    inline const juce::Colour mintWhite    { 0xffe8fff5 }; // Высококонтрастный текст карточек
}
```

### 3.3. Типографика (Segoe UI)
- Шрифт **Segoe UI** (системный, векторный, сглаженный).
- `getUnifiedFont(22.0f, true)` — название инструмента в TabBar (увеличенный жирный шрифт).
- `getUnifiedFont(14.5f, true)` — заголовки карточек и баннеров.
- `getUnifiedFont(13.0f, true)` — заголовки фейдеров (КАПС).
- `getUnifiedFont(11.0f, false)` — двухстрочные пояснения и подсказки (`textMuted`).
- **Запрет троеточий:** Весь текст отрисовывается через `drawFittedText(..., 2, 0.7f)` с минимальным горизонтальным масштабом 0.7 без обрезания слов.

### 3.4. Шапка (HeaderComponent)
1. **Логотип (слева):** Металлический хромированный "Plugin" + объемный циановый "FIX" + серебристый трекинг "ASANOV-SOUND.RU" снизу. Без внешних рамок и подложек. Клик ведет на `https://ASANOV-SOUND.RU`.
2. **Селекторы (центр):**
   - Выпадающий список модулей `[МОДУЛЬ: Название]`
   - Выпадающий список пресетов `[ПРЕСЕТ: Название]`
   - Кнопка сохранения пресета `[СОХРАНИТЬ]`
3. **Управление (справа):**
   - Переключатель языка: `[RUS]` / `[ENG]` (активная кнопка подсвечена `neonCyan`).
   - Кнопка `[BYPASS]` (аппаратный байпас плагина).

### 3.5. Панель вкладок (ModuleTabBar)
- Слева: крупное название инструмента (22pt Segoe UI Bold).
- Рядом с названием: **34x34 px изолированная 3D-иконка инструмента на 100% прозрачном фоне** (`g.setImageResamplingQuality(juce::Graphics::highResamplingQuality)`).
- Справа/по центру: горизонтальные вкладки обработки (`GATE`, `EQ`, `SAT`, `COMP`, `LIMIT` и др.) с неоновой циановой полосой активности снизу.

### 3.6. Фейдеры (FaderCardComponent)
- Ползунок фейдера — объемный металлический бегунок с горизонтальной насечкой.
- Направляющая — цветная светящаяся полоса с акцентным цветом параметра (`accentCyan`, `accentRed` и др.).
- **Направление движения в EQ:** Строго **снизу вверх**. 0.0 dB внизу (нет среза/добавления), движение вверх увеличивает гейн или глубину среза.

### 3.7. Иконки инструментов (Resources/Icons/*.png)
- **ФОРМАТ:** Строго 256x256 RGBA PNG на 100% прозрачном фоне.
- **СТИЛЬ:** Изолированный 3D-рендер студийного инструмента под углом в изометрии с реалистичным студийным освещением и хромированными бликами (аналог `kick.png`, `bass.png`).
- **ЗАПРЕЩЕНО:** Никаких квадратных плиток, синих фонов, рамок, бейджей и букв поверх картинки!

---

## 4. ПРАВИЛА ЛОКАЛИЗАЦИИ И НАИМЕНОВАНИЯ

1. **Полное разделение языков (БЕЗ ДУБЛИРОВАНИЯ В СКОБКАХ):**
   - В русском режиме интерфейс **полностью на русском языке**:
     - `«БАС-ГИТАРА»`, `«АКУСТИЧЕСКАЯ ГИТАРА»`, `«ЛЯЗГ ЛАДОВ»`, `«ПЕРЕГРУЗ»`, `«ТЕЛО (80 Гц)»`.
   - В английском режиме интерфейс **полностью на английском языке**:
     - `"BASS GUITAR"`, `"ACOUSTIC GUITAR"`, `"CLANK"`, `"GRIT"`, `"BODY (80 Hz)"`.
   - **СТРОЖАЙШЕ ЗАПРЕЩЕНО** писать смешанный текст: `ЛЯЗГ ЛАДОВ (CLANK)`, `BASS / БАС-ГИТАРА`, `DENSITY (ПЛОТНОСТЬ)`.
2. **Названия ручек на ощущениях звукорежиссера:**
   - Вместо сухих академических терминов использовать понятные практические обозначения:
     - `ПЛОТНОСТЬ` (Density / Сжатие компрессором)
     - `СУСТЕЙН` (Sustain / Длина ноты и скорость восстановления)
     - `ДЕ-БОКС` (Срез коробочного гула)
     - `РЫК` (Читаемость середины в миксе)
     - `АТАКА` (Щелчок медиатора / контакт пальцев)

---

## 5. КЛАДБИЩЕ БАГОВ: АНТИПАТТЕРНЫ (NEVER DO THIS)

### 5.1. Зависание DAW при закрытии сессии (Sonar / Cubase / REAPER Hang)
> **Критический опыт проекта:** Некорректная очистка таймеров и лямбд приводила к зависанию `Sonar.exe` в процессах Windows Task Manager.

- **АНТИПАТТЕРН 1:** Оставлять работающие `juce::Timer` в дочерних компонентах (`VisualizerComponent`, `OutputCardComponent`).
  - **РЕШЕНИЕ:** В деструкторах всех компонентов вызывать `stopTimer()`.
- **АНТИПАТТЕРН 2:** Вызовы `juce::MessageManager::callAsync([this]...)` из аудиопроцессора или компонентов.
  - **РЕШЕНИЕ:** Категорический запрет на `callAsync([this])`. Все обновления между потоками — только через атомики и синхронный таймер UI (30 Гц).
- **АНТИПАТТЕРН 3:** Разрушение `AudioProcessorEditor` до сброса дочерних представлений.
  - **ОБЯЗАТЕЛЬНЫЙ ДЕСТРУКТОР ЭДИТОРА:**
    ```cpp
    PluginAudioProcessorEditor::~PluginAudioProcessorEditor()
    {
        stopTimer();
        // Обнулить все колбэки:
        firstBoot.onInstrumentSelected = nullptr;
        header.onModuleChanged = nullptr;
        header.onPresetChanged = nullptr;
        header.onSavePresetClicked = nullptr;
        header.onLanguageChanged = nullptr;
        header.onBypassToggled = nullptr;
        tabBar.onTabChanged = nullptr;
        
        // Явно уничтожить дочерние вью до вызова деструкторов членов:
        moduleView.reset();
        placeholderView.reset();
    }
    ```
- **ОБЯЗАТЕЛЬНЫЙ ДЕСТРУКТОР ДОЧЕРНИХ ВЬЮ (`ModuleView`):**
    ```cpp
    ModuleView::~ModuleView()
    {
        visualizer.stopTimer();
        outputCard.stopTimer();
        // Явный сброс всех SliderAttachment до разрушения слайдеров:
        fader1.reset();
        fader2.reset();
        fader3.reset();
    }
    ```

### 5.2. Потеря настроек после закрытия плагина
- **АНТИПАТТЕРН:** Хранить выбранный инструмент или состояние первого запуска только в переменных UI.
- **РЕШЕНИЕ:** Все флаги (`welcomeDismissed`, `activeMode`, путь к аудиофайлу лимитера) хранятся в `std::atomic` внутри `AudioProcessor` и сериализуются в `getStateInformation` / `setStateInformation`.

### 5.3. Ошибки деплоя и прав доступа VST3 в Windows
- **АНТИПАТТЕРН:** Копировать собранный VST3 только в `AppData/Local/Programs/Common/VST3`.
- **ПРИЧИНА:** Cakewalk Sonar и ряд других DAW по умолчанию сканируют **только** `C:\Program Files\Common Files\VST3\`. Пользователь видит старую версию плагина и считает, что правки не применились.
- **РЕШЕНИЕ:** Синхронный деплой в обе папки с правами FullControl (`icacls ... /grant *S-1-1-0:(OI)(CI)F /T`).

---

## 6. ПРОТОКОЛ ВЕДЕНИЯ РЕВИЗИЙ И РЕЕСТРА ЦЕЛЕВЫХ ФАЙЛОВ

Для каждого плагина агент обязан поддерживать:
1. **`TARGET_REGISTRY.md`:** Карта перевода слов пользователя («крутилка атаки», «шапка плагина», «экран эквалайзера») в имена классов и методов.
2. **`REVISIONS.md`:** Каждое сообщение пользователя, приведшее к изменению кода, формирует новую инкрементальную ревизию (Rev 1, Rev 2...). В файле фиксируются дата, запрос, список измененных файлов и хеш/тег отката.
3. **Инкрементальная компиляция:** Выполнять сборку через Ninja за 5-10 секунд без пересоздания кэша CMake.
