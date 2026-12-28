import subprocess, time, ctypes, struct, os
from ctypes import wintypes
from PIL import Image

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
out_dir = r"C:\Users\Asanov\.gemini\antigravity\brain\b1dbe509-84b7-48b6-adfe-ebac84d8d549"
exe_path = r"F:\RockFIX\GuitarFIX\build\GuitarFIX_artefacts\Release\Standalone\GuitarFIX (ASANOV-SOUND.RU).exe"

def capture(args, filename):
    p = subprocess.Popen([exe_path] + args)
    target_h = None
    for attempt in range(25):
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
                if 'GuitarFIX' in b.value and w_val > 500 and h_val > 400:
                    target_h = h
                    return False
            return True

        WNDENUMPROC = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
        user32.EnumWindows(WNDENUMPROC(enum_cb), 0)
        if target_h:
            break

    if not target_h:
        print(f"Could not find window for {args}")
        p.terminate()
        return

    user32.ShowWindow(target_h, 9)
    time.sleep(1.0)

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

    bih = BITMAPINFOHEADER()
    bih.biSize = ctypes.sizeof(BITMAPINFOHEADER)
    bih.biWidth = w
    bih.biHeight = -h
    bih.biPlanes = 1
    bih.biBitCount = 32
    bih.biCompression = 0

    buf_size = w * h * 4
    buf = (ctypes.c_char * buf_size)()
    gdi32.GetDIBits(hdc_mem, hbm, 0, h, ctypes.byref(buf), ctypes.byref(bih), 0)

    img = Image.frombuffer('RGBA', (w, h), bytes(buf), 'raw', 'BGRA', 0, 1)
    img_rgb = img.convert('RGB')
    out_path = os.path.join(out_dir, filename)
    img_rgb.save(out_path)
    print(f"Saved: {out_path} ({w}x{h})")

    gdi32.DeleteObject(hbm)
    gdi32.DeleteDC(hdc_mem)
    user32.ReleaseDC(target_h, hdc_wnd)
    p.terminate()
    time.sleep(0.4)

print("Starting GuitarFIX captures...")
capture([], "guitarfix_first_boot_new.png")
capture(["--slot=0", "--tab=0"], "guitarfix_bass_sidechain_new.png")
capture(["--slot=0", "--tab=1"], "guitarfix_bass_sat_new.png")
capture(["--slot=0", "--tab=2"], "guitarfix_bass_eq_new.png")
capture(["--slot=0", "--tab=3"], "guitarfix_bass_comp_new.png")
print("Done!")
