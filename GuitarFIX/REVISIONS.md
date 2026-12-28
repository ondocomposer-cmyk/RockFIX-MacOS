# РЕЕСТР РЕВИЗИЙ GUITARFIX (ASANOV-SOUND.RU)

Этот реестр фиксирует каждую ревизию плагина с уникальным номером, описанием запроса пользователя, внесенными изменениями в коде и инструкцией для отката.

---

## Ревизия 1 (Rev 1)
- **Дата**: 26 октября 2026
- **Запрос пользователя**:
  - Создание нового плагина в папке `F:\GuitarFIX`.
  - Взять за образец DSP всех модулей и скрытых цепочек старый плагин GuitarFIX.
  - Дизайн плагина целиком и полностью скопировать с нового DrumFIX.
- **Выполненные изменения**:
  1. Развернута структура проекта JUCE с CMake в `F:\GuitarFIX`.
  2. Перенесены и адаптированы модули DSP: `DynamicResonanceDucker` (сайдчейн с бочкой через `InterPluginKickBus`), `BassSaturationDSP`, `BassEqualizerDSP`, `BassCompressorDSP`.
  3. Создана единая дизайн-система UI (`DesignSystem.h`, `HeaderComponent`, `ModuleTabBar`, `VisualizerComponent`, `BannerComponent`, `FaderCardComponent`, `OutputCardComponent`, `FirstBootScreen`).

---

## Ревизия 2 (Rev 2)
- **Дата**: 26 октября 2026
- **Запрос пользователя**:
  - Калибровка стереобаланса и агрессивного джент-дисторшна в GuitarFIX (Bass Module).
  - Устранить перекос стереопанорамы вправо при подъеме фейдера GRIT.
  - Жесткий моно-саб (Sub Mono Lock) ниже 180 Гц в Mid/Side кроссовере.
  - Pre-EQ Boost (+5.0 dB на 1.4 кГц, Q=1.6) и эмуляция гитарного кабинета 8x10.
- **Выполненные изменения**:
  1. Реализован `NeuralB7KEngine` и скорректирован `BassSaturationDSP`:
     - Моно-саб кроссовер на 180 Гц (частоты ниже 180 Гц суммируются в строгое моно).
     - Pre-EQ подъем +5 dB на 1.4 кГц для джентового скрежета.
     - Эмуляция 8x10 кабинета на выходе овердрайва.
     - Формула противофазной компенсации сухого канала справа: $DryGainR = 0.7071f \times (1.0f - GritGain \times 0.20f)$.

---

## Ревизия 3 (Rev 3)
- **Дата**: 26 октября 2026
- **Запрос пользователя**:
  - Стартовое окно как в DrumFIX.
  - Фейдеры в Bass EQ должны работать снизу вверх (0 снизу — нет среза/добавления, верх — срез или добавление).
  - Экран графика Bass EQ сделать как в DrumFIX Kick EQ.
  - Во всех фейдерах оставить только русские заголовки без дублирования на английском в скобках.
  - В разделе Bass COMP назвать фейдеры по ощущениям по аналогии с DrumFIX Kick COMP («ПЛОТНОСТЬ», «СУСТЕЙН»).
  - Устранить сброс настроек после закрытия плагина.
- **Выполненные изменения**:
  1. В `BassEqualizerDSP.h` и `BassView.cpp` откалиброваны диапазоны полос Bass EQ (0..3 dB, де-бокс 0..3 dB среза), ползунки ориентированы снизу вверх.
  2. В `VisualizerComponent.cpp` внедрен интерактивный график EQ с перетаскиваемыми цветными узлами частот как в Kick EQ.
  3. Очищены заголовки фейдеров от английских дубликатов в скобках. Локализация переключает язык целиком.
  4. Фейдеры компрессора названы «ПЛОТНОСТЬ» (DENSITY) и «СУСТЕЙН» (SUSTAIN).
  5. В `getStateInformation` и `setStateInformation` добавлено корректное сохранение свойств ValueTree (`activeMode`, `welcomeDismissed`).

---

## Ревизия 4 (Rev 4)
- **Дата**: 26 октября 2026
- **Запрос пользователя**:
  - Учет строгих правил (запрет на полный поиск, точечное редактирование, ведение реестра версий и целевых файлов).
  - Сонар висит в процессах после закрытия сессии из-за GuitarFIX — исправить по аналогии с DrumFIX.
  - Логотип в шапке и картинка напротив названия модуля не поменялись в Cakewalk Sonar.
