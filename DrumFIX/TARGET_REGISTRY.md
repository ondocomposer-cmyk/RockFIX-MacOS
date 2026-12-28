# РЕЕСТР ЦЕЛЕВЫХ ФАЙЛОВ И МЕТОДОВ DRUMFIX (ASANOV-SOUND.RU)

Этот реестр является официальной картой соответствия между пользовательскими формулировками (терминами звукорежиссёра/пользователя) и конкретными файлами, классами и методами кодовой базы. Любая правка агента выполняется строго точечно по этому реестру.

---

## 1. Карта пользовательских понятий $\leftrightarrow$ Исходный код

| Элемент в словах пользователя | Целевой файл | Целевой класс / Метод / Переменная | Назначение |
|---|---|---|---|
| **Укротитель проникновения щелчка малого барабана в тарелки (Smart Snare Bleed Tamer)** | `Source/SubPlugins/OverFix/DSP/OverFixDSP.h` | `OverFix::SnareBleedDucker`, `processSample()`, `checkSnareTrigger()` | Узкополосный сверхбыстрый динамический сайдчейн-дакер: подавление 3.2–4.8 кГц на -4.5...-6.0 dB в течение 15–25 мс при ударе малого барабана во всех режимах оверхедов (ALL CYMBALS, CRASH L, CRASH R, RIDE, CHINA/SPLASH) без накачки тарелок |
| **Межплагинная шина триггера удара малого барабана (Inter-Plugin Snare Trigger Bus)** | `Source/InterPluginSnareHitBus.h`<br>`Source/Common/InterPluginSnareHitBus.h` | `AsanovSound::InterPluginSnareHitBus`, `registerSnareHit()`, `consumeHitIfUpdated()` | Потокобезопасная lock-free шина в разделяемой памяти DAW (PID-изолированная) для мгновенной трансляции удара и велосити от Snare к любым приемникам Overheads |
| **Детектор атаки малого барабана (Snare Transient Onset Detector)** | `Source/SubPlugins/SnareFix/PluginProcessor.cpp` | `SnareFixAudioProcessor::processBlock()`, `hitDetected`, `registerSnareHit()` | Определение момента удара малого барабана с порогом -30 dBFS и защитным удержанием 30 мс, нормализация велосити и отправка в InterPluginSnareHitBus |
| **Оверхеды: Срез низких частот (Cut Kick / Cut Snare)** | `Source/SubPlugins/OverFix/DSP/OverFixDSP.h` | `OverFixDSP::process()`, `inputHpf2ndL`, `inputHpf1stL` | Фильтры высоких частот: 140 Гц при Cut Kick, 550 Гц при Cut Snare |
| **Оверхеды: Вкладка START (5 режимов тарелок)** | `Source/SubPlugins/OverFix/DSP/OverFixDSP.h`<br>`Source/UI/OverheadsView.cpp` | `cMode`: ALL CYMBALS (0), CRASH L (1), CRASH R (2), RIDE (3), CHINA / SPLASH (4) | Профили эквализации и панорамирования тарелок с сохранением нативного стерео в ALL CYMBALS |
| **Оверхеды: Компрессор PUMP** | `Source/SubPlugins/OverFix/DSP/OverFixDSP.h` | `OverFixDSP::compScHpfL`, `compEnvDb`, `pumpSmoothed` | FET-компрессор 4:1 с фильтром детектора 150 Гц, защищенный сайдчейн-дакером от ложного срабатывания на снейр |
| **Оверхеды: Эксцитер SIZZLE** | `Source/SubPlugins/OverFix/DSP/OverFixDSP.h` | `OverFixDSP::sizzleHpf2ndL`, `oversampler`, `sparkleSmoothed` | Параллельный 2x оверсемплированный сатуратор верхних частот (> 5 кГц) с защитой от щелчков снейра |
| **Лимитер оверхедов (Final Limiter)** | `Source/SubPlugins/OverFix/DSP/FinalLimiterDSP.h` | `OverFix::FinalLimiterDSP`, `process()` | Lookahead True Peak лимитер с режимами SMART/HARD/OFF |
| **Межплагинная шина Drum Bus (InterPluginDrumBus)** | `Source/InterPluginDrumBus.h` | `AsanovSound::InterPluginDrumBus` | Суммирование каналов ударных для мастер-балансировки |
| **Межплагинный сбор реверберации (InterPluginReverbBus)** | `Source/Common/InterPluginReverbBus.h` | `AsanovSound::InterPluginReverbBus` | Посыл сухих сигналов в MasterFIX Reverb (Snare -> Long Plate, Toms/OH/Hat -> Short Plate) |
