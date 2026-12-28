$ErrorActionPreference = "Stop"
$src = "F:\RockFIX\GuitarFIX\build\GuitarFIX_artefacts\Release\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3"
$targetDir = "C:\Program Files\Common Files\VST3"

# Grant write permissions to VST3 folder
icacls "$targetDir\GuitarFIX (ASANOV-SOUND.RU).vst3" /grant "*S-1-1-0:(OI)(CI)F" /T /C

# Remove existing bundle to prevent read-only attribute clashes
Remove-Item -Path "$targetDir\GuitarFIX (ASANOV-SOUND.RU).vst3" -Recurse -Force -ErrorAction SilentlyContinue

# Copy updated bundle
Copy-Item -Path $src -Destination $targetDir -Recurse -Force
"Deploy to Program Files SUCCESS!" | Out-File "F:\RockFIX\GuitarFIX\deploy_log.txt"
