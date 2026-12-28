import subprocess, time, ctypes
from ctypes import wintypes
user32 = ctypes.windll.user32

exe_path = r'F:\RockFIX\MasterFIX\build\MasterFIX_artefacts\Release\Standalone\MasterFIX (ASANOV-SOUND.RU).exe'
p = subprocess.Popen([exe_path])
time.sleep(2.0)

def enum_cb(h, _):
    pid = ctypes.c_ulong()
    user32.GetWindowThreadProcessId(h, ctypes.byref(pid))
    if pid.value == p.pid:
        wrect = wintypes.RECT()
        user32.GetWindowRect(h, ctypes.byref(wrect))
        l = user32.GetWindowTextLengthW(h)
        b = ctypes.create_unicode_buffer(l + 1)
        user32.GetWindowTextW(h, b, l + 1)
        print(f"HWND: {h}, Text: '{b.value}', Rect: ({wrect.left}, {wrect.top}, {wrect.right}, {wrect.bottom})")
    return True

WNDENUMPROC = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
user32.EnumWindows(WNDENUMPROC(enum_cb), 0)
p.terminate()
