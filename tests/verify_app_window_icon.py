"""Use the real installed X11 window to verify the desktop matcher and icon."""
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

with tempfile.TemporaryDirectory() as temp:
    env = dict(os.environ, XDG_CONFIG_HOME=temp, XDG_DATA_HOME=temp,
               LIBGL_ALWAYS_SOFTWARE="1", QT_QPA_PLATFORM="xcb")
    proc = subprocess.Popen([sys.argv[1]], env=env, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    try:
        for _ in range(100):
            if proc.poll() is not None:
                raise RuntimeError("Application closed before window verification")
            tree = subprocess.check_output(["xwininfo", "-root", "-tree"], text=True)
            match = re.search(r'(0x[0-9a-f]+)\s+"RBSB 3D Text Maker • Development', tree)
            if match:
                break
            time.sleep(.1)
        else:
            raise RuntimeError("Main window not found")
        win_id = match[1]
        cls = subprocess.check_output(["xprop", "-id", win_id, "WM_CLASS"], text=True)
        assert '"rbsb-3d-maker"' in cls, cls
        prop = subprocess.check_output(["xprop", "-id", win_id, "-len", "64", "_NET_WM_ICON"], text=True)
        assert "not found" not in prop.lower() and "no such" not in prop.lower() and "=" in prop, prop
        print(cls.strip())
        print("Actual X11 window has a _NET_WM_ICON property")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
