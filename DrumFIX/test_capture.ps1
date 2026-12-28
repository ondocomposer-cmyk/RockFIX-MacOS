Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

function Capture-AppWindow {
    param(
        [string]$ProcessName,
        [string]$OutputFile
    )
    $proc = Get-Process -Name $ProcessName -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $proc) {
        Write-Host "Process $ProcessName not found"
        return
    }
    $h = $proc.MainWindowHandle
    if ($h -eq [IntPtr]::Zero) {
        Write-Host "No MainWindowHandle"
        return
    }

    [DrumFixWin32]::ShowWindow($h, 9)
    [DrumFixWin32]::SetForegroundWindow($h)
    Start-Sleep -Milliseconds 600

    $rect = New-Object DrumFixWin32+RECT
    [DrumFixWin32]::GetWindowRect($h, [ref]$rect)
    $w = $rect.Right - $rect.Left
    $hDim = $rect.Bottom - $rect.Top

    if ($w -le 0 -or $hDim -le 0) {
        Write-Host "Invalid dimensions: ${w}x${hDim}"
        return
    }

    $bmp = New-Object System.Drawing.Bitmap($w, $hDim)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size($w, $hDim)))
    $g.Dispose()

    $bmp.Save($OutputFile, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Host "Captured $OutputFile (${w}x${hDim})"
}

$pinvoke = @"
using System;
using System.Runtime.InteropServices;

public class DrumFixWin32 {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT {
        public int Left, Top, Right, Bottom;
    }
    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")]
    public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
}
"@
if (-not ([System.Management.Automation.PSTypeName]'DrumFixWin32').Type) {
    Add-Type -TypeDefinition $pinvoke
}

$exe = "F:\RockFIX\DrumFIX\build\DrumFIX_artefacts\Release\Standalone\DrumFIX (ASANOV-SOUND.RU).exe"
$outDir = "C:\Users\Asanov\.gemini\antigravity\brain\b1dbe509-84b7-48b6-adfe-ebac84d8d549"

# 1. Drum Bus view
$p1 = Start-Process -FilePath $exe -ArgumentList "--slot=6" -PassThru
Start-Sleep -Seconds 2
Capture-AppWindow -ProcessName "DrumFIX (ASANOV-SOUND.RU)" -OutputFile "$outDir\drumbus_balance_test.png"
Stop-Process -Id $p1.Id -Force
Start-Sleep -Milliseconds 500

# 2. Room view
$p2 = Start-Process -FilePath $exe -ArgumentList "--slot=5" -PassThru
Start-Sleep -Seconds 2
Capture-AppWindow -ProcessName "DrumFIX (ASANOV-SOUND.RU)" -OutputFile "$outDir\room_view_test.png"
Stop-Process -Id $p2.Id -Force