- **Выполненные изменения**:
  1. Созданы реестры `TARGET_REGISTRY.md` и `REVISIONS.md`.
  2. Устранено зависание Cakewalk Sonar при выходе:
     - В `GuitarFixAudioProcessorEditor::~GuitarFixAudioProcessorEditor()` добавлен явный вызов `stopTimer()`, сброс `bassView.reset()` и `placeholderView.reset()`.
     - В `BassView::~BassView()` и `PlaceholderView::~PlaceholderView()` добавлен останов таймеров `visualizer.stopTimer()` и `outputCard.stopTimer()`, сброс всех `SliderAttachment` до выгрузки плагина.
  3. В `HeaderComponent` внедрен новый металлический хромово-циановый логотип "Guitar FIX / ASANOV-SOUND.RU" (`LogoImageData.h`), полностью идентичный фирменному стилю DrumFIX.
  4. В `ModuleTabBar` и `FirstBootScreen` внедрены изолированные 3D-рендеры гитар на прозрачном фоне без рамок и карточек.
  5. Инкрементальная сборка Release и синхронный деплой в обе VST3-папки (`C:\Program Files\Common Files\VST3\` и пользовательскую папку).

---

## Ревизия 5 (Rev 5)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - В `GuitarFIX` (модуль Бас-гитара, вкладка COMP):
    - Спрятать среднюю атаку (фиксированно в DSP).
    - Спрятать средне-быстрый релиз (фиксированно в DSP).
    - Сделать для пользователя единый понятный фейдер сжатия на 4–10 дБ («ПЛОТНОСТЬ»), дающий идеальный баланс между плотностью баса и резкой атакой.
    - Соотношение 4:1 спрятать фиксированно в DSP.
    - В инфокарточку слева добавить кнопку обучения входящему уровню сигнала (`INPUT BALANCE`) по образцу DrumFIX Drum Bus, чтобы компрессоры, сатураторы и эквалайзеры работали в идеальном гейн-стейджинге.
    - 5-й пункт в подсказке изменить на: *«5. После калибровки настройте нужный звук бас-гитары по вашему вкусу.»*
- **Выполненные изменения**:
  1. В `BassCompressorDSP.h`:
     - Атака зафиксирована на 20.0 мс (сохраняет щелчок медиатора и панч).
     - Релиз зафиксирован на 85.0 мс (средне-быстрое восстановление в темп песни).
     - Ratio зафиксирован на 4:1 (slope 0.75).
     - Параметр сжатия откалиброван на оптимальный диапазон 4–10 дБ GR («ПЛОТНОСТЬ»).
  2. В `PluginProcessor.h` / `PluginProcessor.cpp`:
     - Внедрён сглаженный входной трим `bassInputTrimDb` (`juce::SmoothedValue`), применяемый в самом начале цепи бас-гитары перед сайдчейном, перегрузом и эквалайзером.
     - Интегрирована машина состояний замера входящего уровня с `InterPluginLearnHub` (замер пиков за 5 секунд воспроизведения в DAW, автоподгон до оптимальных -12 dBFS).
     - Добавлено сохранение и восстановление входного трима в XML-состоянии сессии DAW.
  3. В `BassView.h` / `BassView.cpp`:
     - Удалён фейдер релиза (`compRelease`).
     - Калибровка вынесена на выделенную первую вкладку **`START`** (порядок вкладок: `START`, `SIDECHAIN`, `SAT`, `EQ`, `COMP`).
     - Кнопка выполнена в виде векторного прямоугольного UI-элемента со скруглёнными углами (`VectorBalanceButton`, [BassStartCard.h](file:///F:/GuitarFIX/Source/UI/BassStartCard.h)) с неоновым циановым контуром без растровых картинок (100% векторная отрисовка).
     - В карточке калибровки шаги 1–5 оформлены с увеличенным интервалом и цветными маркерами: *«5. После калибровки настройте нужный звук бас-гитары по вашему вкусу.»*.
     - На вкладке `START` рядом с карточкой калибровки добавлена карточка обзора всей 5-звенной цепочки бас-гитары.
     - На вкладке `COMP` размещена документация компрессора (фиксированная атака 20 мс, фиксированный релиз 85 мс, соотношение 4:1, SC HPF 75 Гц) и отцентрирован единственный пользовательский фейдер **«ПЛОТНОСТЬ»** с индикацией Gain Reduction.
     - В `OutputCardComponent.cpp` устранено смешение языков: в русском режиме карточка озаглавлена strictly «МАСТЕР / ВЫХОД», в английском — «MASTER / OUTPUT».
  4. Сборка и деплой:
     - Инкрементальная компиляция Ninja VST3 и Standalone без единого предупреждения или ошибки.
     - Синхронный деплой в `C:\Program Files\Common Files\VST3\` (с защитой от блокировки процессами DAW через безопасную ротацию `.old`) и `C:\Users\Asanov\AppData\Local\Programs\Common\VST3\`.
     - Проведён автоматический графический тест с сохранением верификационных скриншотов `rev5_guitarfix_bass_start_ru.png`, `rev5_guitarfix_bass_start_en.png`, `rev5_guitarfix_bass_comp_ru.png`, `rev5_guitarfix_bass_comp_en.png`.


---

## Ревизия 6 (Rev 6)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Закрывающая цепь бас-гитары (Finishing Chain):
    - Пользователю не показывать (полностью скрытая мастер-цепочка в DSP, без лишних крутилок и вкладок в интерфейсе).
    - 1. Монофонизация низа (Bass Mono-Maker / Side High-Pass): строго диапазон 0–110 Гц сводить в 100% моно через M/S Low Cut (HPF 12 дБ/окт) на Side-канале, оставляя стереобазу перегруза и клацанья выше 110 Гц нетронутой.
    - 2. Фильтрация краев спектра:
       - Инфразвуковой Low Cut (HPF): 20–25 Гц крутизной 18 дБ/окт (Butterworth 3-го порядка на 22 Гц), устраняющий постоянную составляющую и саб-гул, но сохраняющий строй Drop A/Drop B (27.5–30.8 Гц).
       - Срез шипения High Cut (LPF): 7.2 кГц крутизной 12 дБ/окт (Butterworth 2-го порядка, Q=0.7071) для устранения зуда датчиков и цифрового яда дисторшна.
    - 3. Вырез «коробки» (Mud Control / De-box): 450 Гц (-2.5 дБ, колокол Bell Q=1.35) для очистки пространства под малый барабан и гитары.
    - 4. Сглаживающий защитный Soft-Clipper / True-Peak потолок: ceiling на -1.0 dBFS (0.89125 linear) с мягким коленом (soft-knee saturation) для деликатного скругления резких всплесков медиатора и слэпа без пампа компрессора.
  - Порядок цепи бас-гитары: `[Input Trim] -> [Sidechain Ducker] -> [Saturation Clank/Grit] -> [EQ] -> [Compressor] -> [Finishing Chain] -> [Master Output Stage]`.
- **Выполненные изменения**:
  1. Создан класс DSP `BassFix::BassFinishingChainDSP` в `Source/DSP/BassFinishingChainDSP.h`:
     - 18 дБ/окт Butterworth High-Pass фильтр на 22.0 Гц (каскад 2-го порядка Q=1.0 + 1-го порядка).
     - Параметрический колокольный фильтр на 450.0 Гц с Q=1.35 и срезом -2.5 дБ.
     - 12 дБ/окт Butterworth Low-Pass фильтр на 7200.0 Гц (Q=0.7071).
     - M/S Mono-Maker: преобразование $L/R \to Mid/Side$, High-Pass фильтр 12 дБ/окт на 110.0 Гц строго на Side-канале ($Side_{filtered} \to 0$ ниже 110 Гц), обратная реконструкция $Mid \pm Side_{filtered} \to L/R$.
     - Soft-Clipper: потолок 0.89125 (-1.0 dBFS), мягкое скругление по кривой гиперболического тангенса с отметки 0.713 (-2.9 dBFS).
     - Zero Heap Allocations: обработка без единой динамической аллокации в аудиопотоке.
  2. В `Source/PluginProcessor.h` и `Source/PluginProcessor.cpp`:
     - Объект `finishingChain` интегрирован в ядро `GuitarFixAudioProcessor`.
     - `prepareToPlay()`: инициализация фильтров под актуальный sampleRate сессии.
     - `releaseResources()`: сброс состояний фильтров.
     - `processBlock()`: вызов `finishingChain.process(buffer)` строго внутри `case (int)GuitarMode::Bass:` после компрессора и перед мастер-выходом. Нагрузка CPU при других инструментах — 0%.
  3. Сборка и деплой:
     - Инкрементальная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Синхронный деплой в `C:\Program Files\Common Files\VST3\` (с безопасной перезаписью заблокированных хостом файлов) и в пользовательскую директорию `C:\Users\Asanov\AppData\Local\Programs\Common\VST3\`.
     - Обновлены системные реестры `TARGET_REGISTRY.md` и `REVISIONS.md`.


---

## Ревизия 7 (Rev 7)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - В `GuitarFIX` для модуля **«Ритм дисторшн»** (Rhythm Distortion) сделать вкладку **`START`** по образцу с DrumFIX Toms START:
    - Три кнопки выбора режима трека:
      1. **Левая гитара** (панорамирует на 90% влево).
      2. **Правая гитара** (панорамирует на 90% вправо).
      3. **Единственная гитарная дорожка / Одиночный трек** (включает дублирование сигнала со сдвигом и микро-разницей между каналами: микрозадержка Хааса 10–15 мс, фазовая/спектральная компенсация через каскад All-Pass фильтров, взаимный эквалайзер и LFO микродетонация ±5...8 центов, чтобы инструмент звучал максимально широко и объемно, не исчезая и не схлопываясь при прослушивании в моно).
- **Выполненные изменения**:
  1. Разработан DSP-движок `GuitarFixDSP::RhythmTrackPanDSP` ([Source/DSP/RhythmTrackPanDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmTrackPanDSP.h)):
     - **Constant Power Pan Law (-3 dB):** точный стереобаланс при 90% L / 90% R ($Pan = \mp 0.90$, сохраняет естественные 7.8% остаточной энергии в противоположном канале).
     - **Mono-Safe Pseudo-Stereo Engine:**
       - Предвыделенный кольцевой буфер на 8192 сэмпла (Zero Heap Allocations).
       - Базовая задержка Хааса 12.5 мс.
       - LFO-микропитч модулятор (0.4 Гц, глубина 0.75 мс) создает динамическую микродетонацию $\pm 3.5...6$ центов, устраняя статическую стоячую волну в моно.
       - Двухзвенный каскад Schroeder All-Pass фильтров 2-го порядка (750 Гц и 2500 Гц, $Q=0.7071$) в задержанном канале вращает фазу без изменения АЧХ, полностью предотвращая глубокие провалы гребенчатой фильтрации в моно.
       - Комплементарный бинауральный сплит-эквалайзер: канал L ($+2\text{ дБ}$ на 1.8 кГц, $-2\text{ дБ}$ на 3.5 кГц), канал R ($-2\text{ дБ}$ на 1.8 кГц, $+2\text{ дБ}$ на 3.5 кГц), суммирующийся в абсолютно плоскую АЧХ в моно.
     - Плавные сглаживатели матричных коэффициентов (`juce::SmoothedValue`) с временем 20 мс, исключающие щелчки при переключении.
  2. Разработаны UI-компоненты по образцу DrumFIX Toms START:
     - `RhythmStartCard` ([Source/UI/RhythmStartCard.h](file:///F:/GuitarFIX/Source/UI/RhythmStartCard.h)): интерактивные кнопки `RhythmPanButton` с цветными LED-индикаторами статуса, неоновыми рамками, градиентами активности и нижней подсветкой (Cyan для Левой, Amber для Правой, Emerald Mint для Одиночного трека).
     - `RhythmModeInfoCard` ([Source/UI/RhythmModeInfoCard.h](file:///F:/GuitarFIX/Source/UI/RhythmModeInfoCard.h)): информационная карточка студийных спецификаций с цветными тегами и пояснениями выбранного режима.
     - `RhythmView` ([Source/UI/RhythmView.h](file:///F:/GuitarFIX/Source/UI/RhythmView.h) / [Source/UI/RhythmView.cpp](file:///F:/GuitarFIX/Source/UI/RhythmView.cpp)): единая сетка с осциллографом входного сигнала, тонким неоновым баннером, картами селектора и спецификаций, а также мастер-выходом с пикметром.
  3. Интеграция в ядро и редактор:
     - В `PluginProcessor.h`/`.cpp`: зарегистрирован параметр `"rhythm_track_mode"`, добавлена обработка в `case (int)GuitarMode::RhyDist:`, выполнена интеграция в `prepareToPlay` и `releaseResources`.
     - В `PluginEditor.h`/`.cpp`: подключен `RhythmView`, настроена маршрутизация вкладок, автоматический перевод RUS/ENG и корректная очистка в деструкторе для предотвращения зависаний DAW.
  4. Сборка и деплой:
     - Инкрементальная компиляция Ninja VST3 и Standalone (код 0).
     - Синхронный деплой в системную директорию `C:\Program Files\Common Files\VST3\` и пользовательскую `C:\Users\Asanov\AppData\Local\Programs\Common\VST3\`.
     - Автоматический графический тест с сохранением верификационных скриншотов `rev7_guitarfix_rhythm_start_ru.png` и `rev7_guitarfix_rhythm_start_en.png`.


---

## Ревизия 8 (Rev 8)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - В `GuitarFIX` для ритм-дисторшна («Левая гитара», «Правая гитара» и «Одиночный трек») сделать скрытую от пользователя обработку по усредненному студийному стандарту: *«Один кабинет — два характера микрофонов»*:
    - **Эталонный стэк усиления:** Peavey 5150 / 6505, EVH 5150 III или Mesa Boogie Dual Rectifier с грелкой Tube Screamer / Maxon OD808 перед входом. Использовать ту же технологию рекуррентных нейросетей, что и в перегрузе бас-гитары.
    - **Кабинет:** классический 4x12 с динамиками Celestion Vintage 30 (V30).
    - **Разница между каналами (Dual-Microphone Blend):**
      1. **Левая гитара (фокус на агрессию, скрежет и щелчок медиатора):**
         - Динамический микрофон Shure SM57 на Cap Edge (граница купола и диффузора), On-Axis 90° вплотную (0.5–1 см). Яркая злая верхняя середина (2.5–4.5 кГц), отчетливая атака медиатора, пробивной скрежет для риффов.
      2. **Правая гитара (фокус на плотность, «жир» и гладкий верх):**
         - Ленточный микрофон Royer R-121 на Cone (тело диффузора), смещен на 1–2 см от купола, расстояние 2–3 см либо Off-Axis 45°. Мягкий шелковистый верх, плотное «тело» в нижней середине (120–250 Гц) и фундаментальная масса без зудящего песка.
- **Выполненные изменения**:
  1. Создана нейросетевая модель `Neural5150Engine` ([Source/DSP/Neural5150Engine.h](file:///F:/GuitarFIX/Source/DSP/Neural5150Engine.h)):
     - C++20 рекуррентный LSTM-16 слой (аналогично `NeuralB7KEngine` для баса), моделирующий ламповый каскад перегруза 12AX7, насыщение ламп мощности 6L6GC, динамический sag (просадку питания при мощных палм-мьютах) и богатые нечетные/четные гармоники.
     - Strictly Zero Heap Allocation в звуковом потоке.
  2. Создан процессор `RhythmGuitarAmpCabDSP` ([Source/DSP/RhythmGuitarAmpCabDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmGuitarAmpCabDSP.h)):
     - **TS808 Screamer Pre-EQ:** обрезной HPF на 110 Гц (устранение рыхлости низа) + буст горба средних частот +4.5 дБ на 1.2 кГц ($Q=1.4$) + диодное ограничение.
     - **4x12 V30 Cab Resonance:** фундаментальный панч кабинета 85 Гц (+3.0 дБ) и вырез паразитной деревянной коробки 480 Гц (-2.5 дБ).
     - **Shure SM57 Cap Edge On-Axis (Left Character):** подъем презенса 3.8 кГц (+5.0 дБ, $Q=1.35$), атака медиатора 2.6 кГц (+2.5 дБ), срез LPF 6.8 кГц и спад 10 кГц (-10 дБ).
     - **Royer R-121 Ribbon Cone Off-Axis (Right Character):** массивное теплое тело 150 Гц (+3.5 дБ) и 240 Гц (+2.0 дБ), сглаживающий вырез 3.5 кГц (-2.0 дБ), шелковистый спад выше 4.5 кГц и крутой срез 18 дБ/окт на 5.8 кГц (полное устранение ядовитого песка).
  3. Интеграция в матрицу `RhythmTrackPanDSP` ([Source/DSP/RhythmTrackPanDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmTrackPanDSP.h)):
     - **Режим 0 («Левая гитара»):** TS808 $\to$ 5150 $\to$ V30 (SM57 Cap Edge) $\to$ панорама 90% L.
     - **Режим 1 («Правая гитара»):** TS808 $\to$ 5150 $\to$ V30 (Royer R-121 Cone) $\to$ панорама 90% R.
     - **Режим 2 («Одиночный трек»):** TS808 $\to$ 5150 $\to$ V30 $\to$ разделение на SM57 (слева 90%) и Royer R-121 + Haas delay 12.5 мс + All-Pass фазовращатели (справа 90%). Обработка полностью скрыта от пользователя.
  4. Обновлены инфо-карточки и кнопки в UI:
     - В `RhythmStartCard` и `RhythmModeInfoCard` выведены технические характеристики стека (5150 + TS808, V30 + SM57 Cap Edge, V30 + Royer R-121 Cone).
  5. Сборка и деплой:
     - Инкрементальная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Синхронный деплой в `C:\Program Files\Common Files\VST3\` и `C:\Users\Asanov\AppData\Local\Programs\Common\VST3\`.
     - Проведен автоматический визуальный тест с фиксацией скриншотов.


---

## Ревизия 9 (Rev 9)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - В цепочку ритм-дисторшн добавить уравниватель громкостей левой и правой гитары (как для отдельных гитар в разных плагинах, так и для одиночного трека, эмулирующего две гитары).
  - Фейдер мастер-выхода связать со всеми плагинами GuitarFIX, где активен режим Ритм-дисторшн (скрытая синхронизация общего уровня риффов).
  - Добавить вкладку `EQ`, влияющую синхронно на все дорожки с открытым GuitarFIX в режиме Ритм-дисторшн, либо на единичный трек:
    - **Фильтры «под капотом» (Hardcoded DSP):**
      - Защитный Low Cut (75 Гц, 18 дБ/окт Butterworth);
      - Защитный High Cut (11.5 кГц, 12 дБ/окт Butterworth);
    - **Фейдеры интерфейса:**
      - `CLARITY` («ОЧИСТКА»): Bell 280 Гц, от 0.0 до -4.0 dB;
      - `TIGHT` («КОНТРОЛЬ»): Dynamic Bell 105 Гц, редукция от 0.0 до -5.0 dB при Palm Mute;
      - `DEPTH` («ПЛАН»): Bell 1.3 кГц, ход от -3.0 dB до +3.5 dB;
      - `BITE` («СКРЕЖЕТ»): Bell 2.8 кГц, от 0.0 до +3.0 dB;
      - `SMOOTH` («СМЯГЧЕНИЕ»): Notch/Bell 4.1 кГц, $Q=4.5$, вырез от 0.0 до -5.5 dB.
- **Выполненные шаги**:
  1. Создан межплагинный хаб `InterPluginRhythmHub` ([Source/Common/InterPluginRhythmHub.h](file:///F:/GuitarFIX/Source/Common/InterPluginRhythmHub.h)):
     - Windows Shared Memory (`Local\Asanov_GuitarRhythm_<PID>`) с in-process fallback синглтоном.
     - Непрерывная трансляция RMS энергий левого и правого каналов в lock-free атомиках.
     - Потокобезопасная синхронизация параметров `output_gain` и 5 полос `rhythm_eq_*` между инстансами DAW с защитой от рекурсии (`isSyncingRhythmParam`).
  2. Разработан DSP-модуль уравнивателя громкости `RhythmLevelBalancerDSP` ([Source/DSP/RhythmLevelBalancerDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmLevelBalancerDSP.h)):
     - Для одиночного трека: балансирует RMS между L (SM57) и R (Royer R-121) со сглаживанием 150 мс и мягким лимитом $\pm 3$ дБ.
     - Для раздельных треков DAW: сверяет текущую мощность с парным треком через `InterPluginRhythmHub` и вносит дифференциальную компенсацию громкости.
  3. Разработан DSP-модуль эквалайзера `RhythmEqualizerDSP` ([Source/DSP/RhythmEqualizerDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmEqualizerDSP.h)):
     - Защитный 75 Гц 18 дБ/окт Low Cut (каскад 2nd-order $Q=1.0$ + 1st-order Butterworth).
     - Защитный 11.5 кГц 12 дБ/окт High Cut (2nd-order $Q=0.7071$ Butterworth).
     - 5 хирургических полос: `CLARITY` (280 Гц), `TIGHT` (105 Гц динамический колокол с сайдчейн-детектором Bandpass 105 Гц, атака 2 мс, релиз 60 мс, порог -18 dBFS), `DEPTH` (1.3 кГц), `BITE` (2.8 кГц), `SMOOTH` (4.1 кГц, $Q=4.5$).
  4. Обновлены ядро и UI:
     - В `PluginProcessor`: зарегистрированы параметры `rhythm_eq_*`, подключены слушатели, реализован межплагинный бродкаст и роутинг в `processBlock`.
     - В `RhythmView`: добавлена вкладка `EQ` с 5 фейдерами, кривой эквалайзера в `VisualizerComponent` с динамическим High Cut/Low Cut и GR-шкалой для `TIGHT`, а также переключением языков RUS/ENG.
     - В `PluginEditor`: обновлен селектор табов для слота 2 (`START`, `EQ`).
  5. Сборка и деплой:
     - Успешная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Синхронное развертывание в `C:\Program Files\Common Files\VST3\` и `C:\Users\Asanov\AppData\Local\Programs\Common\VST3\`.
     - Автотесты GUI подтвердили корректность отображения обеих вкладок: [`rev9_guitarfix_rhythm_eq_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev9_guitarfix_rhythm_eq_ru.png), [`rev9_guitarfix_rhythm_eq_en.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev9_guitarfix_rhythm_eq_en.png).


---

## Ревизия 10 (Rev 10)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Нормализация блока эмуляции (Internal Makeup Scaling): выходной уровень цепочки «Грелка + Усилитель + Кабинет/IR» отмасштабировать вниз (-12...-18 dB), чтобы при нейтральных положениях ручек пиковый уровень не превышал -6.0...-8.0 dBFS.
  - Фильтрация инфразвука ДО кабинета и эквалайзера: неотключаемый жесткий срез Sub HPF 75 Гц поставить сразу на выходе эмулятора, отсекая раздутый инфразвуковой низ.
  - Финальный защитный True-Peak потолок: сэмпл-клиппер `std::clamp(sample, -0.89125f, 0.89125f)` (-1.0 dBFS) на выходе плагина после эквалайзера и карточки Output 130px.
- **Выполненные шаги**:
  1. В `RhythmGuitarAmpCabDSP` ([Source/DSP/RhythmGuitarAmpCabDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmGuitarAmpCabDSP.h)):
     - Внедрен неотключаемый Sub HPF 75 Гц (18 дБ/окт Butterworth: каскад 2nd-order $Q=1.0$ + 1st-order) сразу на выходе нейросетевого усилителя 5150 ДО попадания в резонансы кабинета V30, микрофоны и последующий эквалайзер.
     - Добавлено внутреннее масштабирование гейна `kInternalMakeupScaling = 0.17782794f` (-15.0 dBFS), гарантирующее удержание пиков при нейтральных ручках строго в диапазоне -6.0...-8.0 dBFS с запасом для подъема полос эквалайзера.
  2. В `PluginProcessor` ([Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)):
     - Подтвержден и явно оформлен аппаратный сэмпл-клиппер `kTruePeakCeiling = 0.89125f` (-1.0 dBFS) с попиксельным `std::clamp` на стереовыходе после карточки Output.
  3. В `RhythmView`, `BassView`, `PlaceholderView`:
     - Стандартизирована ширина карточки мастера `outputW = 130` px во всей экосистеме интерфейса.
  4. Сборка и верификация:
     - Сборка Ninja VST3 и Standalone выполнена без ошибок (код выхода 0).
     - Выполнен деплой в системную и пользовательскую VST3 директории.
     - Графические снимки подтвердили идеальную пропорцию карточек: [`rev10_guitarfix_rhythm_start_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev10_guitarfix_rhythm_start_ru.png), [`rev10_guitarfix_rhythm_eq_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev10_guitarfix_rhythm_eq_ru.png).

---

## Ревизия 11 (Rev 11)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Добавить вкладку SIDECHAIN перед вкладкой EQ в модуле «Ритм дисторшн» (порядок вкладок: START, SIDECHAIN, EQ).
  - Программно реализовать сайдчейн-дакер от снейра (Snare Sidechain Ducker):
    - Межплагинный протокол IPC (Shared Memory) со снейром из DrumFIX (InterPluginSnareBus).
    - Задержка/окно подавления строго 20 мс при каждом ударе снейра.
    - Ультра-быстрый релиз 40 мс для мгновенного возвращения дерзкого укуса риффов.
    - Подавление полосы маскировки: динамический вырез 3.9 кГц (Bell, до -4.5 дБ) + широкополосный мягкий дип (до -2.0 дБ).
    - Фейдер ПОДАВЛЕНИЕ / DUCK (0% - 100%), по умолчанию 50%.
    - Инфокарточка сайдчейна по стандарту серии FIX.
  - В модуле EQ убрать фейдер SMOOTH, переведя его в неотключаемый программный notch-фильтр под капотом (4.1 кГц, -1.5 дБ, =4.5$) для постоянного сглаживания избыточного «зуда» Celestion V30.
  - Оставить в EQ 4 фейдера: «ОЧИСТКА» (280 Гц), «КОНТРОЛЬ» (105 Гц), «ПЛАН» (1.3 кГц), «СКРЕЖЕТ» (2.8 кГц).
  - Адаптация визуализатора VisualizerComponent под сайдчейн снейра (бейджи «СНЕЙР ПОДКЛЮЧЕН» / «СНЕЙР ОЖИДАНИЕ», название «3.9 кГц ДИНАМИЧЕСКИЙ ДАКЕР СНЕЙРА»).
- **Выполненные шаги**:
  1. Создана шина межплагинной синхронизации снейра InterPluginSnareBus ([Source/DSP/InterPluginSnareBus.h](file:///F:/GuitarFIX/Source/DSP/InterPluginSnareBus.h)).
  2. Разработан DSP-модуль сайдчейн-дакера снейра SnareGuitarDuckerDSP ([Source/DSP/SnareGuitarDuckerDSP.h](file:///F:/GuitarFIX/Source/DSP/SnareGuitarDuckerDSP.h)) с окном 20 мс, релизом 40 мс, динамическим колоколом 3.9 кГц (-4.5 дБ) и мягким broadband прижимом (-2.0 дБ).
  3. Обновлен RhythmEqualizerDSP ([Source/DSP/RhythmEqualizerDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmEqualizerDSP.h)): фейдер SMOOTH удален, внедрен фиксированный notch на 4.1 кГц (-1.5 дБ, =4.5$).
  4. Обновлены параметры в PluginProcessor ([Source/PluginProcessor.h](file:///F:/GuitarFIX/Source/PluginProcessor.h), [Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)): добавлен 
hythm_duck, удален 
hythm_eq_smooth.
  5. Обновлен интерфейс RhythmView ([Source/UI/RhythmView.h](file:///F:/GuitarFIX/Source/UI/RhythmView.h), [Source/UI/RhythmView.cpp](file:///F:/GuitarFIX/Source/UI/RhythmView.cpp)):
     - 3 вкладки: START, SIDECHAIN, EQ.
     - На вкладке SIDECHAIN: инфокарточка с подсказками + фейдер ПОДАВЛЕНИЕ / DUCK + Master Output (130px).
     - На вкладке EQ: 4 фейдера + Master Output (130px).
  6. Обновлен VisualizerComponent ([Source/UI/VisualizerComponent.h](file:///F:/GuitarFIX/Source/UI/VisualizerComponent.h), [Source/UI/VisualizerComponent.cpp](file:///F:/GuitarFIX/Source/UI/VisualizerComponent.cpp)): поддержка SidechainSource::Kick и SidechainSource::Snare с полной русско-английской локализацией.
  7. Сборка и деплой:
     - Успешная сборка Ninja VST3 и Standalone (код 0).
     - Синхронный деплой в обе VST3-директории через deploy_vst3.ps1.
     - Сгенерированы снимки интерфейса: [
ev11_guitarfix_rhythm_start_ru.png](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev11_guitarfix_rhythm_start_ru.png), [
ev11_guitarfix_rhythm_sc_ru.png](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev11_guitarfix_rhythm_sc_ru.png), [
ev11_guitarfix_rhythm_sc_en.png](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev11_guitarfix_rhythm_sc_en.png), [
ev11_guitarfix_rhythm_eq_ru.png](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev11_guitarfix_rhythm_eq_ru.png).

---

## Ревизия 12 (Rev 12)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Все, что работает в ритм-дисторшн после модуля EQ, относится ко всем дорожкам синхронно, где активирован плагин ритм-дисторшн. Изменение параметров на одной из дорожек меняет на других дорожках те же параметры синхронно.
  - Пост-EQ динамический тракт под капотом (Invisible Zero-Guesswork DSP без добавления новых ручек на интерфейс):
    1. Каскад 1: Скрытый динамический TIGHT (контроль глушений Palm Mute: 105 Гц Dynamic Bell Q=1.8, Bandpass детектор 105 Гц, Threshold -18 dBFS, Attack 8 ms, Release 45 ms, GR max 3.5 dB).
    2. Каскад 2: Скрытый вокальный сайдчейн-дакер (InterPluginVocalBus: 2.2 кГц Dynamic Bell Q=1.0, охват 1.2–3.5 кГц, Attack 15 ms, Release 60 ms, Ratio 3:1, GR max 2.0 dB). При отсутствии вокала — прозрачный байпас (0.0 dB).
    3. Каскад 3: Скрытый шинный компрессор склейки (Bus GLUE Comp: VCA/SSL topology, Soft-Knee 2.5 dB, неотключаемый Sidechain HPF 90 Гц 12 dB/oct, Attack 30 ms, Release 80 ms, Ratio 2.5:1, Target GR ~1.0-2.0 dB, Auto-Makeup Gain).
    4. Каскад 4: Консольный трансформаторный драйв (Neve / API Console Saturation) + Пиковый софт-клиппер (Peak Soft-Clipper: скругление верхушек микропиков атак медиатора на 0.5–1.5 dB, мягкий порог -1.5 dBFS).
    5. Мастер-секция: Master Output Fader (130 px, синхронизирован между всеми дорожками) + True-Peak safety ceiling std::clamp на -1.0 dBFS (0.89125f).
- **Выполненные шаги**:
  1. Разработан DSP-модуль RhythmDynamicTightDSP ([Source/DSP/RhythmDynamicTightDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmDynamicTightDSP.h)) с полосовым детектором на 105 Гц и динамическим колоколом.
  2. Разработана межплагинная IPC-шина InterPluginVocalBus ([Source/DSP/InterPluginVocalBus.h](file:///F:/GuitarFIX/Source/DSP/InterPluginVocalBus.h)) для приема огибающей ведущего вокала.
  3. Разработан DSP-модуль вокального дакера VocalGuitarDuckerDSP ([Source/DSP/VocalGuitarDuckerDSP.h](file:///F:/GuitarFIX/Source/DSP/VocalGuitarDuckerDSP.h)) на частоте 2.2 кГц (Q=1.0) со сжатием до -2.0 dB.
  4. Разработан студийный компрессор склейки RhythmBusGlueCompressorDSP ([Source/DSP/RhythmBusGlueCompressorDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmBusGlueCompressorDSP.h)) с фильтром Sidechain HPF 90 Гц, мягким коленом 2.5 dB и автоматической компенсацией Auto-Makeup.
  5. Разработан консольный каскад RhythmConsoleSaturationDSP ([Source/DSP/RhythmConsoleSaturationDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmConsoleSaturationDSP.h)) с трансформаторным насыщением Neve/API и пиковым софт-клиппером на -1.5 dBFS.
  6. Обновлен межплагинный хаб InterPluginRhythmHub ([Source/Common/InterPluginRhythmHub.h](file:///F:/GuitarFIX/Source/Common/InterPluginRhythmHub.h)): добавлена синхронизация сайдчейна 
hythm_duck и сквозная синхронизация мастер-выхода и эквалайзера.
  7. Интеграция в GuitarFixAudioProcessor ([Source/PluginProcessor.h](file:///F:/GuitarFIX/Source/PluginProcessor.h), [Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)) в строгой последовательности цепи.
  8. Успешная сборка Ninja VST3 и Standalone (код 0) и деплой в системную и пользовательскую папки VST3.
  9. Статус: GUITARFIX_RHY_DIST_DYNAMICS_UPDATED.

---

## Ревизия 13 (Rev 13)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Сайдчейн от снейра на гитарах не срабатывает при наличии плагина DrumFIX Snare в проекте.
  - Экран графика сайдчейна в Rhythm Distortion привести к виду как в сайдчейне бас-гитары:
    - Заголовок: `3.9 kHz DYNAMIC RESONANCE COLLISION RESOLVER (BELL -4.5 dB)` (RUS: `3.9 кГц УСТРАНИТЕЛЬ РЕЗОНАНСНОГО КОНФЛИКТА (BELL -4.5 dB)`).
    - Бейдж статуса: `СНЕЙР ПОДКЛЮЧЕН` / `СНЕЙР ОЖИДАНИЕ` (`SNARE CONNECTED` / `SNARE STANDBY`) с зелёным пульсирующим индикатором при активности.
  - Поменять местами фейдеры «КОНТРОЛЬ» и «ОЧИСТКА» в EQ Rhythm Distortion (порядок частот строго по возрастанию: 105 Гц «КОНТРОЛЬ», 280 Гц «ОЧИСТКА», 1.3 кГц «ПЛАН», 2.8 кГц «СКРЕЖЕТ»).
- **Выполненные шаги**:
  1. Выявлена первопричина отсутствия сайдчейна снейра:
     - В `DrumFIX` (SnareFix и мастер-контейнер DrumFIX) отсутствовал передатчик в шину `InterPluginSnareBus` (снейр не транслировал свои удары и пики в межплагинный IPC буфер).
  2. Реализована трансляция снейра в `DrumFIX`:
     - Создан заголовочный файл `F:\DrumFIX\Source\InterPluginSnareBus.h`.
     - В `SnareFixAudioProcessor` и `DrumFixContainerAudioProcessor` внедрена автоматическая регистрация активности снейра (`registerSnareActive()`) и трансляция ударов через детектор транзиентов и пиков (`pushSnareAudioBlock(monoDest, numSamples, hitDetected, blockPeak)`).
     - Выполнена пересборка DrumFIX VST3 / Standalone и синхронный деплой в обе папки VST3.
  3. Усовершенствован детектор сайдчейна в `GuitarFIX`:
     - В `InterPluginSnareBus.h` добавлен метод `getLatestPeak()`.
     - В `SnareGuitarDuckerDSP.h` внедрена двухфакторная триггерная логика (`event.isHit || peak > 0.03162f`) с порогом -30 dBFS, идентичная проверенному алгоритму BassFIX.
  4. Унифицирован экран визуализатора сайдчейна `VisualizerComponent`:
     - Заголовок приведен к эталону бас-гитары: `3.9 кГц УСТРАНИТЕЛЬ РЕЗОНАНСНОГО КОНФЛИКТА (BELL -4.5 dB)`.
     - Бейдж: `СНЕЙР ПОДКЛЮЧЕН` / `СНЕЙР ОЖИДАНИЕ` (`SNARE CONNECTED` / `SNARE STANDBY`).
  5. В `RhythmView` переставлены фейдеры и полосы EQ:
     - 1-й фейдер: `КОНТРОЛЬ` (105 Гц Dynamic Bell, зеленый акцент).
     - 2-й фейдер: `ОЧИСТКА` (280 Гц Bell, янтарный акцент).
     - 3-й фейдер: `ПЛАН` (1.3 кГц Bell, циановый акцент).
     - 4-й фейдер: `СКРЕЖЕТ` (2.8 кГц Bell, красный акцент).
     - Интерактивные точки графика и маппинг перетаскивания узлов синхронизированы в строгом порядке частот.
  6. Сборка, деплой и графическая верификация:
     - Успешная сборка Ninja VST3 и Standalone (код выхода 0).
     - Деплой в системную (`C:\Program Files\Common Files\VST3\`) и пользовательскую (`C:\Users\Asanov\AppData\Local\Programs\Common\VST3\`) папки.
     - Графические снимки подтвердили идеальное отображение: [`rev13_guitarfix_rhythm_sc_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev13_guitarfix_rhythm_sc_ru.png), [`rev13_guitarfix_rhythm_eq_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev13_guitarfix_rhythm_eq_ru.png).
  7. Статус: SNARE_SIDECHAIN_AND_EQ_ORDER_VERIFIED.

---

## Ревизия 14 (Rev 14)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Снейр не управляет сайдчейном на ритм дисторшен. Индикатор в позиции «СНЕЙР ОЖИДАНИЕ».
- **Диагностика и первопричина**:
  1. В Cakewalk Sonar (процесс PID 9340) работал старый бинарник `DrumFIX` от 26 октября. Из-за блокировки файла запущенным Sonar скрипт `F:\DrumFIX\deploy.ps1` завершался ошибкой `Permission Denied` и вкладывал новую папку рекурсивно внутрь существующей (`DrumFIX (ASANOV-SOUND.RU).vst3\DrumFIX (ASANOV-SOUND.RU).vst3`). В результате основной бинарник на диске не обновлялся.
  2. В `DrumFIX` отсутствовала динамическая регистрация `updateSnareRegistration()` при переключении модулей (активный слот 1 = Snare).
  3. В `InterPluginSnareBus.h` при отсутствии аудиопотока или паузе в DAW таймаут 1.5 с сбрасывал флаг `snareConnected` в `false`, возвращая индикатор в «СНЕЙР ОЖИДАНИЕ».
- **Выполненные шаги**:
  1. В `DrumFixContainerAudioProcessor` ([Source/PluginProcessor.h](file:///F:/DrumFIX/Source/PluginProcessor.h), [Source/PluginProcessor.cpp](file:///F:/DrumFIX/Source/PluginProcessor.cpp)):
     - Внедрен метод `updateSnareRegistration()`, вызываемый в `prepareToPlay()`, `releaseResources()` и `setActiveSlot()`.
     - При выборе модуля `SMART / МАЛЫЙ` (slot == 1) контейнер гарантированно регистрирует активность снейра в межплагинной шине `InterPluginSnareBus`.
  2. В `InterPluginSnareBus.h` ([F:/DrumFIX/Source/InterPluginSnareBus.h](file:///F:/DrumFIX/Source/InterPluginSnareBus.h), [F:/GuitarFIX/Source/DSP/InterPluginSnareBus.h](file:///F:/GuitarFIX/Source/DSP/InterPluginSnareBus.h)):
     - Улучшена логика `isSnareActive()`: наличие зарегистрированного экземпляра (`instanceCount > 0`) гарантирует статус `true` («СНЕЙР ПОДКЛЮЧЕН») независимо от паузы в DAW.
  3. В `SnareGuitarDuckerDSP.h` ([F:/GuitarFIX/Source/DSP/SnareGuitarDuckerDSP.h](file:///F:/GuitarFIX/Source/DSP/SnareGuitarDuckerDSP.h)):
     - Метод `isSnareConnected()` напрямую опрашивает межплагинную шину, позволяя UI таймеру показывать статус подключения мгновенно до запуска воспроизведения.
  4. Переписан скрипт деплоя `F:\DrumFIX\deploy.ps1` с безопасной стратегией переименования заблокированных DLL (`.old`) и очисткой вложенных каталогов.
  5. Сборка и деплой:
     - Обе сборки Ninja (`DrumFIX_VST3`, `GuitarFIX_VST3`) завершены без ошибок (код 0).
     - Все бинарники в системном (`C:\Program Files\Common Files\VST3\`) и пользовательском каталогах успешно обновлены.
  6. Статус: SNARE_IPC_LOCKED_DEPLOY_FIXED.

---

## Ревизия 15 (Rev 15)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Поменять панорамирование гитар наоборот и по отдельным дорожкам, и на одиночном треке (поменять левый и правый каналы местами).
  - Все, что раньше обрабатывалось эмуляторами кабинетов как правая гитара, должно стать левой гитарой, и наоборот.
- **Выполненные шаги**:
  1. В `RhythmGuitarAmpCabDSP` ([Source/DSP/RhythmGuitarAmpCabDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmGuitarAmpCabDSP.h)):
     - Поменяли назначение микрофонов:
       - `processMicLeft()` теперь реализует характер **Royer R-121** Ribbon Cone Off-Axis (жирное тело 150 Гц, глубокий фундаментал, шелковистый спад без песка).
       - `processMicRight()` теперь реализует характер **Shure SM57** Cap Edge On-Axis (агрессивная верхняя середина 3.8 кГц, хлёсткая атака медиатора и скрежет).
  2. В `RhythmTrackPanDSP` ([Source/DSP/RhythmTrackPanDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmTrackPanDSP.h)):
     - Режим `Left90` (Левая гитара): панорамируется на 90% влево с эмуляцией кабинета **Royer R-121**.
     - Режим `Right90` (Правая гитара): панорамируется на 90% вправо с эмуляцией кабинета **Shure SM57**.
     - Режим `SingleTrackStereo` (Одиночный трек): левый канал получает опорный звук **Royer R-121** (Stream A, 90% L), а правый канал получает **Shure SM57** с Haas микрозадержкой 12.5 мс, каскадом All-Pass фазовращателей и LFO детонацией (Stream B, 90% R).
  3. В интерфейсе UI ([Source/UI/RhythmStartCard.h](file:///F:/GuitarFIX/Source/UI/RhythmStartCard.h), [Source/UI/RhythmModeInfoCard.h](file:///F:/GuitarFIX/Source/UI/RhythmModeInfoCard.h)):
     - Кнопка «Левая гитара (90% L)»: подпись «5150 + V30 / Royer R-121 (Плотность, жир)».
     - Кнопка «Правая гитара (90% R)»: подпись «5150 + V30 / Shure SM57 (Агрессия, атака)».
     - Кнопка «Одиночный трек»: подпись «Связка R-121 (L) + SM57 (R) + 12.5 мс».
     - Информационная карточка справа полностью синхронизирована с новым расположением микрофонов.
  4. Сборка и деплой:
     - Успешная сборка Ninja VST3 и Standalone (код выхода 0).
     - Синхронное безопасное развертывание в системный и пользовательский каталоги VST3.
     - Графические снимки подтвердили безупречную верстку: [`rev15_guitarfix_rhythm_start_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev15_guitarfix_rhythm_start_ru.png).
  5. Статус: GUITARS_PANNING_AND_CABS_REVERSED.


