@echo off
icacls "C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3" /grant *S-1-1-0:(OI)(CI)F /T
copy /Y "F:\GuitarFIX\build\GuitarFIX_artefacts\Release\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\x86_64-win\GuitarFIX (ASANOV-SOUND.RU).vst3" "C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\x86_64-win\"
copy /Y "F:\GuitarFIX\build\GuitarFIX_artefacts\Release\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\Resources\moduleinfo.json" "C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\Resources\"
copy /Y "F:\GuitarFIX\build\GuitarFIX_artefacts\Release\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\x86_64-win\GuitarFIX (ASANOV-SOUND.RU).vst3" "C:\Users\Asanov\AppData\Local\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\x86_64-win\"
copy /Y "F:\GuitarFIX\build\GuitarFIX_artefacts\Release\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\Resources\moduleinfo.json" "C:\Users\Asanov\AppData\Local\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3\Contents\Resources\"
echo Done.
