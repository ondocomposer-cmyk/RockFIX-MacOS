import subprocess, time, ctypes, os
from ctypes import wintypes
from PIL import Image

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
out_dir = r"C:\Users\Asanov\.gemini\antigravity\brain\b1dbe509-84b7-48b6-adfe-ebac84d8d549"
exe_path = r"F:\RockFIX\MasterFIX\build\MasterFIX_artefacts\Release\Standalone\MasterFIX (ASANOV-SOUND.RU).exe"

def capture_window(target_h, filename):
    rect = wintypes.RECT()
    user32.GetClientRect(target_h, ctypes.byref(rect))
    w = rect.right - rect.left
    h = rect.bottom - rect.top

    hdc_wnd = user32.GetDC(target_h)
    hdc_mem = gdi32.CreateCompatibleDC(hdc_wnd)
    hbm = gdi32.CreateCompatibleBitmap(hdc_wnd, w, h)
    gdi32.SelectObject(hdc_mem, hbm)

    PW_RENDERFULLCONTENT = 0x00000002
    res = user32.PrintWindow(target_h, hdc_mem, PW_RENDERFULLCONTENT)
    if not res:
        gdi32.BitBlt(hdc_mem, 0, 0, w, h, hdc_wnd, 0, 0, 0x00CC0020)

    class BITMAPINFOHEADER(ctypes.Structure):
        _fields_ = [
            ('biSize', wintypes.DWORD),
            ('biWidth', wintypes.LONG),
            ('biHeight', wintypes.LONG),
            ('biPlanes', wintypes.WORD),
            ('biBitCount', wintypes.WORD),
            ('biCompression', wintypes.DWORD),
            ('biSizeImage', wintypes.DWORD),
            ('biXPelsPerMeter', wintypes.LONG),
            ('biYPelsPerMeter', wintypes.LONG),
            ('biClrUsed', wintypes.DWORD),
            ('biClrImportant', wintypes.DWORD)
        ]

    bmi = BITMAPINFOHEADER()
    bmi.biSize = ctypes.sizeof(BITMAPINFOHEADER)
    bmi.biWidth = w
    bmi.biHeight = -h
    bmi.biPlanes = 1
    bmi.biBitCount = 32
    bmi.biCompression = 0

    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(hdc_mem, hbm, 0, h, buf, ctypes.byref(bmi), 0)

    gdi32.DeleteObject(hbm)
    gdi32.DeleteDC(hdc_mem)
    user32.ReleaseDC(target_h, hdc_wnd)

    img = Image.frombytes('RGBA', (w, h), buf, 'raw', 'BGRA')
    img.save(os.path.join(out_dir, filename))
    print(f"Saved: {filename}")

def main():
    print(f"Launching: {exe_path}")
    p = subprocess.Popen([exe_path])
    target_h = None
    for _ in range(30):
        time.sleep(0.3)
        def enum_cb(h, _):
            nonlocal target_h
            pid = ctypes.c_ulong()
            user32.GetWindowThreadProcessId(h, ctypes.byref(pid))
            if pid.value == p.pid:
                rect = wintypes.RECT()
                user32.GetWindowRect(h, ctypes.byref(rect))
                w_val = rect.right - rect.left
                h_val = rect.bottom - rect.top
                l = user32.GetWindowTextLengthW(h)
                b = ctypes.create_unicode_buffer(l + 1)
                user32.GetWindowTextW(h, b, l + 1)
                if 'MasterFIX' in b.value and w_val > 400:
                    target_h = h
                    return False
            return True

        WNDENUMPROC = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
        user32.EnumWindows(WNDENUMPROC(enum_cb), 0)
        if target_h:
            break

    if not target_h:
        print("Failed to find window!")
        p.terminate()
        return

    # Move window to (150, 150)
    user32.SetWindowPos(target_h, 0, 150, 150, 622, 478, 0x0040)
    user32.ShowWindow(target_h, 9)
    user32.SetForegroundWindow(target_h)
    time.sleep(1.2)

    # 1. Capture Initial Russian UI (Idle)
    capture_window(target_h, "rev19_masterfix_start_ru.png")

    # 2. Click the prominent [ LEARN / AUTO-CALIBRATE ALL TRACKS ] button
    # Screen coord: (150 + 245 = 395, 150 + 238 = 388)
    user32.SetCursorPos(395, 388)
    time.sleep(0.1)
    user32.mouse_event(0x0002, 0, 0, 0, 0) # LEFTDOWN
    time.sleep(0.08)
    user32.mouse_event(0x0004, 0, 0, 0, 0) # LEFTUP
    time.sleep(0.08)

    # Capture scanning state (< 0.15s)
    capture_window(target_h, "rev19_masterfix_scanning.png")

    # Wait for completion (~0.5s)
    time.sleep(0.5)
    capture_window(target_h, "rev19_masterfix_calibrated.png")

    # 3. Click ENG button at screen: (150 + 525 = 675, 150 + 70 = 220)
    user32.SetCursorPos(675, 220)
    time.sleep(0.1)
    user32.mouse_event(0x0002, 0, 0, 0, 0)
    time.sleep(0.08)
    user32.mouse_event(0x0004, 0, 0, 0, 0)
    time.sleep(0.4)
    capture_window(target_h, "rev19_masterfix_start_en.png")

    p.terminate()
    print("All captures finished successfully!")

if __name__ == '__main__':
    main()