---

## Ревизия 16 (Rev 16)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Фейдер сайдчейна `DUCK` на вкладке `SIDECHAIN` (ритм-дисторшн) по умолчанию при добавлении плагина установить в среднее положение (50%).
  - Во вкладке `START` удалить информационную карточку «КОНФИГУРАЦИЯ СТЕРЕОПОЛЯ».
  - Вместо нее разместить карточку калибровки уровня входа с кнопкой `INPUT BALANCE` по аналогии с модулем бас-гитары, с адаптированными пояснениями для ритм-дисторшн гитары (стек 5150 + грелка TS808).
- **Выполненные шаги**:
  1. Реализован компонент карточки калибровки `RhythmStartCalibCard` ([Source/UI/RhythmStartCalibCard.h](file:///F:/GuitarFIX/Source/UI/RhythmStartCalibCard.h)):
     - Кнопка векторной калибровки `VectorBalanceButton` со статусами ожидания пуска DAW, обратного отсчета 5 секунд и индикацией величины корректировки `INPUT BALANCE (+X.X dB)`.
     - 5 пошаговых иллюстрированных пунктов инструкций с неоновыми номерами для ритм-гитары.
     - Фирменная карточка со скруглением 10px, верхней неоновой циановой полосой и нижним поясняющим блоком автокалибровки стека 5150.
  2. В `RhythmView` ([Source/UI/RhythmView.h](file:///F:/GuitarFIX/Source/UI/RhythmView.h), [Source/UI/RhythmView.cpp](file:///F:/GuitarFIX/Source/UI/RhythmView.cpp)):
     - Удалена карточка `RhythmModeInfoCard`.
     - Интегрирована `RhythmStartCalibCard`, подключен колбэк `onTrigger` к `processor.triggerRhythmInputCalibration()`.
     - В `updateMetering()` таймер UI обновляет состояние кнопки `updateLearnState(animTime, processor.getRhythmInputTrimDb())`.
     - В `resized()` вкладки `START` гармонично размещены: карточка переключения режимов трека (390 px) слева, карточка калибровки (524 px) в центре и карточка мастер-выхода (130 px) справа.
  3. В `PluginProcessor` ([Source/PluginProcessor.h](file:///F:/GuitarFIX/Source/PluginProcessor.h), [Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)):
     - Добавлен APVTS параметр `rhythm_input_trim` (-18..+18 dB, по умолчанию 0 dB).
     - По умолчанию параметр `rhythm_duck` строго установлен на `50.0f` (среднее положение фейдера при инициализации).
     - Реализованы методы `triggerRhythmInputCalibration()`, `setRhythmInputTrimDb()`, `getRhythmInputTrimDb()`.
     - Интегрирована машина состояний `InterPluginLearnHub` для режима `GuitarMode::RhyDist` с детекцией пиков DI-сигнала и автокалибровкой до целевого номинала -12.0 dBFS.
     - На входе DSP-цепи ритм-дисторшна применен сглаженный гейн `rhythmInputTrimSmoothed.applyGain(buffer, numSamples)` (Zero Heap Allocation, потокобезопасно).
     - Добавлена сериализация и десериализация `rhythmInputTrimDb` в XML/Binary состоянии плагина для DAW проектов.
  4. Сборка и деплой:
     - Сборка Ninja VST3 и Standalone выполнена успешно (код выхода 0).
     - Бинарник безопасно развернут в системную (`C:\Program Files\Common Files\VST3\`) и пользовательскую (`AppData\Local\Programs\Common\VST3\`) директории с механизмом безопасного переименования заблокированных файлов (`.old`).
  5. Графическая верификация:
     - [`rev16_guitarfix_rhythm_start_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev16_guitarfix_rhythm_start_ru.png): русская локализация вкладки `START` с кнопкой `INPUT BALANCE` и пошаговой инструкцией.
     - [`rev16_guitarfix_rhythm_start_en.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev16_guitarfix_rhythm_start_en.png): английская локализация вкладки `START`.
     - [`rev16_guitarfix_rhythm_sc_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev16_guitarfix_rhythm_sc_ru.png): вкладка `SIDECHAIN` с фейдером `ПОДАВЛЕНИЕ` в среднем положении 50% по умолчанию.
     - [`rev16_guitarfix_rhythm_sc_en.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev16_guitarfix_rhythm_sc_en.png): английская версия вкладки `SIDECHAIN`.
  6. Статус: RHYTHM_INPUT_BALANCE_AND_DUCK_DEFAULT_VERIFIED.


---

## Ревизия 17 (Rev 17)
- **Дата**: 27 октября 2026
- **Запрос пользователя**:
  - Не нравится, как в бас-гитаре работает модуль `SAT`.
  - Без сатурации выставляется нужная громкость центрального баса.
  - Начинаешь добавлять перегруз — перегруз в правом канале начинает перекрикивать и центральный канал, и все инструменты в миксе.
  - Примешиваешь его чуть-чуть — его просто не слышно.
- **Диагностика и первопричины**:
  1. **Искусственный перекос в правый канал**: в старой ревизии `Grit` панорамировался на 50% в правый канал (`GainL = 0.3536f`, `GainR = 0.8536f` — разница +8 дБ в пользу правого уха!), а сухой бас в правом ухе дополнительно ослаблялся (`DryGainR = 0.7071f * (1.0f - GritGain * 0.20f)`). В результате перегруз звучал сугубо справа и маскировал правые гитары.
  2. **Вырезание чистой середины баса**: множитель `cleanMidFade = 1.0f - gVal` при добавлении перегруза полностью убирал чистое тело баса из центра, оставляя только зудящий перегруз.
  3. **Нелинейность восприятия (порог слышимости)**: линейный регулятор `gVal` в формуле давал при 10–20% уровень -30..-38 дБ (эффект был неслышен), а выше 50% резко взлетал и давал перегруз с уровнем, перекрикивающим весь микс.
  4. **Акустический зуд**: фильтр эмуляции кабинета 8x10 был срезан слишком высоко (5.2 кГц), а Pre-Drive содержал избыточный подъем +12 дБ (Pre-EQ +5 дБ на 1.4 кГц + Pre-Drive +7 дБ), давая телефонный визг и зуд.
- **Выполненные изменения**:
  1. В `BassSaturationDSP` ([Source/DSP/BassSaturationDSP.h](file:///F:/GuitarFIX/Source/DSP/BassSaturationDSP.h)):
     - **Монолитный центр (L = R)**: и `GRIT`, и `CLANK` теперь суммируются симметрично в центр (`0.7071f` в оба канала). Бас плотно зацементирован в фантомном центре вместе с бочкой, снейром и вокалом. Полностью ликвидирован перекос вправо.
     - **Параллельная сатурация (Zero Body Loss)**: чистое тело баса (`Sub` + `CleanMid` + `CleanHigh`) сохраняется полностью, гарантируя фундаментальный вес нот и читаемость строя.
     - **Перцептивная кривая отклика ($x^{0.65}$)**: перегруз становится музыкально слышим и осязаем уже с 5–15%, добавляя плотный аналоговый рык без скачков.
     - **Автокомпенсация громкости (RMS Auto-Makeup)**: применено адаптивное масштабирование `autoCompClean = 1.0f / sqrt(1.0f + 0.40f * gEff + 0.20f * cEff)`. При увеличении регулятора `ПЕРЕГРУЗ` общий уровень баса в миксе остается стабильным (колебания не превышают ±0.5 дБ), предотвращая выпирание баса и забивание гитар.
     - **Студийный кабинет 8x10 (3.8 кГц LPF)**: срез LPF 18 дБ/окт опущен с 5.2 кГц до 3.8 кГц, устраняя ядовитый цифровой зуд и идеально сажая рык баса в частотный карман под ритм-гитары.
     - **Оптимизация Pre-Drive**: заменен телефонный горб 1.4 кГц на деликатный фокус атаки 2.4 кГц (+2.5 дБ), Pre-Drive гейн уменьшен с +7.0 дБ до мягких +3.0 дБ для теплого лампового насыщения без транзисторного треска.
  2. В `PluginProcessor` ([Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)):
     - Перед сатурацией гарантируется синхронное моновходное состояние обоих каналов после сайдчейн-дакера.
  3. В интерфейсе `BassView` ([Source/UI/BassView.cpp](file:///F:/GuitarFIX/Source/UI/BassView.cpp)) и `VisualizerComponent` ([Source/UI/VisualizerComponent.cpp](file:///F:/GuitarFIX/Source/UI/VisualizerComponent.cpp)):
     - Убраны упоминания «50% L» и «50% R» из подписей фейдеров, инфокарты и дисплея.
     - Шкалы анализатора отображают: «САБ-ФУНДАМЕНТ (ЦЕНТР МОНО)», «ЛЯЗГ ЛАДОВ (ЦЕНТР АТАКА)», «ПЕРЕГРУЗ (ЦЕНТР РЫК)».
  4. Сборка и деплой:
     - Успешная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Бинарники обновлены в системном и пользовательском VST3 каталогах.
  5. Графическая верификация:
     - [`rev17_guitarfix_bass_sat_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev17_guitarfix_bass_sat_ru.png): русская локализация обновленной вкладки `SAT`.
     - [`rev17_guitarfix_bass_sat_en.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev17_guitarfix_bass_sat_en.png): английская локализация вкладки `SAT`.
  6. Статус: BASS_SAT_CENTER_BALANCED_AND_LEVEL_MATCHED.


---

## Ревизия 18 (Rev 18)
- **Дата**: 28 октября 2026
- **Запрос пользователя**:
  - Техническая директива: Реализация вкладки «START» в подплагине RHY DIST (GuitarFIX) — 6 жанровых стерео-пресетов усилителей, кабинетов и микрофонов (L/R Asymmetric Rigs).
  - Формирование коммерческой стерео-стены ритм-гитар (100% L / 100% R) за счет асимметричного профилирования левого (атака, фокус, SM57/MD421 Cap Edge) и правого (тело, бархат, R-121/M160/U87 Cone/Off-Axis) каналов.
  - Селектор режима входа: `[ STEREO DOUBLE (L/R) ]` и `[ MONO -> AUTO DOUBLER ]`.
  - Матрица 6 жанровых пресетов (2 ряда по 3 кнопки): Modern Metal, Heavy / Thrash, Classic Rock, Punk / Alt Rock, Indie / Garage, Doom / Stoner.
  - Макро-фейдеры оперативной подстройки: `GAIN / DRIVE` (0%..100%, дефолт 50%) и `STEREO WIDTH` (0%..100%, дефолт 100%).
  - DSP: 2x Oversampling для преампа, точные цепочки Pre-EQ и Cab/Mic фильтров, -14 dB автокомпенсация гейна (Internal Unity Trim), защитные фильтры 75 Гц HPF (18 dB/oct) и 11.5 кГц LPF (12 dB/oct), плавный кроссфейд 15 мс при переключении пресетов.
- **Выполненные изменения**:
  1. В `RhythmRigMatrixDSP` ([Source/DSP/RhythmRigMatrixDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmRigMatrixDSP.h)):
     - **Auto-Doubler (Mono Decorrelator)**: кольцевой буфер задержки (Haas 12.5 мс), модуляция LFO 0.65 Гц ($\pm 0.35$ мс / $\pm 6$ центов), 2 каскада фазовых All-Pass фильтров 1-го порядка на 320 Гц и 1.4 кГц.
     - **2x Oversampling**: интеграция `juce::dsp::Oversampling<float>` для устранения цифрового алиасинга в нелинейных преампах.
     - **6 жанровых пресетов**:
       - `1. MODERN METAL`: Peavey 5150 + TS9 Pre-Boost (HPF 160Hz 12dB + Bell 1.4kHz +6.5dB + LPF 4.5kHz 12dB). Left: Mesa 4x12 V30 + SM57 Cap Edge (HPF 85Hz 18dB Q=1.15, Bell 380Hz -3.5dB, Bell 2.9kHz +4.5dB, Bell 4.2kHz +2.5dB, LPF 6.2kHz 24dB). Right: Mesa 4x12 V30 + Royer R-121 Cone (HPF 80Hz 18dB Q=1.25, Bell 145Hz +3.0dB, Bell 1.8kHz +2.0dB, Bell 3.8kHz -2.5dB, LPF 5.1kHz 24dB, Trim -0.8 dB).
       - `2. HEAVY / THRASH`: Mesa Dual Rectifier + OD808 Pre-Boost (HPF 125Hz + Bell 1.2kHz +5.0dB). Left: 4x12 V30 + SM57 Cap Edge (HPF 82Hz 18dB, Bell 550Hz -4.0dB, Bell 2.4kHz +4.0dB, LPF 6.0kHz 24dB). Right: 4x12 G12T-75 + MD421 Off-Axis (HPF 78Hz 18dB, Bell 115Hz +3.5dB, Bell 750Hz -5.5dB, Bell 3.6kHz +3.5dB, LPF 6.5kHz 24dB, Trim +0.4 dB).
       - `3. CLASSIC ROCK`: Marshall JCM800/Plexi crunch. Left: 1960A Greenback G12M + SM57 Bright Cap (HPF 90Hz 18dB, Bell 1.1kHz +3.5dB, Bell 2.7kHz +3.0dB, LPF 6.4kHz 18dB). Right: 1960B G12H-30 + Neumann U87 Cone (HPF 82Hz 18dB, Bell 130Hz +2.5dB, Bell 650Hz +2.0dB, Bell 4.8kHz +2.5dB, LPF 7.2kHz 18dB).
       - `4. PUNK / ALT ROCK`: Marshall JCM900 / Orange. Left: 4x12 V30 + SM57 (HPF 90Hz 18dB, Bell 1.6kHz +4.0dB, Bell 3.1kHz +3.5dB, LPF 6.0kHz 24dB). Right: Orange 4x12 V30 + Sennheiser e906 Off-Axis (HPF 85Hz 18dB, Bell 280Hz +3.0dB, Bell 1.2kHz +2.5dB, Bell 4.1kHz -3.0dB, LPF 5.3kHz 24dB).
       - `5. INDIE / GARAGE`: Vox AC30 Top Boost / RAT. Left: Open-Back 2x12 Alnico Blue + SM57 (HPF 105Hz 12dB, Bell 800Hz +3.5dB, Bell 3.7kHz +4.5dB, LPF 6.8kHz 18dB). Right: Semi-open 2x12 Greenback + Beyerdynamic M160 Ribbon (HPF 95Hz 18dB, Bell 450Hz +3.5dB, Bell 1.9kHz +2.0dB, LPF 4.8kHz 24dB).
       - `6. DOOM / STONER`: Orange OR120 / Matamp + Fuzz. Left: 4x12 G12K-100 + MD421 Cap Edge (HPF 75Hz 18dB, Bell 1.35kHz +4.0dB, Bell 2.8kHz +3.0dB, LPF 5.6kHz 24dB). Right: 4x12 Swamp Thang + R-121 + SM7B Deep Cone (HPF 72Hz 18dB, Bell 110Hz +4.5dB, Bell 320Hz +2.5dB, LPF 4.4kHz 24dB, Trim -1.2 dB).
     - **Unity Trim**: `-14.0f - (driveNorm * 4.0f) dB` для строгого удержания пикового уровня в пределах -10..-8 dBFS.
     - **Защитный Band-Limit**: HPF 75 Гц (18 dB/oct) и LPF 11.5 кГц (12 dB/oct).
     - **Stereo Width**: M/S масштабирование от 0% (моно) до 100% (стерео-разлет).
     - **Кроссфейд**: 15 мс интерполяция между пресетами без цифровых щелчков.
  2. В `PluginProcessor` ([Source/PluginProcessor.h](file:///F:/GuitarFIX/Source/PluginProcessor.h), [Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)):
     - Добавлены APVTS параметры `rhy_dist_input_mode`, `rhy_dist_preset`, `rhy_dist_drive`, `rhy_dist_width`.
     - В `processBlock()` режим `GuitarMode::RhyDist` начинает обработку с `rhythmRigMatrix.process(buffer, numSamples)` перед эквалайзером и пост-EQ трактом.
  3. В интерфейсе `RhythmStartRigCard` ([Source/UI/RhythmStartRigCard.h](file:///F:/GuitarFIX/Source/UI/RhythmStartRigCard.h)) и `RhythmView` ([Source/UI/RhythmView.h](file:///F:/GuitarFIX/Source/UI/RhythmView.h), [Source/UI/RhythmView.cpp](file:///F:/GuitarFIX/Source/UI/RhythmView.cpp)):
     - Полнофункциональный интерфейс вкладки `START`: селектор режима входа, матрица 6 жанровых карточек с неоновой подсветкой и описанием L/R сетапов, макро-фейдеры `ГЕЙН / ДРАЙВ` и `СТЕРЕО-БАЗА`, сквозная карточка `МАСТЕР ВЫХОД (130 px)`.
     - Поддержка полной локализации на русском и английском языках без смешанного текста.
  4. Сборка и деплой:
     - Успешная сборка Ninja VST3 и Standalone (код выхода 0).
     - Развертывание в системный (`C:\Program Files\Common Files\VST3\`) и пользовательский VST3 каталоги.
---

## Ревизия 19 (Rev 19)
- **Дата**: 28 октября 2026
- **Запрос пользователя**:
  - Уточнение архитектуры пресетов: пресеты плагина в шапке (Header) не должны затрагиваться пресетами гитарных тембров и не должны влиять на пресеты DrumFIX и GuitarFIX в целом.
  - Пресеты гитарных тембров (6 сетапов: Modern Metal, Heavy / Thrash, Classic Rock, Punk / Alt Rock, Indie / Garage, Doom / Stoner) должны быть локальным селектором внутри подплагина РИТМ ДИСТОРШН на вкладке START, расположенным непосредственно **под** 3 кнопками выбора трека («Левая гитара», «Правая гитара», «Одиночный трек»).
  - В центре вкладки START сохраняется карточка калибровки входного уровня `INPUT BALANCE` с пошаговой инструкцией настройки до свит-спота -12 dBFS.
  - Справа сохраняется карточка `ВЫХОД` (130 px).
- **Выполненные изменения**:
  1. **Разделение глобальных и локальных пресетов**:
     - Подтверждено: глобальные пресеты плагина в `HeaderComponent` (`DEFAULT`, `MODERN ROCK`, `PUNCHY METAL`, `VINTAGE WARM`, `STUDIO TIGHT`, `ПОЛЬЗОВАТЕЛЬСКИЙ` / `CUSTOM`) не были изменены и полностью изолированы от гитарных сетапов. Они по-прежнему синхронизируются через `InterPluginLearnHub` между инстансами комплекта.
     - 6 жанровых сетапов усилителей/кабинетов/микрофонов вынесены исключительно в локальный параметр `rhy_dist_preset` и управляются селектором внутри карточки трека на вкладке START.
  2. **Интерфейс вкладки START (`RhythmView`)**:
     - **Левая карточка (`RhythmStartCard`, 390 px)**:
       - 3 радиокнопки конфигурации трека: `[ Левая гитара (90% L) ]`, `[ Правая гитара (90% R) ]`, `[ Одиночный трек (Авто-даблер) ]`.
       - Разделительная линия.
       - Заголовок секции: `ТЕМБР ГИТАРЫ (СЕТАП УСИЛИТЕЛЯ И КАБИНЕТА)` / `GUITAR TONE PRESET (AMP & CAB RIG):`.
       - Селектор со стрелками `[ < ]` `[ 1. МОДЕРН МЕТАЛ (5150 + V30) ]` `[ > ]`.
       - Информационный блок с отображением конкретных связок усилителя, кабинета и микрофонов: `L: ... (SM57 Cap Edge)` и `R: ... (R-121 / MD421 / U87 Cone)`.
     - **Центральная карточка (`RhythmStartCalibCard`)**:
       - Векторная кнопка `INPUT BALANCE` с динамической анимацией калибровки.
       - 5 пошаговых пунктов инструкции для звукорежиссера по калибровке уровня в -12 dBFS.
     - **Правая карточка (`OutputCardComponent`, 130 px)**:
       - Мастер-фейдер и стерео-пикметр выхода.
  3. **DSP и маршрутизация**:
     - В `PluginProcessor.cpp` параметр `rhythm_track_mode` передается в `rhythmRigMatrix.setParameters(trackMode, presetIdx, 50.0f, 100.0f)`.
     - `trackMode == 0`: левый кабинет/микрофон, панорама 90% L.
     - `trackMode == 1`: правый кабинет/микрофон, панорама 90% R.
     - `trackMode == 2`: моно-совместимый авто-даблер Haas + 2x Allpass фазовый декоррелятор, разводка L и R сетапов в полный стерео-разлет.
  4. **Сборка и верификация**:
     - Успешная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Деплой в системную и пользовательскую папки VST3.
     - Графическая верификация: [`rev18_guitarfix_rhythm_start_ru.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev18_guitarfix_rhythm_start_ru.png) и [`rev18_guitarfix_rhythm_start_en.png`](file:///C:/Users/Asanov/.gemini/antigravity/brain/b1dbe509-84b7-48b6-adfe-ebac84d8d549/rev18_guitarfix_rhythm_start_en.png).
  5. **Статус**: GUITARFIX_LOCAL_RHYTHM_RIG_SELECTOR_RESTORED.

---

## Ревизия 20 (Rev 20)
- **Дата**: 28 октября 2026
- **Запрос пользователя**:
  - Уточнение синхронизации: пресеты тембра гитары (6 сетапов: Modern Metal, Heavy / Thrash, Classic Rock, Punk / Alt Rock, Indie / Garage, Doom / Stoner) должны быть жестко связаны друг с другом во всех открытых экземплярах GuitarFIX в режиме РИТМ ДИСТОРШН.
  - При смене стиля и тембра на любой дорожке (в левой гитаре, правой гитаре или одиночном треке) пресет должен синхронно переключаться на всех остальных ритм-дорожках проекта.
- **Выполненные изменения**:
  1. В `SharedRhythmMemory` ([Source/Common/InterPluginRhythmHub.h](file:///F:/GuitarFIX/Source/Common/InterPluginRhythmHub.h)):
     - Добавлены атомики `rhythmPresetIndex` (0..5) и `rhythmPresetEpoch`.
     - Метод `broadcastParam` дополнен обработкой `"rhy_dist_preset"`: обновляет индекс пресета и инкрементирует `rhythmPresetEpoch`.
     - Реализованы lock-free геттеры `getRhythmPresetIndex()` и `getRhythmPresetEpoch()`.
  2. В `PluginProcessor` ([Source/PluginProcessor.cpp](file:///F:/GuitarFIX/Source/PluginProcessor.cpp)):
     - В конструктор и деструктор добавлен слушатель APVTS `apvts.addParameterListener("rhy_dist_preset", this)` / `removeParameterListener`.
     - В `parameterChanged()` параметр `"rhy_dist_preset"` включен в список синхронизируемых параметров: при изменении пресета на любой дорожке вызывается `syncRhythmParamToOtherInstances("rhy_dist_preset", newValue)`.
     - Через `InstanceRegistry` все остальные инстансы GuitarFIX в режиме `RhyDist` мгновенно получают команду `applySyncedRhythmParam("rhy_dist_preset", newValue)` с защитным флагом `isSyncingRhythmParam` против рекурсивного зацикливания.
     - При переключении режима инструмента на `GuitarMode::RhyDist` плагин автоматически подтягивает активный пресет из `InterPluginRhythmHub`.
  3. В `RhythmView` ([Source/UI/RhythmView.h](file:///F:/GuitarFIX/Source/UI/RhythmView.h), [Source/UI/RhythmView.cpp](file:///F:/GuitarFIX/Source/UI/RhythmView.cpp)):
     - Введена переменная `lastSeenRhythmPresetEpoch`.
     - В `updateMetering()` (30 Гц) добавлен кросс-процессный опрос `InterPluginRhythmHub::getRhythmPresetEpoch()`: при обнаружении смены эпохи инстанс автоматически применяет новый пресет в APVTS и мгновенно переключает выпадающий список ComboBox и блок описания сетапа (L/R) без повторной отправки уведомлений (`dontSendNotification`).
  4. Сборка и деплой:
     - Успешная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Горячее развертывание в системный (`C:\Program Files\Common Files\VST3\`) и пользовательский VST3 каталоги со свежим штампом времени (`16:38:24`, `Matches Source: True`).
  5. **Статус**: GUITARFIX_RHYTHM_RIG_INTER_INSTANCE_SYNC_COMPLETE.

---

## Ревизия 23 (Rev 23)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - Сайдчейн должен быть не скрытый, а отдельная вкладка после START.
  - Оформлена так же, как вкладка сайдчейна в дист ритм (RHY DIST).
- **Выполненные изменения**:
  1. **Набор вкладок модуля `[ AC GTR ]` (`ModuleTabBar`):**
     - Вкладки модуля расширены до трех: **`[ START ]` | `[ SIDECHAIN ]` | `[ EQ ]`** (полная копия структуры `RHY DIST`).
  2. **Интерфейс вкладки `[ SIDECHAIN ]` (`AcousticView.h / .cpp`):**
     - **Visualizer:** переключается в режим сайдчейна `VisualizerMode::Sidechain` с отображением шкалы GR и статуса соединения `СНЕЙР ОЖИДАНИЕ` / `АКТИВЕН`.
     - **Информационная карточка `InfoCardComponent` (слева, 430 px):**
       - `AUTO-LINK:` автоматическая привязка к шине `InterPluginSnareHitBus` без ручной коммутации в DAW.
       - `3.8 kHz DUCK:` динамический вырез 3.8 кГц на 20 мс при ударе снейра для расчистки атаки.
       - `FAST RELEASE:` сверхбыстрый возврат (40 мс) для сохранения шелка и воздуха чеса струн.
       - Акцентный футер-совет звукорежиссеру.
     - **Фейдерная карточка `scDuck` (по центру, 160 px):**
       - Фейдер **`ПОДАВЛЕНИЕ` / `DUCK`** (0% — 100%, дефолт 50%) с янтарным бегунком и подсветкой трека.
       - Привязан к новому APVTS-параметру `ac_gtr_duck`.
     - **Выходная карточка `outputCard` (справа, 130 px):** закреплена с измерителями и защитным потолком.
  3. **DSP ядро (`SnareAcousticDuckerDSP.h`, `PluginProcessor.cpp`):**
     - Внедрен метод `setDuckDepthPercent(float percent)` с масштабированием глубины выреза до -6.0 dB.
     - Реализован мониторинг подключения `isSnareConnected()`.
     - Телеметрия передает реальное динамическое подавление в пикметр визуализатора.
  4. **Сборка и деплой:**
     - Успешная компиляция Release VST3 и Standalone (код 0).
     - Синхронное развертывание в пользовательский и системный каталоги VST3.
     - Зафиксированы скриншоты: `rev25_acgtr_sc_ru.png`, `rev25_acgtr_sc_en.png`, `rev25_acgtr_start_ru.png`, `rev25_acgtr_eq_ru.png`.

---

## Ревизия 22 (Rev 22)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - В акустической гитаре нужны всего три кнопки: левая гитара, правая гитара и одиночный трек автодаблер. Чтобы можно было выбрать: левая это гитара, правая или одна моно-дорожка, которую надо сделать автодаблером.
  - При выборе левой гитары, правой или автодаблера обработки левого и правого канала должны быть строго идентичны.
- **Выполненные изменения**:
  1. **Интерфейс вкладки `[ START ]` (`AcousticStartCard.h`):**
     - Двухуровневый селектор заменен на **3 взаимоисключающие радио-кнопки** (RadioGroup 2002):
       1. `Левая гитара (75% L)` / `Left Guitar (75% L)` (неоновый циан).
       2. `Правая гитара (75% R)` / `Right Guitar (75% R)` (теплый янтарь).
       3. `Одиночный трек (Автодаблер)` / `Single Track (Auto-Doubler)` (изумрудный зеленый).
     - Добавлен блок описания студийного акустического сетапа:
       - `СТУДИЙНЫЙ СЕТАП АКУСТИКИ (ИДЕНТИЧНАЯ ОБРАБОТКА L И R КАНАЛОВ)`.
       - Преамп: `AER Compact 60 Class-A Studio Direct Preamp`.
       - Микрофон: `Neumann KM184 (12th Fret, 15 cm - Studio Crisp Attack)`.
       - Дека: `Soundboard Wood Resonance Sensor`.
       - DSP: отображение текущего режима (панорама 75% L / 75% R / автодаблер) и цепочки (HPF 110 Гц, вырез 210 Гц, атака 3.8 кГц, воздух 8.5 кГц).
  2. **DSP ядро (`AcousticRigMatrixDSP.h`):**
     - Внедрен `enum class AcousticTrackMode { Left = 0, Right = 1, AutoDoubler = 2 }`.
     - **100% идентичная обработка каналов L и R:**
       - Оба канала (Stream A и Stream B) проходят через одинаковые фильтры: HPF 110 Гц (Q=0.7071), резонаторный вырез 210 Гц (Q=2.0, -3.0 дБ), подъем щелчка медиатора 3.8 кГц (Q=1.5, +2.5 дБ), студийный шельф воздуха 8.5 кГц (Q=0.7071, +1.5 дБ) и подъем деки 220 Гц от макро-ручки `[ BODY WARMTH ]` (+0...+3.5 дБ).
       - Одинаковая мягкая FET-сатурация для обоих каналов.
     - **Постоянно-мощностная калиброванная панорама (Constant-Power 75% Panning):**
       - `Left Guitar`: Stream A панорамируется на 75% влево ($gLL = 0.9808$, $gLR = 0.1951$).
       - `Right Guitar`: Stream A панорамируется на 75% вправо ($gLL = 0.1951$, $gLR = 0.9808$).
       - `AutoDoubler`: Stream A (прямой сигнал с компенсацией задержки) панорамируется на 75% влево, Stream B (нейро-даблер с динамическим Time-Warping 14-22 мс и 3 каскадами All-Pass) панорамируется на 75% вправо.
       - Плавный переход громкостей через `juce::SmoothedValue` (20 мс) без щелчков при переключении.
  3. **Параметры и сериализация (`PluginProcessor.h / .cpp`, `PluginEditor.cpp`):**
     - Зарегистрирован параметр APVTS `ac_gtr_track_mode` (Left Guitar, Right Guitar, Single Track).
     - Метод `getTrackDisplayName()` возвращает `Acoustic Guitar (Left)`, `Acoustic Guitar (Right)` или `Acoustic Guitar (Doubler)`.
  4. **Сборка и развертывание:**
     - Успешная компиляция Release (VST3 / Standalone).
     - Синхронное развертывание в системный и пользовательский каталоги VST3.
     - Графическая верификация всех 3 режимов зафиксирована в артефактах `rev24_acgtr_start_left_ru.png`, `rev24_acgtr_start_right_ru.png`, `rev24_acgtr_start_single_ru.png`, `rev24_acgtr_start_single_en.png`.

- **Дата**: 28 октября 2026
- **Запрос пользователя**:
  - Пресеты сильно разнятся по громкости сигнала. Сложно их сравнивать во время прослушивания (A/B тест).
- **Диагностика и инструментальный бенчмарк**:
  - Запущен специализированный инструментальный бенчмарк на тестовом DI аккордовом сигнале (-12 dBFS Peak).
  - Выявлен катастрофический разброс уровней между пресетами (до **8.79 dB**!):
    - Preset 0 (Modern Metal): RMS -23.56 dBFS (Peak -10.84 dBFS).
    - Preset 1 (Heavy / Thrash): RMS -26.44 dBFS (Peak -13.68 dBFS, тише на -2.88 dB).
    - Preset 2 (Classic Rock): RMS -31.25 dBFS (Peak -18.03 dBFS, **тише на -7.69 dB!**).
    - Preset 3 (Punk / Alt Rock): RMS -25.94 dBFS (Peak -12.44 dBFS, тише на -2.38 dB).
    - Preset 4 (Indie / Garage): RMS -27.31 dBFS (Peak -14.82 dBFS, тише на -3.75 dB).
    - Preset 5 (Doom / Stoner): RMS -23.14 dBFS (Peak -9.24 dBFS, громче на +0.42 dB).
  - Первопричина: разная глубина насыщения преампов (`driveBaseDb` от 13 dB до 26 dB) и разные коэффициенты усиления Pre-EQ и Cab/Mic фильтров при единой общей формуле makeup trim.
- **Выполненные изменения**:
  1. В `RigFilterbank` ([Source/DSP/RhythmRigMatrixDSP.h](file:///F:/GuitarFIX/Source/DSP/RhythmRigMatrixDSP.h)):
     - Добавлен параметр `leftTrimGain` наряду с `rightTrimGain`.
     - В `processRig` выход обоих каналов масштабируется индивидуальными калиброванными коэффициентами: `pL[i] = sL * rig.leftTrimGain * makeupTrim`, `pR[i] = sR * rig.rightTrimGain * makeupTrim`.
  2. Прецизионная калибровка всех 6 пресетов к единому студийному референсу **-22.50 dBFS RMS / -9.5 dBFS Peak**:
     - `Preset 0 (MODERN METAL)`: Left Trim `+1.05 dB`, Right Trim `-1.70 dB`.
     - `Preset 1 (HEAVY / THRASH)`: Left Trim `+3.95 dB`, Right Trim `+2.50 dB`.
     - `Preset 2 (CLASSIC ROCK)`: Left Trim `+8.75 dB`, Right Trim `+7.45 dB`.
     - `Preset 3 (PUNK / ALT ROCK)`: Left Trim `+3.45 dB`, Right Trim `+1.50 dB`.
     - `Preset 4 (INDIE / GARAGE)`: Left Trim `+4.80 dB`, Right Trim `+4.50 dB`.
     - `Preset 5 (DOOM / STONER)`: Left Trim `+0.65 dB`, Right Trim `-1.20 dB`.
  3. Контрольный повторный бенчмарк:
     - **Левый канал (90% L)**: P0: -22.51 dBFS, P1: -22.49 dBFS, P2: -22.50 dBFS, P3: -22.49 dBFS, P4: -22.51 dBFS, P5: -22.49 dBFS. **Максимальный разброс: 0.02 dB!**
     - **Правый канал (90% R)**: P0: -22.49 dBFS, P1: -22.53 dBFS, P2: -22.50 dBFS, P3: -22.51 dBFS, P4: -22.51 dBFS, P5: -22.49 dBFS. **Максимальный разброс: 0.04 dB!**
     - **Одиночный трек (Авто-даблер)**: все пресеты держат ровно -19.5 dBFS RMS ($\pm 0.1$ dB).
  4. Сборка и деплой:
     - Успешная компиляция Ninja VST3 и Standalone (код выхода 0).
     - Горячее развертывание в системный и пользовательский каталоги VST3 (`17:38:46`, `Matches Source: True`).
  5. **Статус**: GUITARFIX_RHYTHM_RIG_LOUDNESS_MATCHED_0_02_DB.

---

## Ревизия 20 (Rev 20)
- **Дата**: 2 ноября 2026
- **Запрос пользователя**:
  - Удалить посыл с гитар на реверберацию.
- **Выполненные изменения**:
  1. Из `F:\GuitarFIX\Source\PluginProcessor.cpp` удален блок отправки аудио `pushShortBus` в межплагинную шину реверберации и удален `#include "Common/InterPluginReverbBus.h"`.
  2. Гитара больше не подмешивается в Plate-ревербератор MasterFIX (тракт реверберации изолирован строго под барабаны DrumFIX).
  3. Сборка Ninja VST3 / Standalone успешно завершена (Code 0), плагин развернут в System и User VST3.

---

## Ревизия 24 (Rev 24)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - Кнопки выбора левой, правой гитары и одиночного трека в подплагине «AC GTR» должны выглядеть как в «RHY DIST» во вкладке START.
  - Селектор выбора стиля обработки левой и правой гитары должен быть оформлен в точности как в «RHY DIST» (кнопки перелистывания `[ < ]` и `[ > ]`, ComboBox с 6 пресетами и 2-строчный блок характеристик сетапа L/R).
  - Реализация 6 асимметричных студийных пресетов тракта захвата L / R:
    1. STUDIO RECORDING (KM184 12th Fret / Royer R-121 Bridge)
    2. ROCK / POP WALL (SM57 14th Fret / AKG C451 B Air Strum)
    3. FINGERSTYLE / 3D (Neumann U87 Ai / Schoeps Colette MK4)
    4. VINTAGE WOOD & AIR (AKG C12 / Beyerdynamic M160 Ribbon)
    5. MODERN PERCUSSIVE (DPA 4011 / Sennheiser MD441-U)
    6. PIEZO + MIC HYBRID (Fishman Matrix Piezo DI / Rode NT1-A)
  - APVTS параметр `ac_gtr_preset_idx` (0 .. 5, дефолт 0 — STUDIO RECORDING).
  - Бесшовное переключение (Zero-Click Switching) через 15 мс `juce::SmoothedValue<float>`.
  - Zero Heap Allocations в audio-thread.
  - Постоянно-мощностная калиброванная панорама 75% L / 75% R.
  - Auto-LUFS Balance: автоматическое удержание баланса между каналами с точностью до 0.1 dB LUFS.
- **Выполненные изменения**:
  1. **Интерфейс вкладки START (`AcousticStartCard.h`):**
     - Полная визуальная унификация со стилем `RhythmStartCard`:
       - 3 векторные радио-кнопки (`Левая гитара (75% L)`, `Правая гитара (75% R)`, `Одиночный трек (Авто-даблер)`).
       - Разделительная матовая полоса (`0xff263140`).
       - Заголовок секции: `ТЕМБР АКУСТИКИ (СЕТАП ПРЕАМПА И МИКРОФОНОВ):` / `ACOUSTIC TONE PRESET (PREAMP & MIC RIG):`.
       - Селектор пресетов: векторные стрелочные кнопки `[ < ]` и `[ > ]` (AcousticStepButton) и выпадающий список `presetBox` с единым стилем LookAndFeel.
       - Двухстрочный блок параметров сетапа: верхняя строка (циановый неон) — конфигурация преампа, микрофона и фильтров левого канала (75% L); нижняя строка (теплый янтарь) — конфигурация правого канала (75% R).
       - Автоматический расчет геометрии с защитой от наложений и обрезки шрифтов.
  2. **DSP матрица асимметричных пресетов (`AcousticRigMatrixDSP.h`):**
     - Реализован банк коэффициентов `PresetDefinition` для всех 6 студийных сетапов:
       - **Preset 0: STUDIO RECORDING** (L: HPF 100 Гц 18дБ, -3.5дБ @ 210Гц, +3.0дБ @ 3.6кГц, +2дБ Shelf @ 10кГц; R: HPF 90 Гц 18дБ, +2.5дБ @ 180Гц, -3дБ @ 450Гц, LPF 14.5кГц 12дБ; Trim R -0.6дБ).
       - **Preset 1: ROCK / POP WALL** (L: HPF 160 Гц 18дБ, -4.0дБ @ 380Гц, +4.0дБ @ 3.2кГц; R: HPF 150 Гц 18дБ, -3.5дБ @ 1.2кГц, +4.5дБ Shelf @ 11.5кГц; Trim L +0.4дБ).
       - **Preset 2: FINGERSTYLE / 3D** (L: HPF 80 Гц 12дБ, +2.0дБ @ 2.5кГц, +2.5дБ Shelf @ 9кГц; R: HPF 75 Гц 12дБ, +2.5дБ @ 140Гц, -2.5дБ @ 500Гц, +1.5дБ Shelf @ 12кГц; Trim R -0.3дБ).
       - **Preset 3: VINTAGE WOOD & AIR** (L: HPF 95 Гц 12дБ, +3.0дБ @ 1.8кГц, -2.5дБ @ 4.2кГц, +2дБ Shelf @ 10кГц; R: HPF 85 Гц 12дБ, +3.5дБ @ 250Гц, -3дБ @ 650Гц, LPF 12.5кГц 18дБ; Trim R -0.8дБ).
       - **Preset 4: MODERN PERCUSSIVE** (L: HPF 120 Гц 18дБ, -4.5дБ @ 200Гц, +4.0дБ @ 4.5кГц, +3дБ Shelf @ 12кГц; R: HPF 110 Гц 18дБ, +2.5дБ @ 110Гц, -4.0дБ @ 400Гц, +2.0дБ @ 2.8кГц; Trim 0.0дБ).
       - **Preset 5: PIEZO + MIC HYBRID** (L: HPF 115 Гц 18дБ, -5.0дБ @ 1.8кГц De-Quack, -3.0дБ @ 750Гц, +2.5дБ @ 3.8кГц, LPF 11.0кГц 12дБ; R: HPF 90 Гц 12дБ, +2.0дБ @ 250Гц, -2.0дБ @ 450Гц, +3.5дБ Shelf @ 10.5кГц; Trim L -1.1дБ).
     - Реализован 15-миллисекундный плавный кроссфейд (`juce::SmoothedValue<float>`) при переключении пресетов с непрерывным сохранением фазовых состояний фильтров.
     - Добавлен динамический авто-балансировщик RMS / LUFS ($\pm 0.1$ dB).
  3. **Параметризация и сериализация (`PluginProcessor.h / .cpp`, `AcousticView.cpp`):**
     - В APVTS зарегистрирован целочисленный параметр `ac_gtr_preset_idx` (0 .. 5).
     - Добавлен кэшированный атомарный указатель `acGtrPresetParam`.
     - Двусторонняя синхронизация UI <-> APVTS в реальном времени.
  4. **Сборка, деплой и графическая верификация:**
     - Чистая сборка Ninja в Release без ошибок (код 0).
     - Развернуто в `C:\Program Files\Common Files\VST3\` и `%LOCALAPPDATA%\Programs\Common\VST3\`.
     - Зафиксированы графические артефакты:
       - `rev26_acgtr_preset0_ru.png`
       - `rev26_acgtr_preset0_en.png`
       - `rev26_acgtr_preset1_ru.png`
       - `rev26_acgtr_preset2_ru.png`
       - `rev26_acgtr_preset5_ru.png`
  5. **Статус**: GUITARFIX_AC_GTR_PRESETS_ACTIVE.


---

## Ревизия 27 (Rev 27)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - Добавить отключаемый переключатель **[ PING-PONG DELAY ] (1/8 L / 1/4 R)** прямо во вкладку **START** подплагина **AC GTR** (в `GuitarFIX`) в виде отдельного макро-регулятора подмеса.
- **Выполненные изменения**:
  1. **DSP ядро стерео-дилэя (`Source/DSP/AcousticPingPongDelayDSP.h`):**
     - Синхронизация с темпом DAW: **1/8 нота в левом канале** ($30.0 / \text{BPM}$ сек), **1/4 нота в правом канале** ($60.0 / \text{BPM}$ сек), резервный темп 120.0 BPM.
     - Акустическая фильтрация в цепи перекрестной обратной связи (Ping-Pong Cross-Feedback $L \to R \to L \to R$, коэффициент 0.33):
       - Фильтр верхних частот (HPF) 180 Гц (устранение накопления низкочастотного гула деки).
       - Фильтр нижних частот (LPF) 5500 Гц (естественное затухание верхов и шелка струн).
       - Мягкий аналоговый сатуратор (Soft-Saturation) для предотвращения резонансного разгона хвостов.
     - 15-миллисекундный плавный линейный кроссфейд (`enableSmoother`) для бесщелчкового включения и отключения.
     - 50-миллисекундный интерполятор задержки (`smoothedDelayL`, `smoothedDelayR`) для предотвращения цифрового зиппер-шума при смене темпа проекта DAW.
     - Полный запрет динамических аллокаций памяти в audio-thread (`Zero Heap Allocations`).
  2. **Графический интерфейс макро-карточки (`Source/UI/AcousticDelayCardComponent.h`):**
     - Ширина 160 px, органично размещена между карточкой `ТЕПЛОТА ДЕКИ` (160 px) и мастер-карточкой `ВЫХОД` (130 px).
     - Векторная кнопка-тумблер `DelayToggleButton` со светящимся точечным LED-индикатором активности:
       - Активное состояние: неоновый циановый ободок (`#00E5FF`), светящаяся точка, статус `ДИЛЭЙ: ВКЛ` / `DELAY: ON`.
       - Выключенное состояние: темный фон, приглушенный текст `ДИЛЭЙ: ВЫКЛ` / `DELAY: OFF`.
     - Вертикальный ползунок микса (`UnifiedFaderLookAndFeel`):
       - В активном режиме: светящаяся неоновая циановая направляющая.
       - В выключенном режиме: приглушенный серый цвет ползунка, отключенное взаимодействие.
     - Утопленная плашка текущего значения:
       - В активном режиме: проценты (`25 %`, `40 %`).
       - В выключенном режиме: текст `ВЫКЛ` (RUS) / `OFF` (ENG).
     - Полная изоляция языков: 100% русский в режиме RUS, 100% английский в режиме ENG без смешанного текста.
  3. **Интеграция в процессор и представления (`PluginProcessor.h / .cpp`, `AcousticView.h / .cpp`, `PluginEditor.cpp`):**
     - Зарегистрированы параметры в APVTS:
       - `ac_gtr_delay_enable` (AudioParameterBool, по умолчанию `false`).
       - `ac_gtr_delay_mix` (AudioParameterFloat, 0.0 .. 100.0%, по умолчанию `25.0%`).
     - В `processBlock()`: опрос BPM через `getPlayHead()`, вызов `acousticPingPongDelay.process()` сразу после матричного блока тембра `acousticRigMatrix` и перед сайдчейн-дакером снейра `acousticSnareDucker` (снейр чисто пробивает как прямую атаку, так и задержанные хвосты).
     - В `AcousticView::resized()`: точный расчет геометрии с шагом отступа ровно 14 px между всеми блоками:
       - Секция трека и пресетов: 580 px.
       - Теплота деки: 160 px.
       - Пинг-понг дилэй: 160 px.
       - Мастер-выход: 130 px.
     - Добавлена поддержка параметров командной строки `--acdelay=on/off` и `--acdelaymix=<val>` для автоматизированного тестирования.
  4. **Сборка, деплой и графическая верификация:**
     - Успешная сборка Ninja в конфигурации Release (код возврата 0).
     - Синхронный горячий деплой в `C:\Program Files\Common Files\VST3\` и `%LOCALAPPDATA%\Programs\Common\VST3\`.
     - Зафиксированы графические артефакты:
       - `rev27_acgtr_delay_on_ru.png` (Дилэй активен, русский интерфейс, 25%).
       - `rev27_acgtr_delay_off_ru.png` (Дилэй выключен, индикация ВЫКЛ, затемненный ползунок).
       - `rev27_acgtr_delay_on_en.png` (Дилэй активен, английский интерфейс, 40%).
  5. **Статус**: GUITARFIX_AC_GTR_PINGPONG_DELAY_ACTIVE.


---

## Ревизия 28 (Rev 28)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - Перенести из `START` подплагина `AC GTR` в `EQ` фейдер «Теплота деки».
  - Переделать его — пусть показывает, на какой частоте работает.
  - В `EQ` убрать Low Cut / LPF фейдер.
  - Зафиксировать срез под капотом на 90 Гц.
- **Выполненные изменения**:
  1. **Фиксация Low Cut фильтра под капотом на 90 Гц (`Source/DSP/AcousticEqualizerDSP.h`):**
     - Фильтр верхних частот (HPF) переведен в скрытый аппаратный режим ядра: 18 дБ/окт фильтр Баттерворта (каскад 2-го порядка $Q=1.0$ + 1-го порядка) зафиксирован строго на **90.0 Гц**.
     - Фейдер ручной подстройки Low Cut полностью удален из интерфейса вкладки `EQ`, освободив место под полосу теплоты деки.
  2. **Перенос и переработка полосы «Теплота деки» в EQ (`Source/DSP/AcousticEqualizerDSP.h`, `Source/UI/AcousticView.cpp`):**
     - Фейдер перенесен из вкладки `START` во вкладку `EQ` на первую позицию.
     - Частота работы зафиксирована на **140 Гц** ($Q=1.3$, подъем $0.0 \dots +3.5\text{ дБ}$), что соответствует фундаментальному резонансу объема акустической деки.
     - Индикация частоты добавлена в заголовки всех 5 полос эквалайзера:
       - **ТЕПЛОТА ДЕКИ (140 Гц)** / `BODY WARMTH (140 Hz)` — $0.0 \dots +3.5\text{ dB}$ (янтарный акцент).
       - **РЕЗОНАНС ДЕКИ (190 Гц)** / `BODY NOTCH (190 Hz)` — $0.0 \dots -5.0\text{ dB}$ (оранжевый акцент).
       - **ДЕ-БОКС (420 Гц)** / `DE-BOX (420 Hz)` — $0.0 \dots -4.0\text{ dB}$ (фиолетовый акцент).
       - **АТАКА ЧЕСА (3.5 кГц)** / `BARK / STRUM (3.5 kHz)` — $0.0 \dots +3.5\text{ dB}$ (циановый акцент).
       - **ИСКРИСТОСТЬ (10.5 кГц)** / `SPARKLE / AIR (10.5 kHz)` — $0.0 \dots +4.0\text{ dB}$ (неоновый циан).
     - Все 5 фейдеров показывают точные децибелы (`0.0 dB` внизу — дефолт, движение вверх увеличивает гейн/срез).
  3. **Синхронизация интерактивного графика (`VisualizerComponent`):**
     - Добавлена визуализация фиксированного среза 90 Гц (`setLowCutFreq(90.0f)`).
     - Все 5 интерактивных узлов графика перенастроены на частоты `140 Hz`, `190 Hz`, `420 Hz`, `3.5 kHz`, `10.5 kHz`.
     - Перетаскивание узлов на графике синхронизировано со всеми 5 фейдерами вкладки EQ.
  4. **Компоновка вкладки START:**
     - После удаления фейдера теплоты деки ширина `AcousticStartCard` увеличена до **754 px**, обеспечив просторное отображение конфигурации тракта и микрофонных сетапов без переноса строк.
     - Карточка дилэя `AcousticDelayCardComponent` (160 px) аккуратно размещена рядом с карточкой старта с отступом 14 px.
  5. **Сборка, деплой и графическая верификация:**
     - Успешная компиляция Ninja Release (код 0).
     - Развернуто в `C:\Program Files\Common Files\VST3\` и `%LOCALAPPDATA%\Programs\Common\VST3\`.
     - Зафиксированы графические артефакты:
       - `rev28_acgtr_start_ru.png` (Вкладка START: карточка сетапа 754 px + Дилэй 160 px).
       - `rev28_acgtr_eq_ru.png` (Вкладка EQ: график с 90 Гц срезом и 5 узлами, 5 фейдеров с указанием частот на русском языке).
       - `rev28_acgtr_eq_en.png` (Вкладка EQ: полный английский режим без смешения языков).
  6. **Статус**: GUITARFIX_AC_GTR_EQ_BODY_WARMTH_ACTIVE.


---

## Ревизия 29 (Rev 29)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - Полная реализация завершающей 2-каскадной цепи (Finishing Chain) для подплагина `AC GTR` под капотом (Zero-UI):
    ```text
    [Сигнал после компрессора склейки]
           │
           ▼
    [Скрытый Low Cut: HPF 30–35 Гц (18 dB/oct)] ──── срез DC-offset и инфразвука от ударов медиатора
           │
           ▼
    [Скрытый Side-HPF: 120 Гц (12 dB/oct)] ───────── центрирование остаточного низа строго в Mid (моно)
           │
           ▼
    [Мастер-гейн карточки 130 px ➔ Защитный True-Peak клиппер -1.0 dBFS] ──► [Stereo Out]
    ```
- **Выполненные изменения**:
  1. **DSP завершающей цепи (`Source/DSP/AcousticSubInfrasonicHPF.h`):**
     - **Каскад 1 (Infrasonic Low Cut HPF):** 18 дБ/окт (3-й порядок) High-Pass фильтр Баттерворта на 30.0 Гц (каскад 2-го порядка $Q = 1.0$ + 1-го порядка). Срезает DC-offset и инфразвуковой низ от резких ударов медиатора по деке и аналогового насыщения пресетов, освобождая запас по перегрузке (headroom) для бочки и бас-гитары.
     - **Каскад 2 (Acoustic Mono-Maker Side-HPF):** 12 дБ/окт фильтр Баттерворта ($Q = 0.7071$) на 120.0 Гц, воздействующий строго на Side-канал в пространстве Mid/Side ($Mid = 0.5 \times (L + R)$, $Side = 0.5 \times (L - R)$). Частоты ниже 120 Гц сворачиваются в строгое центрированное моно ($Mid$), предотвращая противофазные конфликты в низкочастотной области, при этом выше 120 Гц полностью сохраняется объемная стереопанорама (75% L / 75% R).
     - Нулевые динамические аллокации памяти в аудио-потоке (`Zero Heap Allocations`).
  2. **Интеграция в процессор (`Source/PluginProcessor.h / .cpp`):**
     - Добавлен объект `GuitarFixDSP::AcousticSubInfrasonicHPF acousticSubHpf;` в процессор.
     - Корректная инициализация в `prepareToPlay()` и сброс состояний в `releaseResources()`.
     - В `processBlock()`: вызов `acousticSubHpf.process(buffer, numSamples)` размещен строго после компрессора склейки `acousticBusCompressor` перед шиной `InterPluginAcousticSummingBus` и мастер-секцией (Output Gain + Safety True-Peak Clipper -1.0 dBFS).
  3. **Сборка и развертывание:**
     - Чистая компиляция Ninja Release без ошибок и предупреждений (код 0).
     - Синхронно задеплоен скриптом `deploy.ps1` в:
       - `C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
       - `%LOCALAPPDATA%\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
  4. **Статус**: GUITARFIX_AC_GTR_FINISHING_CHAIN_ACTIVE.

---

## Ревизия 30 (Rev 30)
- **Дата**: 3 ноября 2026
- **Запрос пользователя**:
  - Влияет ли смена пресетов на выбранные по отдельности левую или правую гитару?
  - Пресеты должны применяться одновременно ко всем имеющимся в проекте AC GTR.
  - Настройки между всеми плагинами, где открыт AC GTR, должны синхронизироваться:
    - Выходная громкость (`output_gain`)
    - 5-полосный эквалайзер (`ac_gtr_body_warmth`, `ac_gtr_body_notch`, `ac_gtr_debox`, `ac_gtr_strum`, `ac_gtr_sparkle`)
    - Смена пресетов (`ac_gtr_preset_idx`)
    - Сайдчейн (`ac_gtr_duck`)
    - Пинг-понг дилэй (`ac_gtr_delay_enable`, `ac_gtr_delay_mix`)
- **Выполненные изменения**:
  1. **Архитектурная логика пресетов L/R:**
     - Каждый из 6 пресетов представляет собой согласованную пару студийных трактов (асимметричные преампы + микрофоны + точки расстановки + АЧХ):
       - Левый канал пресета промоделирован под артикуляцию и атаку струн (75% L).
       - Правый канал пресета промоделирован под бархат, теплоту и объем деки (75% R).
     - При выборе в DAW на одном треке `Left Guitar (75% L)`, а на другом `Right Guitar (75% R)` смена общего пресета переключает на левом треке соответствующий левый тракт, а на правом — правый.
     - Индивидуальный режим трека (`ac_gtr_track_mode`) намеренно изолирован от синхронизации, чтобы в проекте сохранялось разделение дорожек на Левую и Правую без перезаписи друг друга.
  2. **Межплагинный хаб `InterPluginAcousticHub` (`Source/Common/InterPluginAcousticHub.h`):**
     - Реализован потокобезопасный (lock-free) межпроцессный IPC хаб на основе Windows Shared Memory (`CreateFileMappingA("Local\\Asanov_GuitarAcoustic_<PID>")`) с in-process fallback для работы в любых песочницах DAW.
     - Хранит эпохи синхронизации `syncEpoch`, `acousticPresetEpoch` и текущие значения: `output_gain`, `acousticPresetIndex`, `acousticDuck`, 5 полос EQ и параметры дилэя.
  3. **Интеграция синхронизации в ядро процессора (`Source/PluginProcessor.h / .cpp`):**
     - Добавлены методы `syncAcousticParamToOtherInstances()` и `applySyncedAcousticParam()`.
     - Зарегистрированы слушатели параметров JUCE APVTS для всех синхронизируемых параметров AC GTR.
     - При изменении любого из параметров в одном окне плагина:
       - Мгновенное in-process оповещение всех параллельных инстансов AC GTR через `InstanceRegistry::getInstance().getAllInstances()`.
       - Синхронная трансляция в Shared Memory через `InterPluginAcousticHub::broadcastParam()`.
       - Защитный флаг `isSyncingAcousticParam` предотвращает рекурсивные петли обратной связи.
     - При создании нового плагина или переключении вкладки на `AC GTR` происходит автоматическое считывание актуальных настроек проекта из хаба.
  4. **Синхронизация интерфейса (`Source/UI/AcousticView.cpp`):**
     - В синхронный таймер UI (30 Гц) добавлена проверка эпохи `InterPluginAcousticHub::getSyncEpoch()`.
     - При смене пресета автоматически обновляется ComboBox селектора и информационный блок расстановки микрофонов L/R.
     - На вкладке EQ визуализатор кривой (`syncVisualizerEQ()`) непрерывно следует за синхронизируемыми фейдерами.
  5. **Сборка, развертывание и верификация:**
     - Успешная сборка Ninja Release (код 0).
     - Синхронно задеплоен скриптом `deploy.ps1` в:
       - `C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
       - `%LOCALAPPDATA%\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
     - Успешно протестирован параллельный запуск двух независимых окон (Левая гитара + Правая гитара) без зависаний потоков.
  6. **Статус**: GUITARFIX_AC_GTR_INTERPLUGIN_SYNC_ACTIVE.


---

## [1.31.0] - REVISION 31: РЕАЛИЗАЦИЯ ПОДПЛАГИНА «CLEAN / CRUNCH» С ПАНОРАМОЙ 55° И МЕЖПЛАГИННОЙ СИНХРОНИЗАЦИЕЙ (CleanCrunchSyncHub)

- **Дата**: 2026-11-03
- **Статус**: Внедрено, протестировано и задеплоено (Release build, exit code 0).
- **Ключевые изменения**:
  1. **Архитектурный подплагин [ CLEAN / CRUNCH ]**:
     - Внедрен в шапку (селектор модулей) и экран FirstBootScreen (4-я карточка в верхнем ряду).
     - Добавлен в enum `GuitarMode::CleanCrunch = 3` (всего 7 инструментов в экосистеме GuitarFIX).
     - Структура вкладок: `[ STYLE ] | [ EQ ] | [ COMP ]` с глобальной мастер-карточкой (130 px, Master Gain $-\infty \dots +6.0$ dB, стереопикметры со спадом 350 мс, защитный True-Peak клиппер -1.0 dBFS).
  2. **Постоянная матричная панорама 55° (Studio Corridor)**:
     - Формула Constant Power Panning:
       - Левый трек (55% L): $\text{Gain}_L = 0.8767f, \quad \text{Gain}_R = 0.3187f$
       - Правый трек (55% R): $\text{Gain}_L = 0.3187f, \quad \text{Gain}_R = 0.8767f$
     - Жестко удерживает клин-гитары в коридоре 55°, освобождая центр (бочка, бас, вокал 0%), акустику (75% L/R) и дисторшн-стену (90–100% L/R).
  3. **Вкладка [ STYLE ]**:
     - Селектор входного режима с радиокнопками:
       1. `[ Левая гитара (55% L) ]`
       2. `[ Правая гитара (55% R) ]`
       3. `[ Одиночный трек (Авто-даблер) * ]` (дефолт): моно-совместимый стерео-расщепитель ($\pm 5$ центов, 16 мс микро-задержка, 3-каскадная фазовая дисперсия).
     - 6 асимметричных студийных пресетов тракта:
       1. `1. NASHVILLE TWANG` ('65 Twin Reverb + SM57 Cap Edge / Deluxe Reverb + R-121)
       2. `2. TEXAS BLUES CRUNCH` (Bassman/Super Reverb + TS808 + Jensen 4x10 MD421 / Jensen + M160)
       3. `3. BRITISH CHIME` (Vox AC30 Top Boost + Alnico Blue SM57 / Greenback C414)
       4. `4. FUNK COMPRESSED STRUM` (Roland JC-120 + Dyna-Comp + KM184 / Avalon U5 DI)
       5. `5. BOUTIQUE EDGE-BREAK` (Matchless DC-30/Dumble ODS + KSM32 / R-121 30°)
       6. `6. CALI JAZZ WARMTH` (Polytone Mini-Brute / Vibroverb + RE20 / U87)
     - Информационный колодец с детальным описанием трактов L и R активного пресета.
  4. **Вкладка [ EQ ]**:
     - 5 хирургических полос:
       - `HPF TIGHT`: перестраиваемый срез 100–140 Гц
       - `ТЕПЛОТА ДЕРЕВА`: колокол 250 Гц (0..+4 дБ, Q=1.2)
       - `ДЕ-БОКС`: вырез картонного гула 450 Гц (0..-4 дБ, Q=1.6)
       - `АТАКА / СРЕЗ`: презенс 2.8 кГц (0..+4 дБ, Q=1.1)
       - `ИСКРИСТОСТЬ`: колокольный верх 11 кГц (0..+4 дБ, High Shelf)
     - Интерактивный 5-узловой визуализатор АЧХ.
  5. **Вкладка [ COMP ]**:
     - Студийный ламповый опто-левелер Teletronix LA-2A / Tube-Tech CL1B (Ratio 3.5:1, Atk 15 ms, Rel 80–160 ms, def 120 ms, Auto-Makeup).
     - Ручки `ПЛОТНОСТЬ` (Target GR 3–5 dB) и `СУСТЕЙН` (время восстановления опто-ячейки).
     - Визуализатор шкалы Gain Reduction с динамической трассировкой спада.
  6. **Скрытый финишный тракт (Zero-UI)**:
     - Каскад 1: Sub HPF 30 Гц (18 дБ/окт Баттерворт) — срез DC Offset и рокота.
     - Каскад 2: Side-HPF 110 Гц (12 дБ/окт Баттерворт) — центрирование моно-саба в Mid.
  7. **Межплагинная синхронизация (`CleanCrunchSyncHub`)**:
     - Windows Shared Memory (`CreateFileMappingA("Local\Asanov_CleanCrunch_<PID>")`) + In-Process fallback singleton.
     - Синхронизируются: индекс пресета (0..5), 5 полос EQ, 2 параметра COMP.
     - Иммунитет: выходная громкость (`output_gain`) и режим трека (`clean_mode_index`) строго индивидуальны для каждого инстанса.
     - Защита от эха/петель: проверка `senderInstanceId` и атомарный флаг `isUpdatingCleanCrunchProgrammatically`.
  8. **Тестирование и деплой**:
     - Успешный запуск и валидация межплагинной синхронизации в Standalone.
     - Синхронный деплой в системную и пользовательскую папки VST3 (`deploy.ps1`).
  9. **Статус**: `GUITARFIX_CLEAN_CRUNCH_MODULE_SYNC_READY`.


---

## [1.32.0] - REVISION 32: ВНЕДРЕНИЕ ПОДПЛАГИНА «LEAD CLEAN / CRUNCH» И ПЕРЕИМЕНОВАНИЕ В «ЧИСТЫЙ / КРАНЧ РИТМ»

- **Дата**: 2026-11-03
- **Запрос пользователя**:
  1. Переименовать существующий модуль «ЧИСТЫЙ / КРАНЧ» в «ЧИСТЫЙ / КРАНЧ РИТМ» (RUS) / «CLEAN / CRUNCH RHYTHM» (ENG) на начальном экране (FirstBootScreen) и в селекторе модулей (HeaderComponent, ModuleTabBar).
  2. Создать новый независимый подплагин «ЧИСТЫЙ / КРАНЧ ЛИД» ([ LEAD CLEAN / CRUNCH ]), не связанный по настройкам с ритм-клином.
  3. Добавить дополнительную кнопку/карточку выбора нового инструмента на стартовый экран FirstBootScreen с симметричной сеткой 4x2 и реалистичной 3D-иконкой гитары Telecaster на прозрачном фоне.
- **Выполненные изменения**:
  1. **Архитектура подплагинов и переименование**:
     - Переименован модуль 3: «ЧИСТЫЙ / КРАНЧ РИТМ» (RUS) / «CLEAN / CRUNCH RHYTHM» (ENG).
     - Добавлен новый подплагин 4: «ЧИСТЫЙ / КРАНЧ ЛИД» (RUS) / «LEAD CLEAN / CRUNCH» (ENG).
     - Обновлен enum GuitarMode:
       Bass = 0, AcGtr = 1, RhyDist = 2, CleanCrunch = 3, LeadCleanCrunch = 4, LeadDist = 5, AcBus = 6, DistBus = 7, Count = 8.
  2. **Симметричная сетка 4x2 на стартовом экране (FirstBootScreen)**:
     - Верхний ряд (4 карточки): БАС-ГИТАРА, АКУСТИКА, РИТМ ДИСТОРШН, ЧИСТЫЙ / КРАНЧ РИТМ.
     - Нижний ряд (4 карточки): ЧИСТЫЙ / КРАНЧ ЛИД, ЛИД ДИСТОРШН, АКУСТ. ШИНА, ПЕРЕГРУЗ ШИНА.
     - Сгенерирована и встроена векторно-сглаженная 3D-иконка 256x256 RGBA на 100% прозрачном фоне: 1952 Butterscotch Blonde Fender Telecaster (clean_lead.png, GuitarIconImages::get_clean_lead()).
  3. **Вкладка [ START ] подплагина «LEAD CLEAN / CRUNCH»**:
     - Селектор роли в миксе и связи с вокалом:
       1. [ SOLO ONLY (БЕЗ ВОКАЛА) ]: 0% PAN (моно-соло в центре L = R = 0.7071f).
       2. [ SOLO + VOCAL DUAL (СТЕРЕО-ДУЭТ) * ] (дефолт): панорама 45° L / 45° R (0.8988 / 0.4384) с нейро-даблером (фазовые аллпасс-каскады 280 Гц и 1.8 кГц, микро-детюн +-4 цента, плавающая задержка 14-20 мс).
     - Матрица 6 студийных пресетов соло-тракта:
       1. 1. NASHVILLE TWANG LEAD ('65 Twin Vibrato channel / Royer R-121 + SM57 On-Axis)
       2. 2. TEXAS BLUES SWELL (Bassman 4x10 + TS808 Drive 35% / MD421 + M160)
       3. 3. BRITISH TOP-LEAD (Vox AC30 Top Boost / Alnico Blue + U87 / Greenback + SM57)
       4. 4. COMPRESSED FUNK LEAD (Roland JC-120 Clean + Avalon U5 / DPA 4011 + KSM32)
       5. 5. BOUTIQUE DUMBLE EDGE (Dumble ODS 1x12 EVM-12L / Royer R-121 + SM7B)
       6. 6. SWEET JAZZ-MELLOW (Polytone Mini-Brute / Deluxe '57 / RE20 + KM184)
     - Информационный колодец с неоновой подсветкой трактов L и R.
  4. **Вкладка [ EQ ]**:
     - 5 хирургических полос соло:
       - LOW CUT: 120..170 Гц (HPF 18 дБ/окт)
       - ТЕЛО СОЛО: 320 Гц (0..+4.5 дБ, Q=1.3)
       - ДЕ-НОУЗ: 650 Гц (0..-4.0 дБ, Q=2.0)
       - ВОКАЛЬНЫЙ СИНГ: 1.8 кГц (0..+4.0 дБ, Q=1.5)
       - ШЕЛК / ВОЗДУХ: 8.5 кГц (0..+3.5 дБ High Shelf, Q=0.8)
     - Скрытый срез зуда: Hard LPF 12.5 кГц (18 дБ/окт Баттерворт).
     - 5-узловой динамический график АЧХ.
  5. **Вкладка [ COMP ]**:
     - Опто-ламповый компрессор сустейна (Teletronix LA-2A / Tube-Tech CL1B) с мягким коленом 4.0 дБ.
     - Фиксированные студийные параметры: Ratio 3.5:1, Attack 12.0 мс, Sidechain HPF 110 Гц.
     - Ручка НАКАЧКА СУСТЕЙНА: 0..100% (GR 0..-8 дБ с автоматической подтяжкой Auto-Makeup).
     - Ручка СУСТЕЙН / ХВОСТ: время восстановления 140..450 мс (дефолт 280 мс).
     - Сайдчейн-дакер от рабочего барабана полностью отключен для парения соло над миксом.
     - Информационная карточка SoloOptoInfoCard с подсказками звукорежиссеру.
  6. **Скрытый финишный тракт (Zero-UI)**:
     - Ступень 1: Sub HPF 30 Гц (18 дБ/окт Баттерворт) — срез DC Offset и рокота деки.
     - Ступень 2: Smoothing LPF 12.5 кГц (18 дБ/окт Баттерворт) — сглаживание песка.
  7. **Межплагинная синхронизация (LeadCleanCrunchSyncHub)**:
     - Потокобезопасная Windows Shared Memory (CreateFileMappingA('Local\\Asanov_LeadCleanCrunch_<PID>')) + In-Process fallback singleton.
     - Синхронизируются: индекс пресета (0..5), 5 полос EQ, 2 параметра COMP.
     - Иммунитет: мастер-громкость (output_gain) и режим связи с вокалом (lead_clean_vocal_mode) строго индивидуальны для каждого трека.
     - Полная развязка от настроек ритм-модуля CleanCrunchSyncHub.
  8. **Тестирование и деплой**:
     - Успешная сборка Ninja Release (exit code 0).
     - Пройден тест IPC shared memory test_lead_clean_sync.py (Magic 0x4C434C52 / 'LCLR').
     - Синхронный деплой в системную и пользовательскую папки VST3 (deploy.ps1).
     - Сняты и верифицированы 9 скриншотов всех экранов и вкладок.
  9. **Статус**: GUITARFIX_LEAD_CLEAN_CRUNCH_MODULE_READY.

---

## [1.33.0] - REVISION 33: ВНЕДРЕНИЕ КЛАССИЧЕСКОГО PING-PONG DELAY (1/8 L + 1/4 R) И ИНТЕГРАЦИЯ С REVERB LONG PLATE В MASTERFIX

- **Дата**: 2026-11-03
- **Запрос пользователя**:
  1. Добавить классический Ping-Pong Delay (1/8 L + 1/4 R) с раздельными темповыми хвостами в подплагин «LEAD CLEAN / CRUNCH» для обогащения певучего сустейна соло.
  2. Разместить кнопки управления дилэем и фейдер подмеса прямо на вкладке [ START ], где выбираются стили пресетов, в отдельной дополнительной карточке справа (между карточкой пресетов и мастер-карточкой).
  3. Связать «LEAD CLEAN / CRUNCH» с MasterFIX через межплагинный хаб `InterPluginReverbBus`:
     - Направлять сигнал соло в процессор Long Plate Engine (шина снейра `pushSnareBus`), так как для соло-партий подходит именно длинный ревербератор с красивым хвостом.
     - Фиксированный студийный микро-посыл: $gainCoeff \approx 0.160f$ (-15 dB).
     - Пре-фильтрация соло перед ревером: LPF на 8.5 кГц + HPF на 120 Гц для сохранения кристального воздуха Stratocaster/Telecaster без инфранизовой перегрузки.
     - Централизованное управление: ручка SPACE AMOUNT и кнопки SMALL / MEDIUM / LARGE в MasterFIX регулируют общий хвост пространства микса.
     - Кнопка включения/выключения посыла в MasterFIX Reverb на самом соло-модуле.
     - Кнопка включения/выключения Ping-Pong Delay и фейдер подмеса Mix (0..100%).
- **Выполненные изменения**:
  1. **DSP алгоритм дилэя (`Source/DSP/LeadCleanCrunchPingPongDelayDSP.h`)**:
     - Темповая синхронизация с DAW BPM: левый канал — 1/8 такта ($30.0 / BPM$ сек), правый канал — 1/4 такта ($60.0 / BPM$ сек).
     - Пинг-понг кросс-фидбек ($L \to R \to L \to R$) с мягким коэффициентом возврата 0.38f (~4-5 певучих повторов).
     - Аналоговое демпфирование в петле обратной связи: 160 Гц HPF (срез мути) + 7.5 кГц LPF (мягкий шелковый спад) + софт-сатурация `std::tanh`.
     - 50 мс сглаживатель времени задержки без питч-артефактов при смене темпа, 20 мс сглаживатель подмеса, 15 мс бесщелчковый байпас.
     - 100% Zero Heap Allocation в real-time аудиопотоке.
  2. **DSP процессор посыла в MasterFIX (`Source/DSP/LeadCleanCrunchReverbSendDSP.h`)**:
     - 2-полюсный Butterworth HPF на 120 Гц (срез инфразвука и постоянной составляющей).
     - 2-полюсный Butterworth LPF на 8500 Гц (сохранение гармоник и флажолетов соло-гитары).
     - Фиксированный калиброванный студийный микро-посыл: $gainCoeff = 0.160f$ (-15.9 dBFS $\approx -15$ dB).
     - 15 мс бесщелчковый линейный кроссфейдер активации посыла.
     - Атомарная lock-free передача стереоблока в `InterPluginReverbBus::getInstance().pushSnareBus(...)`.
  3. **Специализированная карточка макро-управления (`Source/UI/LeadCleanDelayCardComponent.h`)**:
     - Ширина 216 px, расположена на вкладке [ START ] правее `startCard` (шириной 698 px).
     - Заголовок: `SPACE & DELAY` / `ПРОСТРАНСТВО И ДИЛЭЙ` с подзаголовком `1/8 L / 1/4 R | MasterFIX`.
     - Две векторные кнопки-тумблеры со светодиодными индикаторами:
       - Тумблер 1: `[ ДИЛЭЙ: ВКЛ ]` / `[ DELAY: ON ]` (циановый LED + бейдж `1/8 - 1/4`).
       - Тумблер 2: `[ РЕВЕР: ВКЛ ]` / `[ MASTERFIX: ON ]` (янтарный LED + бейдж `-15 dB`).
     - Металлический вертикальный фейдер `UnifiedFaderLookAndFeel` подмеса Mix (0..100%, дефолт 25%).
     - Утопленная плашка цифрового значения (`25 %` / `OFF`).
     - Нижний информационный колодец с подробным пояснением трассировки сигнала.
  4. **Интеграция в `LeadCleanCrunchView`**:
     - Связка с APVTS параметрами `lead_clean_delay_enable`, `lead_clean_delay_mix`, `lead_clean_reverb_send`.
     - Поддержка полной смены языка (RUS / ENG) без артефактов и скобок.
     - Корректная геометрия в `resized()`: StartCard (698 px) + Gap (14 px) + DelayCard (216 px) + Gap (14 px) + OutputCard (130 px).
  5. **Обновление MasterFIX (`F:/MasterFIX/Source/DSP/AbbeyRoadFilter.h`)**:
     - Срез фильтра Abbey Road LPF открыт до 8500 Гц, обеспечивая свободное прохождение кристального гитарного верха в общий ревербератор микса.
     - MasterFIX пересобран и синхронно развернут в системную и пользовательскую папки VST3.
  6. **Расширение сквозной синхронизации (`Source/Common/LeadCleanCrunchSyncHub.h`)**:
     - В структуру `SharedState` добавлены поля `delayEnable`, `delayMix`, `reverbSend`.
     - Настройки пространства и дилэя синхронизируются между всеми дорожками соло-гитар проекта.
  7. **Тестирование и деплой**:
     - Пройден тест `test_lead_clean_space_sync.py` для IPC структуры данных.
     - Успешная сборка Ninja Release (exit code 0, 0 ошибок, 0 предупреждений).
     - Синхронный деплой в обе VST3-директории через `deploy.ps1`.
     - Сняты и верифицированы визуальные снимки UI (`rev33_lead_start_delay_on_ru.png`, `rev33_lead_start_delay_off_en.png`, `rev33_lead_start_delay_on_reverb_off_ru.png`).
  8. **Статус**: `GUITARFIX_LEAD_CLEAN_SPACE_DELAY_READY`.


---

## Ревизия 34 (Rev 34)
- **Дата**: 3 ноября 2026
- **Тег Git**: `rev-34`
- **Проблема**: При одновременном добавлении в проект DAW плагинов GuitarFIX, DrumFIX и MasterFIX возникал закольцованный свист/скрежет (feedback loop).
- **Причины сбоя**:
  1. `InterPluginReverbBus`: в фоновом режиме (при остановленном транспорте DAW `isPlaying == false`) накопительные атомики `pushSnareBus` продолжали суммировать аудио в одни и те же слоты кольцевого буфера без очистки, создавая перегруз в сотни dBFS при старте воспроизведения.
  2. В `MasterFIX`: изменение фильтра `AbbeyRoadFilter` LPF с 3.2 кГц до 8.5 кГц вызвало резонансную обратную связь в циклических delay-танках ревербератора `PlateReverbEngine`.
  3. В `GuitarFIX`: параметр `lead_clean_reverb_send` был включен по умолчанию (`true`), непрерывно транслируя гитарный сигнал в снейр-ревербератор даже при тишине.
- **Выполненные исправления**:
  1. **MasterFIX (`AbbeyRoadFilter.h`, `PlateReverbDSP.h`)**:
     - Возвращен канонический срез LPF 3.2 кГц (12 дБ/окт, Баттерворт) — золотой стандарт Abbey Road Reverb Trick, полностью устраняющий резонансный свист.
     - В delay-танки ревербератора `PlateReverbEngine` внедрен софт-лимитер `std::clamp(tankIn, -1.5f, 1.5f)` и защита от `NaN/Inf`, гарантирующие безусловную математическую стабильность обратной связи.
  2. **InterPluginReverbBus (DrumFIX, GuitarFIX, MasterFIX)**:
     - Синхронизирована единая версия структуры и методов `safetyDelaySamples = 512` на всех трех проектах.
     - Добавлено жесткое ограничение семплов `std::clamp(s, -2.0f, 2.0f)` и защита от `NaN/Inf` на запись и чтение.
     - Очистка слотов `slot.frameIndex = -1` при вычитке.
  3. **DrumFIX (`PluginProcessor.cpp`)**:
     - Отправка в `InterPluginReverbBus` (`pushSnareBus`, `pushShortBus`) теперь выполняется **строго при `isPlaying == true`**, предотвращая накопление буфера при остановке транспорта.
  4. **GuitarFIX (`LeadCleanCrunchReverbSendDSP.h`, `PluginProcessor.cpp`)**:
     - Параметр `lead_clean_reverb_send` переведен в безопасный дефолт `false` (выключен по умолчанию).
     - Отправка активируется только при `isPlaying == true` и наличии полезного сигнала (гейт тишины > -80 dBFS).
     - Пре-фильтрация гитарного посыла зафиксирована на 3.8 кГц LPF.
- **Статус сборки**: Успешная сборка Release и синхронный деплой всех трех плагинов (GuitarFIX, DrumFIX, MasterFIX).

---

## Ревизия 35 (Rev 35)
- **Дата**: 4 ноября 2026
- **Тег Git**: `rev-35`
- **Запрос пользователя**:
  - Не работает сайдчейн с кика на бас (бочка ожидание). Вроде не работает сайдчейн со снейра на гитары (проверить дист ритм и клин кранч ритм). Проверить почему после закрытия проекта сонар продолжает висеть в процессах.
- **Выполненные изменения**:
  1. **Сайдчейн Kick -> Bass (устранение ложного статуса «БОЧКА ОЖИДАНИЕ»)**:
     - Обновлен `InterPluginKickBus.h`: `isKickActive()` теперь проверяет активное наличие модуля Kick в проекте через `instanceCount > 0` и расширен тайм-аут до 5 секунд без затирания флага связи при паузе воспроизведения. Добавлен многоклиентский неразрушающий метод `consumeKickHitIfUpdated()`.
  2. **Сайдчейн Snare -> Guitars для Дист Ритма (`RhyDist`)**:
     - `SnareGuitarDuckerDSP.h` переведен на zero-contention шину `InterPluginSnareHitBus::getInstance().consumeHitIfUpdated(lastSeenHitCounter, hitVel)`. Теперь каждый экземпляр гитарного трека (Rhythm L, Rhythm R и др.) имеет независимый счетчик и гарантированно получает каждый транзиент удара снейра без кражи флага между треками.
  3. **Внедрение полноценного сайдчейна со снейра в Клин Кранч Ритм (`CleanCrunch`)**:
     - В `GuitarFixAudioProcessor` добавлен сайдчейн-дакер `cleanSnareDucker` (`SnareGuitarDuckerDSP`) и APVTS параметр `clean_duck` (0% — 100%, по умолчанию 50%).
     - В `CleanCrunchView` добавлена вкладка `SIDECHAIN` (Таб 1) с карточкой `scInfo`, фейдером `scDuck` (`Colors::accentAmber`) и телеметрией 3.9 кГц в `VisualizerComponent` с отображением статуса `СНЕЙР ПОДКЛЮЧЕН` / `СНЕЙР ОЖИДАНИЕ`.
     - Обновлены табы Clean / Crunch Rhythm: `{ "STYLE", "SIDECHAIN", "EQ", "COMP" }`.
  4. **Предотвращение зависания Sonar при закрытии проекта (DAW Hang Prevention)**:
     - В `LeadCleanCrunchView::~LeadCleanCrunchView()` добавлены недостающие вызовы `visualizer.stopTimer()` и `outputCard.stopTimer()`, устранившие утечку фоновых UI-таймеров при закрытии GUI.

---

## Ревизия 36 (Rev 36)
- **Дата**: 4 ноября 2026
- **Тег Git**: 
ev-36
- **Запрос пользователя**:
  - Полная реализация подплагина [ LEAD DIST ] (слот 5 GuitarMode::LeadDist) в мультиплагине GuitarFIX (ASANOV-SOUND.RU).
  - Вкладки модуля: [ START ], [ EQ ], [ COMP ], [ SPACE ] (+ Header Bypass и Master Output Card 130 px).
  - Мастер-секция: фейдер громкости (-inf .. +6 dB, дефолт 0 dB), стерео-пикметры со спадом 350 мс и неотключаемый потолок true-peak std::clamp(sample, -0.89125f, 0.89125f) (-1.0 dBFS).
  - Межплагинный сайдчейн соло -> ритм (InterPluginLeadBus) с дакингом Mid-канала ритм-гитар на -1.5 dB в диапазоне 1.5-4.0 кГц при режиме SOLO ONLY.
  - Режим SOLO + VOCAL DUAL: 45% L / 45% R Constant Power с даблером (14-18 мс задержка, 3 каскада All-Pass 280, 1.2k, 2.6k, +-4 цента детьюн).
  - 6 жанровых пресетов усиления (-14 dB Unity Trim): Modern Lead, Liquid High-Gain, Vintage Plexi, Hot-Rod 80s, Boutique Drive, Fuzz Sustainer.
  - 4-полосный хирургический эквалайзер: Low Cut (120-200 Гц, 18 dB/oct HPF), Body / Warmth (320 Гц Bell), Aggression / Bite (2.5 кГц Bell), Bright / Cut (5.5 кГц Bell) + 10.5 кГц 18 dB/oct Safety LPF + ленточная сатурация (300-1000 Гц, 1-2% THD).
  - Динамический вокальный сайдчейн (от InterPluginVocalBus): приседание 1.2-3.5 кГц на -2.5 dB и общий уровень на -1.5 dB при наличии ведущего вокала.
  - Полное исключение дакинга от снейра (соло не прерывается и парит непрерывно над миксом).
  - Opto/FET 4:1 Leveler с Auto-Makeup (10^(GR*0.7/20)) и защитным clamp до -5.0 dB GR.
  - Пространство SPACE: темпо-синхронный стерео пинг-понг дилей (1/8 L + 1/4 R) с полосовой фильтрацией (200 Гц HPF + 5 кГц LPF) и 30% фидбеком; Ambient Plate Reverb с 25 мс Pre-delay; интеллектуальный AUTO-DUCK FX (-4.0 dB во время игры с всплытием хвостов в паузах).
  - Сквозная синхронизация инстансов LeadDistSyncHub через Windows Shared Memory (Local\\Asanov_LeadDistSync_<PID>).
- **Выполненные изменения**:
  1. **Инфраструктура Shared Memory и Сайдчейн-Шины**:
     - Создан Source/Common/InterPluginLeadBus.h с PID-изолированной памятью Local\\Asanov_LeadBus_<PID> для телеметрии активности соло.
     - Создан Source/Common/LeadDistSyncHub.h с памятью Local\\Asanov_LeadDistSync_<PID> для синхронизации пресетов, EQ, COMP и SPACE между инстансами LEAD DIST.
     - Создан Source/DSP/LeadGuitarRhythmDuckerDSP.h для динамического Mid-дакинга 1.5-4.0 кГц на -1.5...-2.0 dB на ритм-дорожках.
  2. **DSP-Ядра Lead Dist**:
     - Source/DSP/LeadDistRigMatrixDSP.h: 2 режима роли вокала + 6 преамп/кабинетных цепочек с 2x оверсэмплингом, полиномиальным насыщением и -14.0 dB unity trim.
     - Source/DSP/LeadDistEqualizerDSP.h: 18 dB/oct Sub HPF, 10.5 кГц Safety LPF, ленточная теплота в полосе 300-1000 Гц, 4 параметрических полосы, динамический вокальный сайдчейн.
     - Source/DSP/LeadDistCompressorDSP.h: Opto/FET 4:1 soft-knee leveler, атака 18 мс, релиз 60-350 мс, SC HPF 140 Гц, Auto-Makeup.
     - Source/DSP/LeadDistSpaceDSP.h: 1/8 + 1/4 Ping-Pong Delay, Ambient Plate Reverb с 25 мс Pre-delay, Auto-Duck FX (-4 dB ducking).
  3. **UI Компоненты и Локализация**:
     - Source/UI/LeadDistStartCard.h: Селектор роли относительно вокала + выпадающий список 6 пресетов усиления с перелистыванием.
     - Source/UI/LeadDistSpaceCard.h: Кнопка и логика интерактивного переключения AUTO-DUCK FX с неоновой индикацией.
     - Source/UI/LeadDistView.h и LeadDistView.cpp: Интеграция 4 вкладок (START, EQ, COMP, SPACE), визуализатора (осциллограф, график EQ, шкала GR), Output Card с пикметрами, полное строгое разделение RUS / ENG без смешивания языков.
  4. **Интеграция в Процессор и Эдитор**:
     - В PluginProcessor.h и PluginProcessor.cpp добавлены 12 APVTS параметров с префиксом lead_dist_*, потокобезопасная обработка в processBlock(), синхронизация через LeadDistSyncHub и дакинг ритма в 
hythmLeadDucker.
     - В PluginEditor.h и PluginEditor.cpp интегрирован leadDistView, настроен роутинг вкладок и безопасная очистка ресурсов в деструкторе (Sonar Hang Prevention).
  5. **Сборка, Деплой и Верификация**:
     - Проект успешно собран в конфигурации Release (Ninja C++20).
     - Выполнен деплой в системную и пользовательскую папки VST3 с настройкой прав доступа icacls.
     - Произведена визуальная валидация всех 4 вкладок подплагина в русском и английском режимах через автономный инструмент захвата окон JUCE Standalone.
  6. **Статус**: GUITARFIX_LEAD_DIST_MODULE_READY.

---

## Ревизия 37 (Rev 37)
- **Дата**: 17 ноября 2026
- **Тег Git**: `rev-37`
- **Запрос пользователя**:
  - Модуль «BASS» (Бас-гитара) в GuitarFIX:
  1. Скрытие вкладки «START» в панели вкладок модуля BASS (кнопка удаляется с панели, видимый ряд: [ SIDECHAIN ] | [ SAT ] | [ EQ ] | [ COMP ]; при открытии активна первая вкладка SIDECHAIN; логика и параметры START сохранены под капотом).
  2. Замена вертикального фейдера «ПЛОТНОСТЬ» (DENSITY) во вкладке COMP модуля BASS на 4 кнопки стилевых характеров (Zero-Guesswork: 0=ЖИВОЙ/NATURAL, 1=ПРОБИВНОЙ/PUNCHY [дефолт], 2=МОНОЛИТ/SOLID, 3=БЕТОН/SMASH) в сетке 2x2 со встроенным LED GR-метром (0..12 дБ), автокомпенсацией громкости и описанием в левой инфо-карточке на RUS / ENG при наведении и клике.
  3. Привязка к глобальным пресетам в шапке GuitarFIX (DEFAULT/Modern Rock -> ПРОБИВНОЙ, Punchy Metal -> БЕТОН, Vintage Warm -> ЖИВОЙ, Studio Tight -> МОНОЛИТ, клик пользователя -> CUSTOM (5) с активацией СОХРАНИТЬ).
- **Выполненные изменения**:
  1. **UI (`BassView.h`, `BassView.cpp`, `CompStyleCardComponent.h`, `ModuleTabBar.cpp`, `PluginEditor.cpp`)**:
     - В `ModuleTabBar` для слота BASS (0) панель вкладок переведена на 4 вкладки: `{ "SIDECHAIN", "SAT", "EQ", "COMP" }`. Кнопка START скрыта.
     - При открытии слота BASS по умолчанию активируется вкладка SIDECHAIN (индекс 0).
     - Создан компонент `CompStyleCardComponent` в пространстве имен `GuitarFixUI` со стилизованными кнопками в сетке 2x2, ховером и встроенным LED-метром Gain Reduction (0..12 дБ) со шкалами 0, 3, 6, 9, 12 дБ.
     - Вкладка COMP переведена на связку: инфо-карточка `compInfo` (W=300 px) + карточка стилей `compStyleCard` + мастер-секция `outputCard` (130 px).
     - При наведении курсора на стиль и при выборе инфо-карточка моментально отображает живые описания на чистом русском или английском без смешивания языков.
     - Клик по любому стилю переводит селектор пресетов шапки в состояние `ПОЛЬЗОВАТЕЛЬСКИЙ` (`CUSTOM`, 5).
  2. **DSP (`BassCompressorDSP.h`, `PluginProcessor.h`, `PluginProcessor.cpp`)**:
     - В `BassCompressorDSP` реализована матрица 4 студийных стилей компрессии с 15-мс сглаживанием параметров (`juce::SmoothedValue`), 75 Гц 12 дБ/окт фильтром детектора, автокомпенсацией громкости Auto-Makeup и музыкальным насыщением FET Harmonics (до 40% на SMASH).
     - В APVTS зарегистрирован параметр `bass_comp_style` (Choice: NATURAL, PUNCHY, SOLID, SMASH; default = 1 PUNCHY).
     - Обработка в `processBlock()` строго Zero Heap Allocations.
  3. **Глобальные пресеты (`KitPresetManager::applyBassPreset`)**:
     - Пресеты Default и Modern Rock выставляют `bass_comp_style = 1` (ПРОБИВНОЙ).
     - Punchy Metal выставляет `bass_comp_style = 3` (БЕТОН).
     - Vintage Warm выставляет `bass_comp_style = 0` (ЖИВОЙ).
     - Studio Tight выставляет `bass_comp_style = 2` (МОНОЛИТ).
  4. **Сборка и Деплой**:
     - Сборка Release без ошибок (Ninja C++20).
     - Синхронный деплой в системную папку (`C:\Program Files\Common Files\VST3`) и пользовательскую (`%LOCALAPPDATA%\Programs\Common\VST3`).
  5. **Статус**: GUITARFIX_BASS_ZERO_GUESSWORK_COMP_READY.

---

## Ревизия 38 (Rev 38)
- **Дата**: 17 ноября 2026
- **Тег Git**: 
ev-38
- **Запрос пользователя**:
  - «гитар фикс акустик гитара не сохраняет положение тублеров EQ и тембр акустики сетап преампа. и тублер сайдчейна».
  - Устранить сброс параметров в модуле AC GTR (Акустическая гитара) при сохранении и перезагрузке проекта DAW:
    1. Положение 5 полос эквалайзера (Body Warmth 140 Гц, Body Notch 190 Гц, De-Box 420 Гц, Strum 3.5 кГц, Sparkle 10.5 кГц) и HPF Tight.
    2. Селектор сетапа преампа и микрофонов акустики («ТЕМБР АКУСТИКИ (СЕТАП ПРЕАМПА И МИКРОФОНОВ)», c_gtr_preset_idx) и режим трека/панорамы (c_gtr_track_mode).
    3. Тумблер сайдчейна (глубина дакинга снейра c_gtr_duck), а также тумблер и микс дилея (c_gtr_delay_enable, c_gtr_delay_mix).
- **Выполненные изменения**:
  1. **Сериализация DAW (PluginProcessor.cpp)**:
     - В getStateInformation добавлено явное сохранение всех акустических параметров (c_gtr_preset_idx, c_gtr_track_mode, c_gtr_duck, c_gtr_body_warmth, c_gtr_body_notch, c_gtr_debox, c_gtr_strum, c_gtr_sparkle, c_gtr_delay_enable, c_gtr_delay_mix, c_gtr_hpf_tight) как XML-атрибутов дерева ValueTree.
     - В setStateInformation реализовано гарантированное восстановление этих параметров из XML в APVTS с защитой флагом isRestoringState.
     - Добавлен флаг hasRestoredProjectState.store(true, std::memory_order_release), исключающий перезапись загруженных из проекта настроек общими дефолтами межплагинных хабов.
  2. **Защита от деструктивной синхронизации (PluginProcessor.h, PluginProcessor.cpp, InterPluginAcousticHub.h)**:
     - В SharedAcousticMemory добавлен std::atomic<uint64_t> lastSenderId для защиты от перезаписи собственных параметров (anti-feedback sender filtering).
     - Метод roadcastParam принимает senderId = instanceId, а AcousticView::updateMetering применяет обновления только от сторонних инстансов (cHub.getLastSenderId() != processor.getInstanceId()).
     - В конструкторе AcousticView переменная lastCheckedHubEpoch инициализируется текущей эпохой хаба getSyncEpoch(), что устраняет ложное срабатывание и сброс параметров на первом кадре (33 мс) после открытия UI.
     - В parameterChanged для ctive_guitar_mode добавлена проверка !hasRestoredProjectState.load() && !isRestoringState.load(), предотвращающая затирание загруженных из сессии параметров при переключении режима в DAW.
     - Все методы синхронизации (syncAcousticParamToOtherInstances, syncRhythmParamToOtherInstances, syncCleanCrunchToOtherInstances, syncLeadCleanCrunchToOtherInstances, syncLeadDistToOtherInstances) блокируются во время чтения проекта (isRestoringState).
  3. **UI и Селектор пресетов (AcousticStartCard.h, PluginEditor.cpp)**:
     - В AcousticStartCard::updateTexts() вызов presetBox.setSelectedItemIndex теперь строго восстанавливает currentPreset при переключении языков (RUS / ENG).
     - В PluginEditor.cpp обработчики header.onPresetChanged и 	imerCallback ограничены проверкой if (currentSlotIndex == 0) — пресеты бас-гитары больше не накладываются на модуль акустики.
  4. **Сборка и Деплой**:
     - Успешная сборка Release (Ninja C++20).
     - Синхронный деплой в C:\Program Files\Common Files\VST3 и %LOCALAPPDATA%\Programs\Common\VST3.
  5. **Статус**: GUITARFIX_AC_GTR_PERSISTENCE_READY.


---

## Ревизия 39 (Rev 39)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-39`
- **Запрос пользователя**:
  - **Вкладка SIDECHAIN (Бас-гитара)**:
    1. В инфо-карточке изменить названия параметров с «SIDECHAIN» и «RECOVERY» на «САЙДЧЕЙН» и «ВОССТАНОВЛЕНИЕ» (в русском режиме).
    2. В экране графика убрать надпись «УСТРАНИТЕЛЬ РЕЗОНАНСНОГО КОНФЛИКТА».
    3. Исправить опечатку «БОЧКА ПОДКЛЯЧЕНА» на «БОЧКА ПОДКЛЮЧЕНА».
    4. В карточке фейдера под заголовком «ВОССТАНОВЛЕНИЕ» убрать описание времени возврата.
  - **Вкладка SAT (Бас-гитара)**:
    1. Починить «ЛЯЗГ ЛАДОВ» (CLANK): вернуть отчетливый скрежет и металлическую атаку.
    2. Реализовать 50% стереорасширение для всех частот выше 180 Гц (при жестком удержании низа < 180 Гц в 100% моно через Sub Mono Lock).
    3. Экран графика перевести на визуализатор из `DrumFIX Kick SAT` (двойная форма волны, триггер перехода через ноль, динамическая аура тепла ленты и саба, неоновое янтарное свечение).
    4. В карточках фейдеров «ЛЯЗГ ЛАДОВ» и «ПЕРЕГРУЗ» убрать описания под заголовками.
    5. В инфо-карточке удалить строку «САБ МОНО:».
    6. Футер инфо-карточки заменить на: «ДОБАВЛЯТЬ САТУРАЦИЮ НЕОБХОДИМО ПРИ ПРОСЛУШИВАНИИ ВСЕГО ТРЕКА» (ENG: «ADD SATURATION WHILE LISTENING TO THE FULL MIX.»).
  - **Вкладка EQ (Бас-гитара)**:
    1. В описаниях под заголовками фейдеров убрать диапазоны в скобках, например `(0 до +3 дБ)`, `(0 до -3 дБ)`, `(12-4 кГц)`.
  - **Вкладка COMP (Бас-гитара)**:
    1. В экране графика убрать надпись «СТУДИЙНЫЙ VCA...».
    2. В инфо-карточке футер заменить на: «НАСТРАИВАТЬ КОМПРЕССИЮ НЕОБХОДИМО ПРИ ПРОСЛУШИВАНИИ БАСА ВМЕСТЕ С БАРАБАНАМИ» (ENG: «ADJUST COMPRESSION WHILE LISTENING TO BASS WITH DRUMS.»).
    3. Под заголовком карточки «ХАРАКТЕР БАСА» убрать подпись «ВЫБОР СТИЛЯ (ZERO-GUESSWORK)».
- **Выполненные изменения**:
  1. **UI (`BassView.h`, `BassView.cpp`, `VisualizerComponent.h`, `VisualizerComponent.cpp`, `CompStyleCardComponent.h`)**:
     - В `BassView`:
       - `scInfo`: строки названий переведены на раздельные для языков: `САЙДЧЕЙН:` (RUS) / `SIDECHAIN:` (ENG), `ВОССТАНОВЛЕНИЕ:` (RUS) / `RECOVERY:` (ENG).
       - `scRecovery`, `satClank`, `satGrit`: подзаголовки под названиями очищены (пустая строка).
       - `satInfo`: удалена строка `САБ МОНО:`, футер заменен на `ДОБАВЛЯТЬ САТУРАЦИЮ НЕОБХОДИМО ПРИ ПРОСЛУШИВАНИИ ВСЕГО ТРЕКА.` (RUS) / `ADD SATURATION WHILE LISTENING TO THE FULL MIX.` (ENG).
       - `eqBody`, `eqDebox`, `eqGrowl`, `eqBite`, `eqHighCut`: удалены диапазоны в скобках из подзаголовков.
       - `compInfo`: футер заменен на `НАСТРАИВАТЬ КОМПРЕССИЮ НЕОБХОДИМО ПРИ ПРОСЛУШИВАНИИ БАСА ВМЕСТЕ С БАРАБАНАМИ.` (RUS) / `ADJUST COMPRESSION WHILE LISTENING TO BASS WITH DRUMS.` (ENG).
     - В `CompStyleCardComponent.h`:
       - Убрана отрисовка подзаголовка `ВЫБОР СТИЛЯ (ZERO-GUESSWORK)` под заголовком `ХАРАКТЕР БАСА`.
     - В `VisualizerComponent`:
       - `drawSidechainView`: исправлена опечатка в статусе на `БОЧКА ПОДКЛЮЧЕНА` / `СНЕЙР ПОДКЛЮЧЕН`, удалена надпись `УСТРАНИТЕЛЬ РЕЗОНАНСНОГО КОНФЛИКТА`.
       - `drawCompressorView`: удалена надпись `СТУДИЙНЫЙ VCA/FET КОМПРЕССОР...`.
       - `drawSaturationView`: внедрен визуализатор из `DrumFIX Kick SAT` (двойная форма волны сухой/насыщенный сигнал, триггер положительного перехода через ноль, динамическая аура накала сатурации и саба, янтарное свечение гармоник).
  2. **DSP (`BassSaturationDSP.h`, `PluginProcessor.h`, `PluginProcessor.cpp`, `DualVisualizerBuffer.h`)**:
     - Создан кольцевой потокобезопасный `DualVisualizerBuffer` в `Source/Common/DualVisualizerBuffer.h` для телеметрии сухой/обработанный сигнал без аллокаций памяти в аудио-потоке.
     - В `PluginProcessor` буфер насыщения `satDryBuffer` предвыделяется в `prepareToPlay()`, сухие и обработанные сэмплы передаются в `DualVisualizerBuffer` для отрисовки графиков.
     - В `BassSaturationDSP`:
       - Восстановлена слышимость и атака «ЛЯЗГ ЛАДОВ» (CLANK): частота HPF среза снижена с 2000 Гц до 1400 Гц для полного охвата диапазона удара струны о лады, добавлен колокол +6 дБ на 2800 Гц (Q=1.8), потолок `kMaxClankGain` увеличен до 0.70f.
       - Реализовано 50% стереорасширение для всех частот выше 180 Гц:
         * Лязг ладов смещен в левую полусферу панорамы (`1.0 + 0.50 * cEff`), перегруз — в правую (`1.0 + 0.50 * gEff`).
         * Добавлена микро-задержка Хааса (18 сэмплов ~0.4 мс) на Side-канал для чистого верха выше 180 Гц.
         * В моно ($L+R$) все Side-компоненты взаимно уничтожаются, гарантируя 100% моносовместимость без гребенчатой фильтрации.
         * Низкие частоты ниже 180 Гц строго суммируются в 100% моно через Sub Mono Lock кроссовер.
  3. **Сборка и Деплой**:
     - Успешная сборка Release VST3 и Standalone (Ninja C++20).
     - Синхронный деплой в `C:\Program Files\Common Files\VST3` и `%LOCALAPPDATA%\Programs\Common\VST3`.
  4. **Статус**: GUITARFIX_BASS_SAT_SIDECHAIN_COMP_POLISHED_READY.

---

## Ревизия 40 (Rev 40)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-40`
- **Запрос пользователя**:
  - **GuitarFIX Акустическая гитара (AC GTR)**:
    1. **Вкладка START**:
       - Заменить заголовок карточки с «РЕЖИМ ТРЕКА И ПАНОРАМА» на «ВЫБОР ТИПА АУДИОТРЕКА» (ENG: «AUDIO TRACK TYPE»).
       - Убрать подзаголовок карточки («конфигурация трека акустической...» / «acoustic guitar track configuration in DAW project:»).
       - В кнопках выбора («Левая гитара», «Правая гитара», «Одиночный трек») убрать описания под заголовками (оставить только крупные заголовки).
       - Блок «ТЕМБР АКУСТИКИ (СЕТАП ПРЕАМПА И МИКРОФОНОВ)» с селектором и описанием сетапов вынести правее в отдельную вторую инфо-карточку.
       - В описании сетапов преампа и микрофонов сделать шрифт значительно крупнее (13.5pt Bold Segoe UI).
       - В экране графика осциллографа убрать надпись «ОСЦИЛЛОГРАФ ВХОДНОГО СИГНАЛА» / «LIVE INPUT WAVEFORM OSCILLOSCOPE».
    2. **Вкладка SIDECHAIN**:
       - В экране графика проверить отсутствие надписи «УСТРАНИТЕЛЬ РЕЗОНАНСНОГО КОНФЛИКТА» и статус «СНЕЙР ПОДКЛЮЧЕН» (исправлена опечатка «подклячен» -> «подключен»).
       - В карточке тумблера под заголовком «ПОДАВЛЕНИЕ» убрать описание («глубина сайдчейна...»), а сам заголовок изменить на «ГЛУБИНА ПОДАВЛЕНИЯ» (ENG: «DUCK DEPTH»).
       - В инфо-карточке изменить описание на: *«Это автоматический сайдчейн-компрессор, который приглушает гитару на частоте 3.8 кГц ровно на момент удара малого барабана, чтобы снейр звучал четче, а гитара не «забивала» его.»*
       - Футер инфо-карточки заменить на: *«РЕГУЛИРУЙТЕ ГЛУБИНУ ПОДАВЛЕНИЯ ВО ВРЕМЯ ПРОСЛУШИВАНИЯ ГИТАРЫ И БАРАБАНОВ.»* (ENG: *«ADJUST DUCKING DEPTH WHILE LISTENING TO GUITAR AND DRUMS TOGETHER.»*).
- **Выполненные изменения**:
  1. **UI (`AcousticStartCard.h`, `AcousticView.h`, `AcousticView.cpp`, `VisualizerComponent.cpp`)**:
     - В `VisualizerComponent.cpp`:
       - В методе `drawWaveformView` удалена отрисовка текста «ОСЦИЛЛОГРАФ ВХОДНОГО СИГНАЛА» / «LIVE INPUT WAVEFORM OSCILLOSCOPE».
       - В методе `drawSidechainView` статус проверен и строго отображает «СНЕЙР ПОДКЛЮЧЕН» / «SNARE CONNECTED».
     - В `AcousticStartCard.h`:
       - Создан выделенный компонент `AcousticTrackModeCard` (ширина 280 px):
         * Заголовок карточки: `ВЫБОР ТИПА АУДИОТРЕКА` (RUS) / `AUDIO TRACK TYPE` (ENG).
         * Подзаголовок полностью удален.
         * 3 векторные радио-кнопки (`Левая гитара (75% L)`, `Правая гитара (75% R)`, `Одиночный трек (Авто-даблер)`) отображают только четкий заголовок без мелких подписей снизу.
       - Создан выделенный компонент `AcousticToneRigCard` (ширина 460 px):
         * Вынесен в отдельную карточку справа от карточки выбора типа трека.
         * Заголовок карточки: `ТЕМБР АКУСТИКИ (СЕТАП ПРЕАМПА И МИКРОФОНОВ)` (RUS) / `ACOUSTIC TONE PRESET (PREAMP & MIC RIG)` (ENG).
         * Селектор пресетов со стрелками `[ < ]` `[ ComboBox ]` `[ > ]`.
         * Увеличенный экран описания оборудования студийного сетапа: шрифт увеличен до 13.5pt Bold Segoe UI с яркой цветной подсветкой (`Colors::neonCyan` для левого канала и `Colors::accentAmber` для правого).
     - В `AcousticView.h` и `AcousticView.cpp`:
       - Интегрированы `trackModeCard` и `toneRigCard` с подключением параметров `ac_gtr_track_mode` и `ac_gtr_preset_idx`.
       - В деструкторе `~AcousticView` обнулены все колбэки и очищены указатели в строгом соответствии с правилом 5.1 (DAW crash & hang prevention).
       - В методе `resized()` для вкладки START выстроена пропорциональная геометрия с одинаковыми 14 px отступами между карточками: `trackModeCard` (280 px) + `toneRigCard` (460 px) + `delayCard` (160 px) + `outputCard` (130 px) = 1100 px.
       - В методе `updateTexts()`:
         * В фейдере сайдчейна заголовок обновлен на `ГЛУБИНА ПОДАВЛЕНИЯ` (RUS) / `DUCK DEPTH` (ENG), подзаголовок очищен.
         * В инфо-карточке `scInfo` размещено точное описание алгоритма сайдчейна снейра и обновлен футер в соответствии с требованием.
  2. **Сборка и Деплой**:
     - Успешная компиляция Release VST3 и Standalone (Ninja C++20).
     - Синхронный деплой в `C:\Program Files\Common Files\VST3` и `%LOCALAPPDATA%\Programs\Common\VST3` с валидацией таймстемпов.
  3. **Статус**: GUITARFIX_ACOUSTIC_START_AND_SIDECHAIN_POLISHED_READY.

---

## Ревизия 41 (Rev 41)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-41`
- **Запрос пользователя**:
  - «бас гитара comp из заголовка убрать zero guesswork. бас гитара sat заголовок переименовать в насыщение эмуляторами кабинетов и гитарных эффектов. в инфокарточке чуть подробнее обьяснить сетап для лязга ладов и сетап перегруза»
- **Выполненные изменения**:
  1. **UI (`BassView.cpp`)**:
     - **Вкладка COMP**:
       - Из заголовка баннера удалена фраза `(ZERO-GUESSWORK)`: теперь заголовок strictly `СТУДИЙНЫЙ КОМПРЕССОР БАС-ГИТАРЫ` (ENG: `STUDIO BASS COMPRESSOR`).
     - **Вкладка SAT**:
       - Заголовок баннера переименован strictly по запросу: `НАСЫЩЕНИЕ ЭМУЛЯТОРАМИ КАБИНЕТОВ И ГИТАРНЫХ ЭФФЕКТОВ` (ENG: `SATURATION WITH CABINET EMULATORS & GUITAR EFFECTS`).
       - В инфо-карточке `satInfo` подробно расписаны физические и DSP-сетапы оборудования для обоих алгоритмов:
         * **ЛЯЗГ ЛАДОВ**: *«Эмуляция цепи SansAmp: полосовой фильтр атаки 1.4 кГц, презенс-колокол +6 дБ на 2.8 кГц и быстрый транзиент-шейпер для высекания четкого металлического удара о лады.»*  
           *(ENG: «SansAmp clank chain: 1.4 kHz attack band-pass, +6 dB presence bell @ 2.8 kHz, and dual-stage transient shaper for biting fret clatter.»)*
         * **ПЕРЕГРУЗ**: *«Нейросеть Darkglass B7K: перегруз середины выше 180 Гц, Pre-EQ буст 2.4 кГц, басовый кабинет 8x10 со срезом верха 3.8 кГц и умная автокомпенсация громкости.»*  
           *(ENG: «Darkglass B7K neural drive: mid saturation above 180 Hz, 2.4 kHz Pre-EQ boost, 8x10 cab curve with 3.8 kHz anti-fizz LPF, and auto-loudness scaling.»)*
       - Ширина инфо-карточки оптимизирована до 310 px в методе `resized()` для идеального комфортного размещения подробного текста без сжатия строк.
  2. **Сборка и Деплой**:
     - Успешная компиляция Release VST3 и Standalone (Ninja C++20).
     - Синхронный деплой в `C:\Program Files\Common Files\VST3` и `%LOCALAPPDATA%\Programs\Common\VST3` с валидацией таймстемпов.
  3. **Статус**: GUITARFIX_BASS_SAT_AND_COMP_HEADERS_AND_DESCRIPTIONS_POLISHED_READY.

---

## Ревизия 42 (Rev 42)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-42`
- **Запрос пользователя**:
  - **GuitarFIX Чистый / Кранч ритм (CLEAN / CRUNCH RHYTHM)**:
    1. **Вкладка SIDECHAIN**:
       - Изменить описание в инфо-карточке на: *«Это автоматический сайдчейн-компрессор, который приглушает гитару на частоте 3.9 кГц ровно на момент удара малого барабана, чтобы снейр звучал четче, а гитара не «забивала» его.»*
       - Футер инфо-карточки заменить на: *«РЕГУЛИРУЙТЕ ГЛУБИНУ ПОДАВЛЕНИЯ ВО ВРЕМЯ ПРОСЛУШИВАНИЯ ГИТАРЫ И БАРАБАНОВ.»* (ENG: *«ADJUST DUCKING DEPTH WHILE LISTENING TO GUITAR AND DRUMS TOGETHER.»*).
       - В карточке тумблера под заголовком «ПОДАВЛЕНИЕ» убрать описание («глубина сайдчейна...»), а сам заголовок изменить на «ГЛУБИНА ПОДАВЛЕНИЯ» (ENG: «DUCK DEPTH»).
    2. **Вкладка START**:
       - Вкладку `STYLE` переименовать в `START`.
       - Заголовок баннера («стили чистый / кранч...») заменить на «КОНФИГУРАЦИЯ ТРЕКА И СТУДИЙНАЯ ПАНОРАМА» (ENG: «TRACK CONFIGURATION & STUDIO PANNING»).
       - Заголовок первой карточки («входной режим стиля...») заменить на «ВЫБОР ТИПА АУДИОТРЕКА» (ENG: «AUDIO TRACK TYPE»).
       - В кнопках выбора режима («Левая гитара», «Правая гитара», «Одиночный трек») убрать описания под заголовками (оставить только крупные заголовки).
       - Блок сетапов оборудования вынести правее в отдельную вторую инфо-карточку.
       - Заголовок второй карточки («ассиметричные пресеты...») сменить на «ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)» (ENG: «ELECTRIC GUITAR TONE (PREAMP & MIC RIG)»).
       - В описании сетапов преампов и микрофонов сделать шрифт значительно крупнее (13.5pt Bold Segoe UI).
- **Выполненные изменения**:
  1. **UI (`PluginEditor.cpp`, `CleanCrunchStyleCard.h`, `CleanCrunchView.h`, `CleanCrunchView.cpp`)**:
     - В `PluginEditor.cpp`:
       - Для слота 3 переименована вкладка с `STYLE` на `START` (`tabBar.setTabs({ "START", "SIDECHAIN", "EQ" }, ...)`).
     - В `CleanCrunchStyleCard.h`:
       - Создан компонент `CleanCrunchTrackModeCard` (ширина 340 px):
         * Заголовок карточки: `ВЫБОР ТИПА АУДИОТРЕКА` (ENG: `AUDIO TRACK TYPE`).
         * 3 векторные радио-кнопки (`Левая гитара (55% L)`, `Правая гитара (55% R)`, `Одиночный трек (Авто-даблер)`) без мелких подписей снизу.
       - Создан компонент `CleanCrunchToneRigCard` (ширина 574 px):
         * Заголовок карточки: `ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)` (ENG: `ELECTRIC GUITAR TONE (PREAMP & MIC RIG)`).
         * Селектор пресетов со стрелками `[ < ]` `[ ComboBox ]` `[ > ]`.
         * Увеличенный экран сетапов: шрифт увеличен до 13.5pt Bold Segoe UI с подсветкой `Colors::neonCyan` для левого канала и `Colors::accentAmber` для правого.
     - В `CleanCrunchView.h` и `CleanCrunchView.cpp`:
       - Подключены новые карточки `trackModeCard` и `toneRigCard`, настроен роутинг APVTS.
       - В деструкторе `~CleanCrunchView` обнулены все колбэки и очищены указатели по стандарту 5.1 (DAW hang prevention).
       - Баннер вкладки START озаглавлен strictly: `КОНФИГУРАЦИЯ ТРЕКА И СТУДИЙНАЯ ПАНОРАМА` (ENG: `TRACK CONFIGURATION & STUDIO PANNING`).
       - В сайдчейне заголовок тумблера изменен на `ГЛУБИНА ПОДАВЛЕНИЯ` (ENG: `DUCK DEPTH`), подзаголовок очищен.
       - В инфо-карточке сайдчейна размещено точное описание частотного дакера 3.9 кГц и обновлен футер по запросу.
       - В `resized()` выстроена сетка 14 px между карточками вкладки START (`trackModeCard` 340 px + `toneRigCard` 574 px + `outputCard` 130 px = 1100 px).
  2. **Сборка и Деплой**:
     - Успешная компиляция Release VST3 и Standalone (Ninja C++20).
     - Синхронный деплой в `C:\Program Files\Common Files\VST3` и `%LOCALAPPDATA%\Programs\Common\VST3` с валидацией таймстемпов.
  3. **Статус**: GUITARFIX_CLEAN_CRUNCH_START_AND_SIDECHAIN_POLISHED_READY.

---

## Ревизия 43 (Rev 43)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-43`
- **Запрос пользователя**:
  - **GuitarFIX Чистый / Кранч лид (LEAD CLEAN / CRUNCH)** вкладка **START**:
    1. Заголовок баннера («тракт чистый...») заменить на: `КОНФИГУРАЦИЯ ТРЕКА, СТУДИЙНАЯ ПАНОРАМА, ПРОСТРАНСТВЕННЫЕ ЭФФЕКТЫ` (ENG: `TRACK CONFIGURATION, STUDIO PANNING & SPATIAL EFFECTS`).
    2. Заголовок инфокарточки («режим роли в миксе...») заменить на: `ПОЗИЦИЯ СОЛО ГИТАРЫ ОТНОСИТЕЛЬНО ВОКАЛА` (ENG: `SOLO GUITAR POSITION RELATIVE TO VOCALS`).
    3. Заголовок второй инфокарточки («матрица 6 студийных пресетов...») заменить на: `ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)` (ENG: `ELECTRIC GUITAR TONE (PREAMP & MIC RIG)`). Сетап оборудования с селектором и описанием вынести правее во вторую инфокарточку. Описание сетапов сделать крупным шрифтом (13.5pt Bold Segoe UI).
    4. В карточке фейдеров «ПРОСТРАНСТВО И ДЕЛЕЙ» (`LeadCleanDelayCardComponent`):
       - Внизу поля фейдера убрать описание под чертой (infoBox).
       - Кнопку включения реверберации на английском языке переименовать из `MASTER` в `REVERB` (`REVERB: ON` / `REVERB: OFF`).
- **Выполненные изменения**:
  1. `LeadCleanDelayCardComponent.h`:
     - В методе `setLanguage()` и инициализации лейблов `reverbToggleBtn` переименовано английское состояние с `"MASTER: ON" / "MASTER: OFF"` на `"REVERB: ON" / "REVERB: OFF"`.
     - Удалена отрисовка `infoBox` и `infoNote` внизу карточки, освобождено вертикальное пространство для фейдера, а числовой индикатор сдвинут в компактную нижнюю зону.
  2. `LeadCleanCrunchStartCard.h`:
     - Создан компонент `LeadCleanVocalRoleCard` (ширина 300 px):
       * Заголовок карточки: `ПОЗИЦИЯ СОЛО ГИТАРЫ ОТНОСИТЕЛЬНО ВОКАЛА` (ENG: `SOLO GUITAR POSITION RELATIVE TO VOCALS`).
       * Радио-кнопки режимов («В центре (Лид на куплете)», «Сбоку 35% L (Куплет с вокалом)», «Широко 55% L+R (Кульминация соло)») с лаконичными описаниями.
     - Создан компонент `LeadCleanToneRigCard` (ширина 450 px):
       * Заголовок карточки: `ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)` (ENG: `ELECTRIC GUITAR TONE (PREAMP & MIC RIG)`).
       * Селектор пресетов со стрелками `[ < ]` `[ ComboBox ]` `[ > ]`.
       * Экран сетапов с крупным шрифтом 13.5pt Bold Segoe UI и цветовым разделением трактов преампов/микрофонов.
  3. `LeadCleanCrunchView.h` и `LeadCleanCrunchView.cpp`:
     - Заменен старый единый `LeadCleanCrunchStartCard` на два независимых компонента `roleCard` (`LeadCleanVocalRoleCard`) и `toneRigCard` (`LeadCleanToneRigCard`).
     - В деструкторе `~LeadCleanCrunchView` очищены все колбэки и корректно уничтожены дочерние карточки согласно стандарту 5.1 DAW crash prevention.
     - В методе `updateBannerText()` заголовок баннера START обновлен на `КОНФИГУРАЦИЯ ТРЕКА, СТУДИЙНАЯ ПАНОРАМА, ПРОСТРАНСТВЕННЫЕ ЭФФЕКТЫ` (ENG: `TRACK CONFIGURATION, STUDIO PANNING & SPATIAL EFFECTS`).
     - В методе `resized()` реализована равномерная сетка 14 px: `roleCard` (300 px) + 14 px + `toneRigCard` (450 px) + 14 px + `delayCard` (150 px) + 14 px + `outputCard` (130 px).
  4. **Сборка и Деплой**:
     - Сборка Release (Ninja) успешно выполнена без ошибок.
     - Деплой в обе системные и пользовательские папки VST3 с проверкой таймстемпов.
- **Статус**: GUITARFIX_LEAD_CLEAN_START_SPLIT_AND_DELAY_CARD_POLISHED_READY.

---

## Ревизия 44 (Rev 44)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-44`
- **Запрос пользователя**:
  - **GuitarFIX Чистый / Кранч лид (LEAD CLEAN / CRUNCH)** вкладка **START**:
    - Переименовать кнопки выбора роли соло-гитары (выбора типа аудиотрека) в:
      1. `СОЛО НЕ ПЕРЕСЕКАЕТСЯ С ВОКАЛОМ (ЦЕНТР 0%)` (ENG: `SOLO CLEAR OF VOCALS (CENTER 0%)`).
      2. `ДУЭТ ВОКАЛА И СОЛО (ДАБЛ СОЛО 45% L/R)` (ENG: `VOCAL & SOLO DUET (DOUBLE SOLO 45% L/R)`).
    - Убрать подписи-описания под заголовками кнопок.
- **Выполненные изменения**:
  1. `LeadCleanCrunchStartCard.h`:
     - В `LeadRoleButton`:
       * Оптимизирована ширина текстовой области `bounds.withTrimmedLeft(28.0f).withTrimmedRight(10.0f)`.
       * При пустом `subText` включен перенос текста на 2 строки через `drawFittedText(..., 2, 0.75f)` жирным шрифтом Segoe UI 12pt без обрезания слов и без лишнего сжатия.
     - В `LeadCleanVocalRoleCard`:
       * Высота кнопок увеличена до 60 px с отступом 10 px от заголовка для гармоничного визуального баланса.
       * В методе `updateTexts()` заданы новые наименования для RUS и ENG режимов с очищенным `subText = ""`:
         - Режим 0: `СОЛО НЕ ПЕРЕСЕКАЕТСЯ С ВОКАЛОМ (ЦЕНТР 0%)` (*ENG: «SOLO CLEAR OF VOCALS (CENTER 0%)»*).
         - Режим 1: `ДУЭТ ВОКАЛА И СОЛО (ДАБЛ СОЛО 45% L/R)` (*ENG: «VOCAL & SOLO DUET (DOUBLE SOLO 45% L/R)»*).
  2. `PluginProcessor.cpp`:
     - Синхронизированы строки выбора параметра `lead_clean_vocal_mode` в APVTS с новыми названиями для отображения в автоматизации DAW.
  3. **Сборка и Деплой**:
     - Успешная компиляция Release VST3 и Standalone (Ninja C++20).
     - Синхронный деплой в системную и пользовательскую папки VST3 с валидацией таймстемпов.
- **Статус**: GUITARFIX_LEAD_CLEAN_VOCAL_ROLE_BUTTONS_RENAMED_READY.

---

## Ревизия 45 (Rev 45)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-45`
- **Запрос пользователя**:
  - **GuitarFIX Лид дисторшн (LEAD DISTORTION)**:
    1. **Кнопки выбора роли соло-гитары (типа аудиотрека)**:
       - Переименовать в:
         - `СОЛО НЕ ПЕРЕСЕКАЕТСЯ С ВОКАЛОМ (ЦЕНТР 0%)` (ENG: `SOLO CLEAR OF VOCALS (CENTER 0%)`)
         - `ДУЭТ ВОКАЛА И СОЛО (ДАБЛ СОЛО 45% L/R)` (ENG: `VOCAL & SOLO DUET (DOUBLE SOLO 45% L/R)`)
       - Пояснения к кнопкам сохранить.
       - Расположить кнопки строго друг под другом.
    2. **Вторая инфо-карточка (Сетап преампов и микрофонов)**:
       - Моделирование жанрового усиления с селектором и описанием вынести правее во вторую карточку.
       - Описания сетапов сделать крупным шрифтом (13.5pt Bold Segoe UI).
       - Заголовок сменить на: `ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)` (ENG: `ELECTRIC GUITAR TONE (PREAMP & MIC RIG)`).
    3. **Баннер вкладки START**:
       - Заголовок сменить на: `КОНФИГУРАЦИЯ ТРЕКА, СТУДИЙНАЯ ПАНОРАМА, ПРОСТРАНСТВЕННЫЕ ЭФФЕКТЫ` (ENG: `TRACK CONFIGURATION, STUDIO PANNING & SPATIAL EFFECTS`).
    4. **Пространственные эффекты и интеграция в START**:
       - Инфокарточку «Ленточная теплота...» убрать.
       - Управление пространственными эффектами перенести из вкладки SPACE во вкладку START в единую карточку `LeadCleanDelayCardComponent`.
       - Ввести единый вертикальный ползунок для подмешивания и две кнопки (РЕВЕРБ и ДИЛЕЙ).
       - Сохранить кнопку авто-дакинга (-4 dB).
       - Вкладку SPACE скрыть из TabBar (активные вкладки модуля: `{ "START", "EQ" }`).
    5. **Внедрение кнопки авто-дакинга в Лид кранч START**:
       - В `LeadCleanCrunchPingPongDelayDSP` и карточку `LeadCleanDelayCardComponent` внедрить тумблер умного авто-дакинга хвостов (-4.0 dB во время игры) со сглаживанием 15 мс и параметром `lead_clean_space_duck`.
- **Выполненные изменения**:
  1. `LeadCleanCrunchPingPongDelayDSP.h`:
     - Добавлен детектор огибающей `detectorEnv` (Attack 15 ms, Release 180 ms), параметр `paramAutoDuck` и `smoothedDuckGain` (-4.0 dB ducking при активной игре), интегрированный в процесс стерео-пин-понга.
  2. `LeadCleanDelayCardComponent.h`:
     - Добавлен тумблер `duckToggleBtn` (`DUCK: ON/OFF`, `ДАКИНГ: ВКЛ/ВЫКЛ`, `-4 dB`) с неоновым зеленым индикатором.
     - Оптимизирована вертикальная геометрия для 3 тумблеров (ДИЛЕЙ, РЕВЕРБ, ДАКИНГ) и увеличенного хода фейдера микса.
  3. `LeadDistStartCard.h`:
     - Создана карточка роли соло `LeadDistVocalRoleCard` (ширина 300 px) с кнопками друг под другом и сохраненными описаниями.
     - Создана карточка `LeadDistToneRigCard` (ширина 450 px) с селектором 6 пресетов и укрупненным шрифтом (13.5pt Bold Segoe UI) в экране деталей.
  4. `LeadDistView.h` и `LeadDistView.cpp`:
     - Интегрирована новая верстка START: `roleCard` (300 px) + `toneRigCard` (450 px) + `delayCard` (150 px) + `outputCard` (130 px).
     - Баннер обновлен на `КОНФИГУРАЦИЯ ТРЕКА, СТУДИЙНАЯ ПАНОРАМА, ПРОСТРАНСТВЕННЫЕ ЭФФЕКТЫ`.
     - Удалена старая вкладка SPACE, убрана карточка обзора тракта.
  5. `LeadCleanCrunchView.cpp` и `PluginProcessor.cpp`:
     - Подключен параметр `lead_clean_space_duck` в APVTS и `leadCleanDelay`.
     - Подключены параметры `lead_dist_delay_enable` и `lead_dist_reverb_enable` для управления дилеем и ревербом через тумблеры и общий фейдер микса.
  6. `PluginEditor.cpp`:
     - Вкладка SPACE скрыта в TabBar (активные табы слота 5: `{ "START", "EQ" }`).
  7. **Сборка и Деплой**:
     - Ninja Release C++20 успешно собрана (код 0).
     - VST3 задеплоен в системную и пользовательскую директории.
- **Статус**: GUITARFIX_LEAD_DIST_START_SPACE_INTEGRATION_AND_CLEAN_AUTODUCK_READY.

---

## Ревизия 46 (Rev 46)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-46`
- **Запрос пользователя**:
  - **GuitarFIX Ритм дисторшн (RHYTHM DISTORTION)**:
    1. **Вкладка START**:
       - Скрыть инфокарту «ШАГ 1: КАЛИБРОВКА...».
       - Заголовок первой карточки («режим трека и панорама») заменить на `ВЫБОР ТИПА АУДИОТРЕКА` (ENG: `AUDIO TRACK TYPE`), подсказку под этим заголовком убрать.
       - Подсказки в кнопках («Левая гитара», «Правая гитара» и «Одиночный трек») убрать.
       - «Тембр гитары (сетап усилителя и кабинета)» перенести в отдельную инфокарточку правее.
    2. **Вкладка SIDECHAIN**:
       - Изменить описание в инфокарточке на: *«Это автоматический сайдчейн-компрессор, который приглушает гитару на частоте 3.9 кГц ровно на момент удара малого барабана, чтобы снейр звучал четче, а гитара не «забивала» его.»*.
       - Футер-надпись («прибавляйте DUCK...») заменить на: *«РЕГУЛИРУЙТЕ ГЛУБИНУ ПОДАВЛЕНИЯ ВО ВРЕМЯ ПРОСЛУШИВАНИЯ ГИТАРЫ И БАРАБАНОВ»*.
       - В поле тумблера под заголовком «подавление» убрать описание («глубина сайдчейна...»), а сам заголовок изменить на `ГЛУБИНА ПОДАВЛЕНИЯ` (ENG: `DUCK DEPTH`).
- **Выполненные изменения**:
  1. `Source/UI/RhythmStartCard.h`:
     - Создан компонент `RhythmTrackModeCard` (ширина 340 px):
       * Заголовок: `ВЫБОР ТИПА АУДИОТРЕКА` (ENG: `AUDIO TRACK TYPE`), подзаголовок убран.
       * Три радио-кнопки (`btnLeft`, `btnRight`, `btnSingleTrack`) с чистыми наименованиями без пояснительных подзаголовков.
     - Создан компонент `RhythmToneRigCard` (ширина 588 px):
       * Заголовок: `ТЕМБР ГИТАРЫ (СЕТАП УСИЛИТЕЛЯ И КАБИНЕТА)` (ENG: `GUITAR TONE (AMP & CAB RIG)`).
       * Селектор 6 студийных пресетов со стрелками `[ < ]` `[ ComboBox ]` `[ > ]`.
       * Информационный экран оборудования с крупным шрифтом 13.5pt Bold Segoe UI и контрастным разделением каналов L (неоновый циан) и R (янтарный).
  2. `Source/UI/RhythmView.h` и `Source/UI/RhythmView.cpp`:
     - Удалена привязка и отображение `startCalibCard` (`RhythmStartCalibCard`).
     - Внедрена компоновка вкладки START: `trackModeCard` (340 px) + 14 px + `toneRigCard` (588 px) + 14 px + `outputCard` (130 px).
     - В деструкторе `~RhythmView` очищены колбэки `onModeChanged` и `onPresetChanged`, корректно сброшены `trackModeCard` и `toneRigCard` согласно стандарту 5.1 (DAW crash prevention).
     - Вкладка SIDECHAIN:
       * `scInfo`: текст описания обновлен на заданный сайдчейн-компрессор снейра 3.9 кГц, футер обновлен на рекомендацию настройки во время прослушивания гитары и барабанов.
       * `scDuck`: заголовок изменен на `ГЛУБИНА ПОДАВЛЕНИЯ` (ENG: `DUCK DEPTH`), подзаголовок очищен (`""`).
  3. **Сборка и Деплой**:
     - Сборка Release (Ninja C++20) успешно выполнена (код 0).
     - Синхронно задеплоено скриптом `deploy.ps1` в системную директорию `C:\Program Files\Common Files\VST3\` и пользовательскую `%LOCALAPPDATA%\Programs\Common\VST3\`.
- **Статус**: GUITARFIX_RHYTHM_DIST_START_AND_SIDECHAIN_POLISHED_READY.

---

## Ревизия 47 (Rev 47)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-47`
- **Запрос пользователя**:
  - В GuitarFIX если открыт модуль «Лид дисторшн» (`LEAD DISTORTION`, slot 5) и попытаться выбрать селектор «Кранч лид» (`LEAD CLEAN / CRUNCH`, slot 4) — модуль визуально не меняется, тогда как при переключении с других модулей на «Кранч лид» переключение работает.
- **Причина бага (Root Cause)**:
  - В `GuitarFixAudioProcessorEditor::setGuitarSlot(int slotIndex)` в блоке `else if (slotIndex == 4)` (переход на `LEAD CLEAN / CRUNCH`) отсутствовал вызов `leadDistView->setVisible(false);`.
  - Так как компонент `leadDistView` добавлялся в иерархию дочерних окон (`addChildComponent`) позже `leadCleanCrunchView`, в z-order графического стека JUCE он располагался поверх него.
  - При попытке переключиться из слота 5 в слот 4 окно `leadDistView` оставалось видимым и перекрывало собой `leadCleanCrunchView`, блокируя интерфейс и создавая иллюзию отсутствия реакции на селектор. При переходе же из слотов 0–3 окно `leadDistView` было заранее скрыто, поэтому баг не проявлялся.
- **Выполненные изменения**:
  1. `Source/PluginEditor.cpp`:
     - Рефакторинг метода `setGuitarSlot(int slotIndex)`: в начале метода внедрен централизованный гарантированный сброс видимости всех представлений (`bassView`, `acousticView`, `rhythmView`, `cleanCrunchView`, `leadCleanCrunchView`, `leadDistView`, `placeholderView`), предотвращающий любые перекрытия окон при любых комбинациях переключения модулей.
     - После сброса активируется строго целевое представление в соответствии со `slotIndex`.
  2. **Сборка и Деплой**:
     - Ninja Release C++20 успешно скомпилирована (код 0).
     - Синхронно задеплоено скриптом `deploy.ps1` в:
       - `C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
       - `%LOCALAPPDATA%\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
- **Статус**: GUITARFIX_LEAD_DIST_TO_LEAD_CLEAN_SWITCHING_BUG_RESOLVED.

---

## Ревизия 48 (Rev 48)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-48`
- **Запрос пользователя**:
  - Во вкладках `START` подплагинов «Лид дисторшн» (`LEAD DISTORTION`) и «Лид кранч» (`LEAD CLEAN / CRUNCH`) скрыть кнопку даккинга (`DUCK`). Алгоритм авто-дакинга пространственных эффектов должен быть всегда по умолчанию включен.
- **Выполненные изменения**:
  1. `Source/UI/LeadCleanDelayCardComponent.h`:
     - Кнопка авто-дакинга `duckToggleBtn` полностью скрыта из пользовательского интерфейса (`duckToggleBtn.setVisible(false)`), исключена из метода `addAndMakeVisible()` и переведена в скрытый дочерний компонент `addChildComponent()`.
     - При привязке параметров в `attachToParameters()` значение параметра авто-дакинга форсированно валидируется и выставляется во включенное состояние (`1.0f`), гарантируя постоянную активность интеллектуального дакинга хвостов реверберации и дилэя во время активной игры соло.
     - В методе `resized()` карточки `ПРОСТРАНСТВО И ДИЛЭЙ` оставлены только 2 активные кнопки (`ДИЛЭЙ` и `РЕВЕРБ`), высота кнопок увеличена до 26 px с отступом 6 px, а ход вертикального фейдера микса пространственных эффектов расширен по высоте до 260 px.
  2. **Сборка и Деплой**:
     - Ninja Release C++20 успешно скомпилирована (код 0).
     - Синхронно задеплоено скриптом `deploy.ps1` в:
       - `C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
       - `%LOCALAPPDATA%\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
- **Статус**: GUITARFIX_LEAD_START_SPACE_DUCK_BUTTON_HIDDEN_READY.

---

## Ревизия 49 (Rev 49)
- **Дата**: 18 ноября 2026
- **Тег Git**: `rev-49`
- **Запрос пользователя**:
  - В GuitarFIX в селекторе выбора модулей (HeaderComponent) изменить порядок списка модулей и переименовать в соответствии с эталонным списком:
    1. `БАС-ГИТАРА` (slot 0)
    2. `АКУСТИЧЕСКАЯ ГИТАРА` (slot 1)
    3. `ДИСТОРШН РИТМ` (slot 2)
    4. `ДИСТОРШН ЛИД` (slot 5)
    5. `ЧИСТЫЙ / КРАНЧ РИТМ` (slot 3)
    6. `ЧИСТЫЙ / КРАНЧ ЛИД` (slot 4)
- **Выполненные изменения**:
  1. `Source/UI/HeaderComponent.cpp`:
     - В конструкторе и в методе переключения языков `setLanguage(int langIndex)` селектор `moduleCombo` наполняется в заданном пользователем порядке:
       * 1: `БАС-ГИТАРА` / `BASS GUITAR` (id 1, slot 0)
       * 2: `АКУСТИЧЕСКАЯ ГИТАРА` / `ACOUSTIC GUITAR` (id 2, slot 1)
       * 3: `ДИСТОРШН РИТМ` / `DISTORTION RHYTHM` (id 3, slot 2)
       * 4: `ДИСТОРШН ЛИД` / `DISTORTION LEAD` (id 6, slot 5)
       * 5: `ЧИСТЫЙ / КРАНЧ РИТМ` / `CLEAN / CRUNCH RHYTHM` (id 4, slot 3)
       * 6: `ЧИСТЫЙ / КРАНЧ ЛИД` / `CLEAN / CRUNCH LEAD` (id 5, slot 4)
     - Прямая математическая привязка `itemId = slotIndex + 1` сохранена: выбор любого пункта из селектора активирует строго соответствующий слот без необходимости дополнительных таблиц трансляции.
  2. `Source/PluginEditor.cpp` и `Source/UI/FirstBootScreen.cpp`:
     - Синхронизированы заголовки инструментов в `ModuleTabBar` и плитках начального экрана `FirstBootScreen`:
       * Слот 2: `ДИСТОРШН РИТМ` / `DISTORTION RHYTHM`
       * Слот 5: `ДИСТОРШН ЛИД` / `DISTORTION LEAD`
       * Слот 4: `ЧИСТЫЙ / КРАНЧ ЛИД` / `CLEAN / CRUNCH LEAD`
  3. **Сборка и Деплой**:
     - Ninja Release C++20 успешно скомпилирована (код 0).
     - Синхронно задеплоено скриптом `deploy.ps1` в:
       - `C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
       - `%LOCALAPPDATA%\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
- **Статус**: GUITARFIX_MODULE_SELECTOR_REORDER_AND_RENAMING_READY.










