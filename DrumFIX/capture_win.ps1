Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$pinvoke = @"
using System;
using System.Runtime.InteropServices;

public class Win32Find {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }

    public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool EnumWindows(EnumWindowsProc enumProc, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
}
"@
if (-not ([System.Management.Automation.PSTypeName]'Win32Find').Type) {
    Add-Type -TypeDefinition $pinvoke
}

function Capture-ProcessWindow($procId, $outFile) {
    $foundHwnd = [IntPtr]::Zero

    $enumCallback = [Win32Find+EnumWindowsProc]{
        param($hWnd, $lParam)
        $pidOut = 0
        [Win32Find]::GetWindowThreadProcessId($hWnd, [ref]$pidOut)
        if ($pidOut -eq $procId -and [Win32Find]::IsWindowVisible($hWnd)) {
            $rect = New-Object Win32Find+RECT
            [Win32Find]::GetWindowRect($hWnd, [ref]$rect)
            $w = $rect.Right - $rect.Left
            $h = $rect.Bottom - $rect.Top
            if ($w -gt 200 -and $h -gt 200) {
                $script:foundHwnd = $hWnd
                return $false
            }
        }
        return $true
    }

    [Win32Find]::EnumWindows($enumCallback, [IntPtr]::Zero)

    if ($script:foundHwnd -ne [IntPtr]::Zero) {
        [Win32Find]::ShowWindow($script:foundHwnd, 9)
        [Win32Find]::SetForegroundWindow($script:foundHwnd)
        Start-Sleep -Milliseconds 600

        $rect = New-Object Win32Find+RECT
        [Win32Find]::GetWindowRect($script:foundHwnd, [ref]$rect)
        $w = $rect.Right - $rect.Left
        $h = $rect.Bottom - $rect.Top

        $bmp = New-Object System.Drawing.Bitmap($w, $h)
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size($w, $h)))
        $g.Dispose()

        $bmp.Save($outFile, [System.Drawing.Imaging.ImageFormat]::Png)
        $bmp.Dispose()
        Write-Host "Saved $outFile (${w}x${h})"
    } else {
        Write-Host "Window not found for PID $procId"
    }
}

$exe = "F:\RockFIX\DrumFIX\build\DrumFIX_artefacts\Release\Standalone\DrumFIX (ASANOV-SOUND.RU).exe"
$outDir = "C:\Users\Asanov\.gemini\antigravity\brain\b1dbe509-84b7-48b6-adfe-ebac84d8d549"

# 1. Drum Bus view
$p1 = Start-Process -FilePath $exe -ArgumentList "--slot=6" -PassThru
Start-Sleep -Seconds 2
Capture-ProcessWindow $p1.Id "$outDir\drumbus_balance_test.png"
Stop-Process -Id $p1.Id -Force
Start-Sleep -Milliseconds 500

# 2. Room view
$p2 = Start-Process -FilePath $exe -ArgumentList "--slot=5" -PassThru
Start-Sleep -Seconds 2
Capture-ProcessWindow $p2.Id "$outDir\room_view_test.png"
Stop-Process -Id $p2.Id -Force
