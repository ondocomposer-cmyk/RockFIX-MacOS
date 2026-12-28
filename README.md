# RockFIX Audio Suite (ASANOV-SOUND.RU)

Единая рабочая папка сборки, разработки и публикации линейки VST3/Standalone плагинов **RockFIX** (`Drum`, `Guitar`, `Vocal`, `Others`, `Master`).

## Структура `F:\RockFIX`

- `DrumFIX/` — **RockFIX Drum.vst3** (7 модулей: Kick, Snare, Toms, Hi-Hat, Overheads, Room, Drum Bus)
- `GuitarFIX/` — **RockFIX Guitar.vst3** (8 модулей: Bass, Ac Gtr, Rhy Dist, Clean/Crunch, Lead Clean/Crunch, Lead Dist, Ac Bus, Dist Bus)
- `VocalFIX/` — **RockFIX Vocal.vst3** (VocalRider, Aggressive, Melodic, Backing/Harmony, Space)
- `OthersFIX/` — **RockFIX Others.vst3** (Piano, Organ, Strings, Synth Pad, Synth Lead)
- `MasterFIX/` — **RockFIX Master.vst3** (Smart VCA Group Mixer, Master Space, Global Offline Scanner, Match/Stereo/Master DSP)
- `RockFIX_Installer/` — Установщик Windows (`RockFIX_Setup.exe`) со встроенным `RockFIX_Payload.zip`
- `Releases/` — Готовые артефакты для публикации:
  - `Releases\VST3\RockFIX *.vst3`
  - `Releases\RockFIX_Payload.zip`
  - `Releases\RockFIX_Setup.exe`
- `Docs/` — Документация линейки и описания параметров
- `Manual_Screenshots/` — Скриншоты и графические ассеты для руководства
- `AGENTS.md`, `REVISIONS_SUITE.md`, `.agents/skills/vst-fix-series/` — Стандарты разработки и реестр ревизий

## Полная сборка плагинов, деплой и упаковка установщика

```powershell
powershell -ExecutionPolicy Bypass -File F:\RockFIX\build_all_and_installer.ps1
```
