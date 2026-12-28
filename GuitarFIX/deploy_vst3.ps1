$src = "F:\RockFIX\GuitarFIX\build\GuitarFIX_artefacts\Release\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3"
$sysDir = "C:\Program Files\Common Files\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3"
$userDir = "C:\Users\Asanov\AppData\Local\Programs\Common\VST3\GuitarFIX (ASANOV-SOUND.RU).vst3"

function SafeCopyVST3($source, $target) {
    $targetDll = "$target\Contents\x86_64-win\GuitarFIX (ASANOV-SOUND.RU).vst3"
    $sourceDll = "$source\Contents\x86_64-win\GuitarFIX (ASANOV-SOUND.RU).vst3"
    $targetRes = "$target\Contents\Resources\moduleinfo.json"
    $sourceRes = "$source\Contents\Resources\moduleinfo.json"

    if (Test-Path $targetDll) {
        $oldDll = "$targetDll.old"
        if (Test-Path $oldDll) { Remove-Item $oldDll -Force -ErrorAction SilentlyContinue }
        try {
            Copy-Item -Path $sourceDll -Destination $targetDll -Force -ErrorAction Stop
        } catch {
            Write-Host "File locked by DAW host, renaming to .old before copy..."
            Move-Item -Path $targetDll -Destination $oldDll -Force -ErrorAction SilentlyContinue
            Copy-Item -Path $sourceDll -Destination $targetDll -Force
        }
    } else {
        Copy-Item -Path $source -Destination (Split-Path $target) -Recurse -Force
    }

    if (Test-Path $sourceRes) {
        Copy-Item -Path $sourceRes -Destination $targetRes -Force -ErrorAction SilentlyContinue
    }
}

Write-Host "Deploying to System VST3..."
SafeCopyVST3 $src $sysDir

Write-Host "Deploying to User VST3..."
SafeCopyVST3 $src $userDir

Write-Host "Verified files:"
Get-Item "$sysDir\Contents\x86_64-win\GuitarFIX (ASANOV-SOUND.RU).vst3", "$userDir\Contents\x86_64-win\GuitarFIX (ASANOV-SOUND.RU).vst3" | Format-Table FullName, LastWriteTime, Length
