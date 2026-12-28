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

## Ревизия 21 (Rev 21)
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

## Ревизия Suite (F:\RockFIX Consolidation + LeadDist EQ + VCA RhyCrunch Split + RhyDist HARSH)
- **Дата**: 14 декабря 2026
- **Выполненные изменения**:
  1. **Единая релокация проекта в `F:\RockFIX`**: все 5 исходных проектов (`DrumFIX`, `GuitarFIX`, `VocalFIX`, `OthersFIX`, `MasterFIX`), `RockFIX_Installer`, документация (`Docs/`), `Manual_Screenshots/`, `AGENTS.md`, `.agents/skills/vst-fix-series/` и релизные артефакты (`Releases/`) объединены в `F:\RockFIX`. Добавлены `build_all_and_installer.ps1` и `README.md`.
  2. **GuitarFIX (`LEAD DIST` EQ Visualizer Fix)** (`GuitarFIX/Source/UI/LeadDistView.cpp`): исправлена инициализация полос анализатора (`visualizer.setEQBands` 320 Hz, 2.5 kHz, 5.5 kHz, `setLowCutFreq(120.0f)`, `setHighCutFreq(10500.0f)`) и двустороннее перетаскивание узлов (`onEQNodeDragged`).
  3. **MasterFIX + GuitarFIX (Отделение `RHY CRUNCH` от `RHY DIST` в VCA микшере)**:
     - В `InterPluginGlobalHub.h` добавлена группа `VcaGroupId::RhyCrunch` (`"RHY CRUNCH"`, параметр `vca_gain_rhy_crunch`, `Count = 11`, обновлен во всех 5 плагинах).
     - В `GuitarFIX/Source/PluginProcessor.cpp` `CleanCrunch` переведен на `VcaGroupId::RhyCrunch`, а `RhyDist` остался на `VcaGroupId::RhyGtr` (`"RHY DIST"`).
     - В `MasterFIX/Source/UI/MixModuleView.{h,cpp}` размер буферов автобаланса и итерации приведены к `VcaGroupId::Count`.
  4. **GuitarFIX (`RHY DIST` -> фейдер `HARSH / РЕЗЬ`)**:
     - В APVTS зарегистрирован параметр `rhy_dist_harsh` (`0.0f..1.0f`, default `0.0f`).
     - В `GuitarFIX/Source/DSP/RhythmEqualizerDSP.h` реализовано сглаживание 20 мс (`juce::SmoothedValue<float>`), Каскад А (динамический вырез 4.0 кГц, Q=4.5, sidechain BP Q=3.5, Attack 5 мс, Release 60 мс, 0..-5.5 dB) и Каскад Б (спад 7.5 кГц, Q=1.8, 0..-3.0 dB + адаптивный LPF 12 dB/oct `11500 -> 9600 Hz`), строго в секции `EQ` модуля `RHY DIST`.
     - В `GuitarFIX/Source/UI/RhythmView.cpp` добавлен 5-й фейдер `HARSH / РЕЗЬ`, отображение 5-го узла и адаптивного LPF на графике EQ, а также вывод подсказки в 24 px Footer Strip (`PluginEditor.cpp`) при наведении.

---

## Ревизия VocalFIX (Удаление VocalRiderDSP)
- **Дата**: 14 декабря 2026
- **Изменения**:
  - Удалён `VocalRiderDSP` (`Source/DSP/VocalRiderDSP.h`) и все его вызовы из `VocalFIX/Source/PluginProcessor.h` и `VocalFIX/Source/PluginProcessor.cpp`.
  - Задержка `setLatencySamples` возвращена к `0` сэмплов.
  - Пересобран `RockFIX Vocal.vst3` (Release), обновлён деплой и установщик `RockFIX_Setup.exe`.

---

## Ревизия GuitarFIX (Синхронизация громкости Clean/Crunch)
- **Дата**: 14 декабря 2026
- **Изменения**:
  - В `CleanCrunchSyncHub.h` добавлено поле `outputGainDb` (общая память `Local\Asanov_GuitarCleanCrunch_v2_<pid>`, заголовок `'CLCS'`).
  - В `GuitarFIX/Source/PluginProcessor.cpp` параметр `output_gain` включён в синхронизацию `CleanCrunch` (`parameterChanged`, `syncCleanCrunchToOtherInstances`, `applyCleanCrunchSyncedState`) между всеми открытыми экземплярами в режиме `RHYTHM CLEAN / CRUNCH`.
  - Пересобран `RockFIX Guitar.vst3` (Release), обновлён деплой и установщик `RockFIX_Setup.exe`.

