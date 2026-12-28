$src = 'F:\RockFIX\OthersFIX\build\OthersFIX_artefacts\Release\VST3\RockFIX Others.vst3'
$dest1 = 'C:\Program Files\Common Files\VST3\RockFIX Others.vst3'
$dest2 = Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3\RockFIX Others.vst3'

function Deploy-Vst3 {
    param (
        [string]$SourcePath,
        [string]$DestPath
    )

    if (-not (Test-Path $SourcePath)) {
        Write-Error "Source does not exist: $SourcePath"
        return
    }

    if (-not (Test-Path $DestPath)) {
        New-Item -ItemType Directory -Path $DestPath -Force | Out-Null
    }

    $binName = "RockFIX Others.vst3"
    $destBin = Join-Path $DestPath "Contents\x86_64-win\$binName"
    
    if (Test-Path $destBin) {
        Remove-Item -Force $destBin -ErrorAction SilentlyContinue
        if (Test-Path $destBin) {
            $tmpName = "OthersFIX_old_$([guid]::NewGuid().ToString('N')).tmp"
            Rename-Item -Path $destBin -NewName $tmpName -ErrorAction SilentlyContinue
        }
    }

    $binDir = Join-Path $DestPath "Contents\x86_64-win"
    if (Test-Path $binDir) {
        Get-ChildItem $binDir -Filter "*.tmp" -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
        Get-ChildItem $binDir -Filter "*_old*" -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    }

    Copy-Item -Path (Join-Path $SourcePath "*") -Destination $DestPath -Recurse -Force

    $copiedBin = Join-Path $DestPath "Contents\x86_64-win\$binName"
    $srcBin = Join-Path $SourcePath "Contents\x86_64-win\$binName"
    $srcTime = (Get-Item $srcBin).LastWriteTime
    $dstTime = if (Test-Path $copiedBin) { (Get-Item $copiedBin).LastWriteTime } else { $null }

    Write-Host "Deployed to $DestPath (Timestamp: $dstTime, Matches Source: $($srcTime -eq $dstTime))"
}

Write-Host "Source exists: $(Test-Path $src)"

Deploy-Vst3 -SourcePath $src -DestPath $dest1
Deploy-Vst3 -SourcePath $src -DestPath $dest2

try {
    icacls 'C:\Program Files\Common Files\VST3\RockFIX Others.vst3' /grant '*S-1-1-0:(OI)(CI)F' /T | Out-Null
} catch {}
