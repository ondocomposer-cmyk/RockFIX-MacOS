$ErrorActionPreference = "Stop"

$RootDir = "F:\RockFIX"
$LlvmBin = "C:/Users/Asanov/AppData/Local/Microsoft/WinGet/Packages/MartinStorsjo.LLVM-MinGW.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe/llvm-mingw-20260616-ucrt-x86_64/bin"
$CcExe   = "$LlvmBin/cc.exe"
$CxxExe  = "$LlvmBin/c++.exe"
$RcExe   = "$LlvmBin/windres.exe"

$UserVst3Dir = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
$SysVst3Dir  = "C:\Program Files\Common Files\VST3"
$RelVst3Dir  = Join-Path $RootDir "Releases\VST3"

New-Item -ItemType Directory -Force -Path $RelVst3Dir | Out-Null
New-Item -ItemType Directory -Force -Path $UserVst3Dir | Out-Null

$Plugins = @(
    @{ Dir = "DrumFIX";   Bundle = "RockFIX Drum.vst3" },
    @{ Dir = "GuitarFIX"; Bundle = "RockFIX Guitar.vst3" },
    @{ Dir = "VocalFIX";  Bundle = "RockFIX Vocal.vst3" },
    @{ Dir = "OthersFIX"; Bundle = "RockFIX Others.vst3" },
    @{ Dir = "MasterFIX"; Bundle = "RockFIX Master.vst3" }
)

function Copy-VstBundle([string]$Src, [string]$DestDir, [string]$BundleName) {
    $Dest = Join-Path $DestDir $BundleName
    $Old  = "$Dest.old"
    if (Test-Path $Old) { Remove-Item -Recurse -Force $Old -ErrorAction SilentlyContinue }
    if (Test-Path $Dest) {
        try {
            Remove-Item -Recurse -Force $Dest -ErrorAction Stop
        } catch {
            Rename-Item -Path $Dest -NewName "$BundleName.old" -ErrorAction SilentlyContinue
        }
    }
    Copy-Item -Recurse -Force $Src $Dest
}

foreach ($p in $Plugins) {
    $ProjDir  = Join-Path $RootDir $p.Dir
    $BuildDir = Join-Path $ProjDir "build"
    Write-Host "=== Configuring & Building $($p.Dir) (Release) ===" -ForegroundColor Cyan

    if (-not (Test-Path (Join-Path $BuildDir "build.ninja"))) {
        & cmake -S $ProjDir -B $BuildDir -G Ninja `
            -DCMAKE_BUILD_TYPE=Release `
            -DCMAKE_C_COMPILER="$CcExe" `
            -DCMAKE_CXX_COMPILER="$CxxExe"
        if ($LASTEXITCODE -ne 0) { throw "CMake configure failed for $($p.Dir)" }
    }

    & cmake --build $BuildDir --config Release -j 8
    if ($LASTEXITCODE -ne 0) { throw "Build failed for $($p.Dir)" }

    $BuiltVst3 = Join-Path $BuildDir "$($p.Dir)_artefacts\Release\VST3\$($p.Bundle)"
    if (-not (Test-Path $BuiltVst3)) {
        throw "Built VST3 bundle not found: $BuiltVst3"
    }

    Write-Host "  -> Deploying $($p.Bundle) to Releases\VST3 and User VST3..." -ForegroundColor Green
    Copy-VstBundle $BuiltVst3 $RelVst3Dir $p.Bundle
    Copy-VstBundle $BuiltVst3 $UserVst3Dir $p.Bundle

    try {
        if (Test-Path $SysVst3Dir) {
            Copy-VstBundle $BuiltVst3 $SysVst3Dir $p.Bundle
            Write-Host "  -> Deployed $($p.Bundle) to System VST3." -ForegroundColor Green
        }
    } catch {
        Write-Host "  -> System VST3 skipped (no admin rights; User VST3 & Installer payload updated)." -ForegroundColor Yellow
    }
}

Write-Host "=== Packing RockFIX_Payload.zip ===" -ForegroundColor Cyan
$PayloadZip = Join-Path $RootDir "Releases\RockFIX_Payload.zip"
$InstPayloadZip = Join-Path $RootDir "RockFIX_Installer\RockFIX_Payload.zip"
if (Test-Path $PayloadZip) { Remove-Item -Force $PayloadZip }
Compress-Archive -Path (Join-Path $RelVst3Dir "*.vst3") -DestinationPath $PayloadZip -CompressionLevel Optimal
Copy-Item -Force $PayloadZip $InstPayloadZip

# Touch RC file so windres re-embeds updated payload zip
(Get-Item (Join-Path $RootDir "RockFIX_Installer\RockFIX_Resource.rc")).LastWriteTime = Get-Date

Write-Host "=== Building RockFIX_Setup.exe (Release) ===" -ForegroundColor Cyan
$InstDir = Join-Path $RootDir "RockFIX_Installer"
$InstBuildDir = Join-Path $InstDir "build"
if (-not (Test-Path (Join-Path $InstBuildDir "build.ninja"))) {
    & cmake -S $InstDir -B $InstBuildDir -G Ninja `
        -DCMAKE_BUILD_TYPE=Release `
        -DCMAKE_C_COMPILER="$CcExe" `
        -DCMAKE_CXX_COMPILER="$CxxExe" `
        -DCMAKE_RC_COMPILER="$RcExe"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed for RockFIX_Installer" }
}
& cmake --build $InstBuildDir --config Release -j 8
if ($LASTEXITCODE -ne 0) { throw "Build failed for RockFIX_Installer" }

$BuiltExe = Join-Path $InstBuildDir "RockFIX_Setup_artefacts\Release\RockFIX Setup.exe"
$RelExe   = Join-Path $RootDir "Releases\RockFIX_Setup.exe"
Copy-Item -Force $BuiltExe $RelExe

Write-Host "=== ALL DONE! Releases ready in $RootDir\Releases ===" -ForegroundColor Green
