import subprocess, time, ctypes
from ctypes import wintypes
user32 = ctypes.windll.user32

exe_path = r'F:\RockFIX\MasterFIX\build\MasterFIX_artefacts\Release\Standalone\MasterFIX (ASANOV-SOUND.RU).exe'
p = subprocess.Popen([exe_path])
time.sleep(2.5)

def enum_cb(h, _):
    l = user32.GetWindowTextLengthW(h)
    if l > 0:
        b = ctypes.create_unicode_buffer(l + 1)
        user32.GetWindowTextW(h, b, l + 1)
        title = b.value
        if any(k in title.lower() for k in ['master', 'asanov', 'guitar', 'drum', 'fix']):
            pid = ctypes.c_ulong()
            user32.GetWindowThreadProcessId(h, ctypes.byref(pid))
            wrect = wintypes.RECT()
            user32.GetWindowRect(h, ctypes.byref(wrect))
            print(f"HWND: {h}, PID: {pid.value} (target {p.pid}), Title: '{title}', Rect: ({wrect.left}, {wrect.top}, {wrect.right}, {wrect.bottom})")
    return True

WNDENUMPROC = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
user32.EnumWindows(WNDENUMPROC(enum_cb), 0)
p.terminate()