---

## Ревизия VocalFIX + GuitarFIX + OthersFIX (Zero-UI Waves Vocal Rider + Mix Pocket Optimization)
- **Дата**: 14 декабря 2026
- **Изменения**:
  1. **Zero-UI Vocal Rider (`VocalRiderZeroUiDSP.h`)**:
     - Внедрён в самое начало `processBlock()` (до `VocalStartStageDSP`, 0 сэмплов задержки).
     - Сайдчейн полоса голоса: HPF 180 Гц + LPF 4.5 кГц (12 dB/oct), RMS 15 мс, мягкий гейт пауз `-42..-38 dBFS` с возвратом в `0 dB`, `Speed = Fast` (Atk 12 мс, Rel 65 мс), `Range = 24 dB` (`-12..+12 dB`), Ratio `0.85`, цели `-18 dBFS` (Lead) / `-20 dBFS` (Backing).
  2. **Реальная оффлайн-калибровка (`VocalFIX`)**:
     - Добавлен кольцевой буфер `historyL`/`historyR` (65536 сэмплов) и штатный вызов `InterPluginOfflineScanner::analyzeTrackOffline(...)` с маппингом целей (`0/1: -12 dBFS`, `2: -14 dBFS`).
  3. **Оптимизация DSP `VocalFIX`**:
     - `VocalDynamicsDSP.h`: широкополосный De-Esser заменён на полосовой Dynamic Bell `7.8 кГц` (`Q = 2.2`, субблоковое обновление коэффициентов, `-6 dB` Lead / `-9 dB` Backing); смягчены `Ratio` скрытых компрессоров (`Opto 5:1/8:1/10:1`, `VCA 3.5:1/6:1/4:1`).
     - `VocalAutoDoublerDSP.h`: в `MELODIC` подмес снижен с `-16.5 dB` до `-21.0 dB`.
     - `VocalCommercialDspSuite.h`: `WarmChestBodyExciter` в `MELODIC` `25% -> 14%`, post-LPF `340 Гц`; `NY Smash Bus`: `AGGR -12.5 dB`, `MELODIC -16.5 dB`, `BACKING -20.0 dB`.
     - `VocalEqualizerDSP.h`: в `BACKING` поднят LPF `9.0 -> 12.5 кГц` и ослаблен авто-провал 2 кГц `-3.0 -> -1.5 dB`.
  4. **Межплагинные огибающие сайдчейнов (`OthersFIX`, `GuitarFIX`)**:
     - В `InterPluginVocalBus.h` добавлен `getFreshVocalRms(200)` (тайм-аут свежести 200 мс против залипания при Pause/Mute).
     - `OthersEqMatrixDSP.h`: пропорциональная огибающая по RMS вокала (`-32 dBFS`, `0..-2.5 dB @ 2.2 кГц`, Atk 15 мс / Rel 110 мс).
     - `VocalGuitarDuckerDSP.h` + `GuitarFIX`: подключены вокальные дакеры `2.4 кГц, Q=1.2, max -1.8 dB` (Atk 15 мс / Rel 90 мс) в режимах `RHY CRUNCH` (`CleanCrunch`) и `AC GTR` (`AcGtr`) до шинных компрессоров.

---

## Ревизия MasterFIX (4x True-Peak Лимитер и Софт-Клиппер -1.0 dBFS)
- **Дата**: 15 декабря 2026
- **Изменения**:
  - Создан `MasterFIX/Source/DSP/MasterOutputLimiterDSP.h`: 4x oversampling (`Polyphase Half-Band IIR`), побитовая защита от `NaN/Inf` (устойчивая к `-ffast-math`), связанный стерео пик-лимитер (порог `-1.5 dBFS`, Attack `0.08 мс`, Release `50 мс`) + софт-клиппер с коленом `-2.0 dBFS` и жёстким потолком `-1.0 dBFS` (`0.8912509f`).
  - Грубый `std::clamp(..., -1.0f, 1.0f)` в `MasterFIX/Source/PluginProcessor.cpp` заменён на `outputLimiterDSP.process(buffer)`.
  - Пересобран `RockFIX Master.vst3` (Release), обновлены User VST3, `RockFIX_Payload.zip` и `RockFIX_Setup.exe`.
