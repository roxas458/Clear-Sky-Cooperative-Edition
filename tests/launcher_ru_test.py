"""Read the actual Win32 controls in the packaged launcher."""
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import subprocess
import sys
import time

u=C.windll.user32
u.FindWindowW.argtypes=[W.LPCWSTR,W.LPCWSTR]
u.FindWindowW.restype=W.HWND
u.GetDlgItem.argtypes=[W.HWND,C.c_int]
u.GetDlgItem.restype=W.HWND
u.SendMessageW.argtypes=[W.HWND,W.UINT,W.WPARAM,W.LPARAM]
u.SendMessageW.restype=W.LPARAM
u.GetWindowTextW.argtypes=[W.HWND,W.LPWSTR,C.c_int]
u.IsWindowEnabled.argtypes=[W.HWND]
exe=Path(sys.argv[1]).resolve()
proc=subprocess.Popen([str(exe)])
try:
    for _ in range(100):
        window=u.FindWindowW("CSTLauncher0160","Clear Sky: Cooperative Edition")
        if window and u.GetDlgItem(window,100):break
        time.sleep(.05)
    else: raise AssertionError("Launcher window did not open")
    mode=u.GetDlgItem(window,100)
    buf=C.create_unicode_buffer(512)
    for i,expected in enumerate(("Создать игру","Подключиться к серверу","Два игрока на одном компьютере","Одиночная игра","Только сервер","Создать LAN-тест (отдельный профиль)","Подключиться к LAN-тесту (отдельный профиль)")):
        u.SendMessageW(mode,0x148,i,C.addressof(buf))
        assert buf.value==expected,(i,buf.value)
    for code,expected in ((115,"Совместный переход между локациями"),(116,"Играть"),(117,"Остановить сервер"),(118,"Открыть папку игры")):
        control=u.GetDlgItem(window,code)
        # WM_GETTEXT also retrieves child window text across process boundaries.
        u.SendMessageW(control,0xD,len(buf),C.addressof(buf))
        assert buf.value==expected,(code,buf.value)
    for m in (0,1,2,5,6):
        u.SendMessageW(mode,0x14e,m,0)
        u.SendMessageW(window,0x111,100+(1<<16),mode)
        for code in (103,104,106,107,108,109,110,111,112,113,114,115):
            control=u.GetDlgItem(window,code)
            assert u.IsWindowEnabled(control),(m,code)
            assert u.SendMessageW(control,0xF0,0,0)==1,(m,code)
        preview=u.GetDlgItem(window,105)
        assert not u.IsWindowEnabled(preview)
        assert u.SendMessageW(preview,0xF0,0,0)==0
    u.SendMessageW(mode,0x14e,3,0)
    u.SendMessageW(window,0x111,100+(1<<16),mode)
    assert not u.IsWindowEnabled(u.GetDlgItem(window,115))
    # No game is installed beside the CI binary.
    u.SendMessageW(window,0x111,116,0)
    u.SendMessageW(u.GetDlgItem(window,119),0xD,len(buf),C.addressof(buf))
    assert "в папку игры" in buf.value
    print("PASS: Russian launcher controls, all seven modes, single player and installation error")
finally:
    proc.terminate();proc.wait(timeout=5)
