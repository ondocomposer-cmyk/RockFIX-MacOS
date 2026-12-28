# MASTERFIX TARGET REGISTRY (ASANOV-SOUND.RU)

Реестр соответствия терминов звукорежиссуры, DSP-методов, APVTS-параметров и компонентов GUI плагина MasterFIX.

| Термин звукорежиссера | APVTS Parameter ID | Диапазон / Ед. | C++ Класс / DSP Метод | Компонент GUI |
| :--- | :--- | :--- | :--- | :--- |
| **ГЛОБАЛЬНАЯ ОФФЛАЙН-КАЛИБРОВКА** | — | Trigger Event | `InterPluginOfflineScanner::executeInstantOfflineScan()` | `StartModuleView::learnBtn` |
| **ОТКАЛИБРОВАННЫХ ТРЕКОВ** | — | Целое число | `InterPluginOfflineScanner::getCalibratedTracksCount()` | `StartModuleView::tracksStatus` |
| **ВЫХОДНОЙ УРОВЕНЬ (MASTER OUT)** | `output_gain` | -60.0 .. +6.0 dB | `juce::SmoothedValue<float>` | `OutputCardComponent::slider` |
| **АППАРАТНЫЙ БАЙПАС** | `master_bypass` | 0 / 1 (Bool) | `PluginProcessor::processBlock` | `HeaderComponent::bypassBtn` |
| **SUB MONO LOCK (120 Hz)** | — | Кроссовер 120 Гц | `MasterFinishingChainDSP::applySubMonoLock` | DSP Core |
| **СЭМПЛ-КЛИППЕР (CEILING 0 dBFS)**| — | -1.0 .. +1.0 | `MasterFinishingChainDSP::processClipping` | DSP Core |
| **ВКЛ/ВЫКЛ РЕВЕРБЕРАЦИИ** | `reverb_enable` | Bool (0 / 1) | `MasterFixAudioProcessor::reverbEnableParam` | `ReverbModuleView::onBtn / offBtn` |
| **РАЗМЕР ПРОСТРАНСТВА** | `reverb_size` | Small / Med / Large | `PlateReverbEngine::setParameters()` | `ReverbModuleView::sizeCombo` |
| **ПРИМЕШИВАНИЕ (WET BLEND)** | `reverb_space_amount`| -60.0 .. 0.0 dB | `juce::SmoothedValue<float> wetGainSmoothed` | `ReverbModuleView::amountSlider` |
| **BPM SYNC СНЕЙР-ХВОСТА** | — | Вычисляемый сек | `MasterFixAudioProcessor::processBlock` | DSP Core |
| **ABBEY ROAD ФИЛЬТР** | — | 180 Hz HPF / 3.2 kHz LPF / 150 Hz Side HPF | `MasterFixDSP::AbbeyRoadFilter` | DSP Core |
| **МЕЖПЛАГИННЫЙ ХАБ РЕВЕРБЕРАЦИИ**| — | Lock-Free RingBuffer | `AsanovSound::InterPluginReverbBus` | Inter-Plugin Shared Memory |
| **ВОКАЛЬНАЯ ШИНА РЕВЕРБЕРАЦИИ** | — | HPF 250 Hz / LPF 6.5 kHz -> Long Plate | `MasterFixDSP::VocalReverbBandpassFilter` | Inter-Plugin Reverb Bus (V4) |
| **ЖАНРОВЫЙ ПРОФИЛЬ МАСТЕР-ШИНЫ**| `genre_profile` | Modern / Rock / Vintage | `MasterFixDSP::MasterBusFoundationDSP` | `StartModuleView::profileCombo` |
| **ИНФРАЗВУКОВОЙ СРЕЗ (MASTER HPF)**| — | 25 .. 31 Hz (18-12 dB/oct) | `MasterBusFoundationDSP::masterHpf` | DSP Core |
| **BASS MONO-MAKER (SIDE HPF)** | — | 95 .. 128 Hz (12 dB/oct) | `MasterBusFoundationDSP::sideMonoHpf` | DSP Core |
| **ФИЛЬТРАЦИЯ УЛЬТРА-ВЕРХА (LPF)** | — | 16.2 .. 19.5 kHz (12 dB/oct) | `MasterBusFoundationDSP::masterLpf` | DSP Core |
| **ВЫРЕЗ МУТИ (CLEAN MUD)** | `clean_mud` | 0.0 .. -3.0 dB (280-320 Hz) | `MasterBusFoundationDSP::midMudFilter` | `StartModuleView::cleanMudSlider` |
| **ВОЗДУХ ШИНЫ (STEREO AIR)** | `stereo_air` | 0.0 .. +3.0 dB (10-12 kHz) | `MasterBusFoundationDSP::sideAirShelf` | `StartModuleView::stereoAirSlider` |
