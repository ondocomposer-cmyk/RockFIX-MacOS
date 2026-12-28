import subprocess, time, ctypes, os
from ctypes import wintypes
from PIL import Image

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
out_dir = r"C:\Users\Asanov\.gemini\antigravity\brain\b1dbe509-84b7-48b6-adfe-ebac84d8d549"
exe_path = r"F:\RockFIX\MasterFIX\build\MasterFIX_artefacts\Release\Standalone\MasterFIX (ASANOV-SOUND.RU).exe"

def capture_tab(args, filename, wait_before_capture=1.5):
    print(f"\n--- Starting {args} -> {filename} ---")
    p = subprocess.Popen([exe_path] + args)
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

    user32.ShowWindow(target_h, 9)
    time.sleep(wait_before_capture)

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
            ('biSize', wintypes.DWORD), ('biWidth', wintypes.LONG), ('biHeight', wintypes.LONG),
            ('biPlanes', wintypes.WORD), ('biBitCount', wintypes.WORD), ('biCompression', wintypes.DWORD),
            ('biSizeImage', wintypes.DWORD), ('biXPelsPerMeter', wintypes.LONG), ('biYPelsPerMeter', wintypes.LONG),
            ('biClrUsed', wintypes.DWORD), ('biClrImportant', wintypes.DWORD)
        ]

    bmi = BITMAPINFOHEADER()
    bmi.biSize = ctypes.sizeof(BITMAPINFOHEADER)
    bmi.biWidth = w
    bmi.biHeight = -h
    bmi.biPlanes = 1
    bmi.biBitCount = 32
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(hdc_mem, hbm, 0, h, buf, ctypes.byref(bmi), 0)

    gdi32.DeleteObject(hbm)
    gdi32.DeleteDC(hdc_mem)
    user32.ReleaseDC(target_h, hdc_wnd)

    img = Image.frombytes('RGBA', (w, h), buf, 'raw', 'BGRA')
    out_path = os.path.join(out_dir, filename)
    img.save(out_path)
    print(f"Saved: {out_path} ({w}x{h})")

    p.terminate()
    time.sleep(0.5)

# 1. Russian Idle
capture_tab(["--lang=ru"], "rev19_masterfix_start_ru.png", 1.5)

# 2. English Idle
capture_tab(["--lang=en"], "rev19_masterfix_start_en.png", 1.5)

# 3. Scanning state
capture_tab(["--lang=ru", "--scan=scanning"], "rev19_masterfix_scanning.png", 1.5)

# 4. Calibrated state
capture_tab(["--lang=ru", "--scan=calibrated"], "rev19_masterfix_calibrated.png", 1.8)

print("\nAll CLI captures completed!")
