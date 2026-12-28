$src = "F:\RockFIX\DrumFIX\build\DrumFIX_artefacts\Release\VST3\RockFIX Drum.vst3"
$dstSys = "C:\Program Files\Common Files\VST3\RockFIX Drum.vst3"
$dstUser = "C:\Users\Asanov\AppData\Local\Programs\Common\VST3\RockFIX Drum.vst3"

function SafeDeploy($source, $target) {
    $nested = "$target\RockFIX Drum.vst3"
    if (Test-Path $nested) {
        Remove-Item $nested -Recurse -Force -ErrorAction SilentlyContinue
    }

    $sourceDll = "$source\Contents\x86_64-win\RockFIX Drum.vst3"
    $targetDll = "$target\Contents\x86_64-win\RockFIX Drum.vst3"
    $sourceRes = "$source\Contents\Resources\moduleinfo.json"
    $targetRes = "$target\Contents\Resources\moduleinfo.json"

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

Write-Host "Deploying RockFIX Drum to System VST3..."
SafeDeploy $src $dstSys

Write-Host "Deploying RockFIX Drum to User VST3..."
SafeDeploy $src $dstUser

Write-Host "RockFIX Drum deployed successfully:"
Get-Item "$dstSys\Contents\x86_64-win\RockFIX Drum.vst3", "$dstUser\Contents\x86_64-win\RockFIX Drum.vst3" | Format-Table FullName, LastWriteTime, Length
