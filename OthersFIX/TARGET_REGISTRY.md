# TARGET_REGISTRY: OthersFIX (ASANOV-SOUND.RU)

Реестр терминов звукорежиссера и архитектурных связей для плагина OthersFIX.

| Термин интерфейса (RUS / ENG) | Файл реализации | Метод / Класс / Переменная | Назначение |
| :--- | :--- | :--- | :--- |
| **ФОРТЕПИАНО / PIANO** | `PluginProcessor.cpp` | `OthersFixAudioProcessor::setPreset(0)` | Пресет рояля/пианино: Mid-Side Focus, HPF 80 Гц, De-Mud -3.0 дБ, Attack 30 мс |
| **ОРГАН / ORGAN** | `PluginProcessor.cpp` | `OthersFixAudioProcessor::setPreset(1)` | Пресет органа: Wide Bed 65%, HPF 100 Гц, High Cut 14 кГц, Attack 20 мс |
| **СТРУННЫЕ / STRINGS** | `PluginProcessor.cpp` | `OthersFixAudioProcessor::setPreset(2)` | Пресет струнного ансамбля: Wide Bed 65%, HPF 120 Гц, Attack 12 мс, Release 200 мс |
| **СИНТ ПЭД / SYNTH PAD** | `PluginProcessor.cpp` | `OthersFixAudioProcessor::setPreset(3)` | Пресет атмосферного пэда: Wide Bed 65%, HPF 130 Гц, High Cut 12 кГц, Release 250 мс |
| **СИНТ ЛИД / SYNTH LEAD** | `PluginProcessor.cpp` | `OthersFixAudioProcessor::setPreset(4)` | Пресет соло-синтезатора: Mono Focus, HPF 140 Гц, Attack 25 мс, Release 90 мс |
| **ШИРОКАЯ ПОДЛОЖКА / WIDE BED** | `DSP/OthersStyleStageDSP.h` | `OthersStyleStageDSP::setPanMode(0)` | Матрица постоянной мощности 65% L/R без фазовых искажений при сложении в моно |
| **MID-SIDE ФОКУС / MID-SIDE FOCUS** | `DSP/OthersStyleStageDSP.h` | `OthersStyleStageDSP::setPanMode(1)` | Ослабление Mid на -2.5 дБ и подъем Side на +1.5 дБ для расчистки кармана вокала и снейра |
| **МОНО / СОЛО / MONO FOCUS** | `DSP/OthersStyleStageDSP.h` | `OthersStyleStageDSP::setPanMode(2)` | Монофонический прямой тракт с позиционированием 35% L / Center / 35% R |
| **СРЕЗ НИЗА / LOW CUT** | `DSP/OthersEqMatrixDSP.h` | `OthersEqMatrixDSP::setLowCut` | Фильтр Баттерворта 18 дБ/окт (80..160 Гц) для изоляции от бочки и бас-гитары |
| **ДЕ-МАД / DE-MUD** | `DSP/OthersEqMatrixDSP.h` | `OthersEqMatrixDSP::setDeMud` | Динамический Bell-фильтр на 400 Гц ($Q = 1.4$, срез до -5.0 дБ) в полосе ритм-гитар |
| **СРЕЗ ВЕРХА / HIGH CUT** | `DSP/OthersEqMatrixDSP.h` | `OthersEqMatrixDSP::setHighCut` | Срез синтезаторного зуда LPF 12 дБ/окт (16.0..10.5 кГц) для сохранения воздуха оверхедов |
| **ДАКИНГ ВОКАЛА / VOCAL DUCK** | `DSP/OthersEqMatrixDSP.h` | `OthersEqMatrixDSP::setVocalDuckEnabled` | Межплагинный сайдчейн от `InterPluginVocalBus` (подавление 2.2 кГц на -2.5 дБ) |
| **ДАКИНГ СНЕЙРА / SNARE DUCK** | `DSP/OthersEqMatrixDSP.h` | `OthersEqMatrixDSP::setSnareDuckEnabled` | Межплагинный сайдчейн от `InterPluginSnareHitBus` (прижатие 3.5 кГц на -3.0 дБ на 20 мс) |
| **ПЛОТНОСТЬ / DENSITY** | `DSP/OthersCompDSP.h` | `OthersCompDSP::setDensity` | Редукция 0..-8 дБ (Ratio 3:1) с компенсацией громкости $Gain = 10^{(\text{GR} \times 0.70 / 20)}$ |
| **АТАКА / ATTACK** | `DSP/OthersCompDSP.h` | `OthersCompDSP::setAttackMs` | Время атаки 10..35 мс для контроля транзиентов и молоточковой атаки пианино |
| **РЕЛИЗ / RELEASE** | `DSP/OthersCompDSP.h` | `OthersCompDSP::setReleaseMs` | Время восстановления 80..250 мс с адаптацией под BPM трека |
| **SC HPF 120 Гц** | `DSP/OthersCompDSP.h` | `OthersCompDSP::detectorHpf` | Неотключаемый фильтр 120 Гц в детекторе компрессора (защита от пампинга басов) |
| **SUB CUT 30 Гц & MONO 100 Гц** | `DSP/OthersMasterOutputDSP.h` | `OthersMasterOutputDSP::subCutHpf` | Защитный саб-фильтр 30 Гц (18 дБ/окт) и Side Mono Lock 100 Гц |
| **МАСТЕР ВЫХОД / OUTPUT** | `DSP/OthersMasterOutputDSP.h` | `OthersMasterOutputDSP::setOutputGainDb` | Вертикальный мастер-фейдер ($-\infty \dots +6.0\text{ дБ}$) со стерео-пикметрами 350 мс |
| **TRUE PEAK CEILING** | `DSP/OthersMasterOutputDSP.h` | `std::clamp(s, -0.89125f, 0.89125f)` | Аппаратный софт-клиппер на уровне -1.0 dBFS True Peak |
