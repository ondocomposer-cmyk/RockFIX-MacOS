$src = 'F:\RockFIX\MasterFIX\build\MasterFIX_artefacts\Release\VST3\MasterFIX (ASANOV-SOUND.RU).vst3'
$dst = 'C:\Program Files\Common Files\VST3\MasterFIX (ASANOV-SOUND.RU).vst3'
Copy-Item -Path $src -Destination $dst -Recurse -Force
Write-Host "Success: $(Test-Path $dst)"
