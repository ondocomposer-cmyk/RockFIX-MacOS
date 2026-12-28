import subprocess, time, ctypes
from ctypes import wintypes
user32 = ctypes.windll.user32

exe_path = r'F:\RockFIX\MasterFIX\build\MasterFIX_artefacts\Release\Standalone\MasterFIX (ASANOV-SOUND.RU).exe'
p = subprocess.Popen([exe_path])
time.sleep(2.5)

hwnd = user32.FindWindowW(None, "MasterFIX (ASANOV-SOUND.RU)")
print("FindWindowW returned:", hwnd)

if hwnd:
    wrect = wintypes.RECT()
    user32.GetWindowRect(hwnd, ctypes.byref(wrect))
    crect = wintypes.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(crect))
    print(f"Window Rect: ({wrect.left}, {wrect.top}, {wrect.right}, {wrect.bottom})")
    print(f"Client Rect: ({crect.left}, {crect.top}, {crect.right}, {crect.bottom})")

    # The titlebar + border offset:
    border_x = (wrect.right - wrect.left - (crect.right - crect.left)) // 2
    title_y = (wrect.bottom - wrect.top - (crect.bottom - crect.top)) - border_x
    print(f"Border X: {border_x}, Titlebar Y: {title_y}")

    # Button center in Client coordinates: (250, 235)
    screen_x = wrect.left + border_x + 250
    screen_y = wrect.top + title_y + 235
    print(f"Button Screen Coords: ({screen_x}, {screen_y})")

p.terminate()
