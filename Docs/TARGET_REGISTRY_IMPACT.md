# РЕЕСТР ЦЕЛЕВЫХ ФАЙЛОВ И МЕТОДОВ GUITARFIX (ASANOV-SOUND.RU)

Этот реестр является официальной картой соответствия между пользовательскими формулировками (терминами звукорежиссёра/пользователя) и конкретными файлами, классами и методами кодовой базы. Любая правка агента выполняется строго точечно по этому реестру.

---

## 1. Карта пользовательских понятий $\leftrightarrow$ Исходный код

| Элемент в словах пользователя | Целевой файл | Целевой класс / Метод / Переменная | Назначение |
|---|---|---|---|
| **Логотип в шапке / верхний логотип** | `Source/UI/HeaderComponent.cpp`<br>`Source/UI/LogoImageData.h` | `HeaderComponent::paint()`, `getGuitarFixLogoImage()`, `guitarFixLogoPngData` | Отрисовка фирменного хромированного логотипа "Guitar FIX / ASANOV-SOUND.RU" |
| **Картинка напротив названия модуля / Иконка инструмента** | `Source/UI/ModuleTabBar.cpp`<br>`Source/Common/GuitarIconImages.h` | `ModuleTabBar::loadIconForSlot()`, `ModuleTabBar::paint()`, `GuitarIconImages::getIconForSlot()` | Отображение 3D-изображения активной гитары на прозрачном фоне |
| **Стартовое окно первого запуска (выбор инструмента)** | `Source/UI/FirstBootScreen.cpp`<br>`Source/UI/FirstBootScreen.h` | `FirstBootScreen`, `InstrumentTile::paint()`, `onInstrumentSelected` | Экран с плитками: Бас, Акустика, Ритм, Лид, Акуст. шина, Перегруз шина |
| **График Bass EQ / дисплей эквалайзера** | `Source/UI/VisualizerComponent.cpp`<br>`Source/UI/VisualizerComponent.h` | `VisualizerComponent::drawEqualizer()`, `drawDynamicEQCurve()`, `setEQBands()` | Интерактивный дисплей кривой эквалайзера с разноцветными узлами частот |
| **Фейдеры Bass EQ снизу вверх (0 снизу, максимум вверху)** | `Source/UI/BassView.cpp`<br>`Source/DSP/BassEqualizerDSP.h` | `BassView::BassView()`, `BassEqualizerDSP::processBlock()`, `eqBody`, `eqDebox`... | Направление и диапазон ползунков частотных полос эквалайзера |
| **Фейдеры сатурации (Лязг ладов / Перегруз)** | `Source/UI/BassView.cpp`<br>`Source/DSP/BassSaturationDSP.h` | `BassView::setTab(2)`, `satClank`, `satGrit`, `BassSaturationDSP::process()` | Параллельная монолитная сатурация в центре микса: атака медиатора SansAmp Clank и студийный овердрайв Darkglass B7K с эмуляцией 8x10 кабинета (3.8 кГц LPF), Sub Mono Lock (<180 Гц) и автокомпенсацией громкости без перекоса панорамы |
| **Компрессор баса / названия по ощущениям** | `Source/UI/BassView.cpp`<br>`Source/DSP/BassCompressorDSP.h` | `BassView::setTab(3)`, `compDensity` («ПЛОТНОСТЬ») | Студийный VCA/FET компрессор: атака 20 мс (скрыта), релиз 85 мс (скрыт), ratio 4:1 (скрыто), регулировка сжатия 4-10 дБ («ПЛОТНОСТЬ») |
| **Кнопка калибровки входа бас-гитары (INPUT BALANCE)** | `Source/UI/BassCompInfoCard.h`<br>`Source/PluginProcessor.cpp` | `BassCompInfoCard`, `BalanceActionButton`, `triggerBassInputCalibration()`, `setBassInputTrimDb()` | Замер пикового уровня бас-гитары за 5 секунд, выравнивание в оптимум -12 dBFS для идеальной работы всей цепи |
| **Скрытая закрывающая цепь бас-гитары (Finishing Chain)** | `Source/DSP/BassFinishingChainDSP.h`<br>`Source/PluginProcessor.cpp` | `BassFinishingChainDSP::process()`, `finishingChain` | 5-звенная скрытая мастер-обработка баса: 1) Sub HPF 22 Гц 18 дБ/окт; 2) Bell 450 Гц (-2.5 дБ, Q=1.35); 3) High Cut LPF 7.2 кГц 12 дБ/окт; 4) Bass Mono-Maker (Side-HPF 110 Гц 12 дБ/окт); 5) Soft-Clipper True-Peak потолок -1.0 dBFS (0.89125 linear) |
| **Ритм дисторшн: вкладка START (Панорама + INPUT BALANCE)** | `Source/UI/RhythmView.cpp`<br>`Source/UI/RhythmStartCard.h`<br>`Source/UI/RhythmStartCalibCard.h`<br>`Source/DSP/RhythmTrackPanDSP.h` | `RhythmView`, `RhythmStartCard`, `RhythmStartCalibCard`, `triggerRhythmInputCalibration()`, `setRhythmInputTrimDb()` | Вкладка START для ритм-гитары: слева выбор режима трека (Левая 90% L, Правая 90% R, Одиночный псевдостерео), в центре карточка калибровки входа INPUT BALANCE (автокалибровка в оптимум -12 dBFS для стека 5150 и TS808 с обратным отсчетом 5 сек), справа выходная мастер-карта 130 px |
| **Ритм дисторшн: Скрытый стек 5150 + V30 (R-121 / SM57)** | `Source/DSP/Neural5150Engine.h`<br>`Source/DSP/RhythmGuitarAmpCabDSP.h` | `Neural5150Engine`, `RhythmGuitarAmpCabDSP` | Скрытая мастер-обработка ритм-гитары: стек Peavey 5150 / 6505 / Dual Rectifier + TS808 Screamer pre-boost + 4x12 Celestion Vintage 30. Dual-Mic разделение: Левая = Royer R-121 Ribbon Cone Off-Axis 45° (2-3 см), Правая = Shure SM57 Cap Edge On-Axis (0.5-1 см) |
| **Ритм-дисторшн: Уравниватель громкости (L/R Level Balancer)** | `Source/DSP/RhythmLevelBalancerDSP.h`<br>`Source/Common/InterPluginRhythmHub.h` | `RhythmLevelBalancerDSP::process()`, `getDifferentialTrimDb()`, `postLeftRms()` | Автоматическое непрерывное выравнивание RMS энергии между левым (SM57) и правым (R-121) каналами для одиночного трека и межплагинных треков |
| **Ритм-дисторшн: Синхронизация Мастер-выхода и EQ (Inter-Plugin Sync)** | `Source/Common/InterPluginRhythmHub.h`<br>`Source/PluginProcessor.cpp` | `syncRhythmParamToOtherInstances()`, `applySyncedRhythmParam()`, `broadcastParam()` | Потокобезопасная синхронизация Master Output и параметров 4-полосного EQ между всеми открытыми плагинами GuitarFIX в режиме Ритм-дисторшн |
| **Ритм-дисторшн: Сайдчейн со снейром (Snare Ducker 3.9 кГц)** | `Source/DSP/SnareGuitarDuckerDSP.h`<br>`Source/DSP/InterPluginSnareBus.h`<br>`Source/UI/RhythmView.cpp`<br>`Source/UI/VisualizerComponent.cpp` | `SnareGuitarDuckerDSP::process()`, `InterPluginSnareBus`, `VisualizerComponent::drawSidechainView()` | Межплагинный динамический вырез 3.9 кГц (до -4.5 дБ) при ударе снейра из DrumFIX для кристальной читаемости атак |
| **Ритм-дисторшн: Вкладка EQ (4 хирургических полосы + Hardcoded DSP)** | `Source/DSP/RhythmEqualizerDSP.h`<br>`Source/UI/RhythmView.cpp` | `RhythmEqualizerDSP::process()`, `RhythmView::setTab(2)`, `eqTight`, `eqClarity`, `eqDepth`, `eqBite` | 75 Гц 18 дБ/окт Sub HPF, 11.5 кГц 12 дБ/окт High Cut, 4.1 кГц фиксированный notch, Контроль Palm Mute (105 Гц dynamic bell), Очистка (280 Гц), План (1.3 кГц), Скрежет (2.8 кГц) |
| **Ритм-дисторшн: Пост-EQ динамический тракт (Dynamic Tight + Glue + Drive)** | `Source/DSP/RhythmDynamicTightDSP.h`<br>`Source/DSP/RhythmBusGlueCompressorDSP.h`<br>`Source/DSP/RhythmConsoleSaturationDSP.h`<br>`Source/DSP/VocalGuitarDuckerDSP.h` | `RhythmDynamicTightDSP`, `RhythmBusGlueCompressorDSP`, `RhythmConsoleSaturationDSP`, `VocalGuitarDuckerDSP` | Скрытая 4-каскадная динамическая цепь под капотом: динамический Palm Mute Tight 105 Гц, Vocal Ducker 2.2 кГц, Bus Glue компрессор (HPF 90 Гц, 2.5:1), трансформаторный сатуратор Neve/API и софт-клиппер -1.5 dBFS |
| **Сайдчейн с бочкой (Dynamic Resonance Ducker)** | `Source/DSP/DynamicResonanceDucker.h`<br>`Source/DSP/InterPluginKickBus.h` | `DynamicResonanceDucker::process()`, `InterPluginKickBus::readLatestKickSample()` | Автоматический вырез резонанса 65 Гц при ударе бочки из DrumFIX |
| **Сохранение настроек при закрытии плагина** | `Source/PluginProcessor.cpp` | `GuitarFixAudioProcessor::getStateInformation()`, `setStateInformation()` | Сериализация ValueTree, выбранного модуля, режима первого запуска |
| **Зависание Cakewalk Sonar при закрытии** | `Source/PluginEditor.cpp`<br>`Source/UI/BassView.h`<br>`Source/UI/PlaceholderView.h` | `GuitarFixAudioProcessorEditor::~GuitarFixAudioProcessorEditor()`, `BassView::~BassView()`, `stopTimer()` | Корректный сброс таймеров (30 Гц), `SliderAttachment` и дочерних вью |
| **Переключение языков (RUS / ENG)** | `Source/Common/Localization.h`<br>`Source/UI/BassView.cpp` | `Localization::setLanguage()`, `BassView::updateTexts()`, `updateLanguage()` | Мгновенный перевод интерфейса без смешения языков в скобках |
| **Шина выходного уровня (Master Output)** | `Source/UI/OutputCardComponent.cpp`<br>`Source/UI/OutputCardComponent.h` | `OutputCardComponent`, `attachToParameter()`, `setLevels()` | Регулятор Master Output с двухканальным стерео-пикметром |

---

## 2. Правила инкрементальной сборки и проверки

1. **Компиляция:**
   ```powershell
   cmake --build F:\GuitarFIX\build --config Release --target "GuitarFIX (ASANOV-SOUND.RU)_VST3"
   ```
2. **Деплой VST3 в рабочие каталоги:**
   - Системный каталог (приоритетный для Cakewalk Sonar):
     `C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
   - Пользовательский каталог:
     `C:\Users\Asanov\AppData\Local\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3`
3. **Автоматический тест графики и закрытия процесса:**
   Запуск `capture_rev13.py` с проверкой создания PNG-скриншотов и чистого кода выхода 0 без зависших потоков.
