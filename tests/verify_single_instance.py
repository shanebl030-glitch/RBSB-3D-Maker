"""Starts real copies of the application on a real X11 desktop with a window
manager, and checks that only one stays open and that files reach it safely.

Usage: xvfb-run python3 verify_single_instance.py BINARY PICTURES [--installed] [--wm NAME]
Needs xdotool, x11-utils and a window manager. Created By Shane BlackbuRn
"""
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

binary = os.path.abspath(sys.argv[1])
pictures = Path(sys.argv[2]).resolve()
pictures.mkdir(parents=True, exist_ok=True)
installed = "--installed" in sys.argv
wm = sys.argv[sys.argv.index("--wm") + 1] if "--wm" in sys.argv else "metacity"
here = Path(__file__).resolve().parent
MAIN = "RBSB 3D Text Maker • Development"
temp = Path(tempfile.mkdtemp(prefix="rbsb-one-"))
running = []


def environment(name="home", **extra):
    base = temp / name
    for part in ("config", "data", "runtime"):
        (base / part).mkdir(parents=True, exist_ok=True)
    (base / "runtime").chmod(0o700)
    env = dict(os.environ, HOME=str(base), XDG_CONFIG_HOME=str(base / "config"), XDG_DATA_HOME=str(base / "data"),
               XDG_RUNTIME_DIR=str(base / "runtime"), LIBGL_ALWAYS_SOFTWARE="1", QT_QPA_PLATFORM="xcb")
    env.update(extra)
    return env


def start(*args, env=None, cwd=None, command=None):
    log = open(temp / f"log{len(running)}", "w+")
    proc = subprocess.Popen(command or [binary, *map(str, args)], env=env or environment(), cwd=cwd,
                            stdout=log, stderr=subprocess.STDOUT)
    proc.log = log.name
    running.append(proc)
    return proc


def out(*command):
    return subprocess.run(command, capture_output=True, text=True).stdout


def windows(text):
    found = []
    for window in out("xdotool", "search", "--onlyvisible", "--name", ".").split():
        title = out("xdotool", "getwindowname", window).strip()
        if text in title:
            found.append((window, title))
    return found


def until(check, what, seconds=15):
    end = time.time() + seconds
    while time.time() < end:
        value = check()
        if value:
            return value
        time.sleep(.05)
    shot("failure")
    for proc in running:
        print(f"--- {proc.args} -> {proc.poll()}\n{Path(proc.log).read_text()[-600:]}")
    print("Windows:", windows(""))
    raise AssertionError(f"Timed out: {what}")


def check(ok, what):
    if not ok:
        until(lambda: False, what, 0)


def gone(proc, what, seconds=15):
    until(lambda: proc.poll() is not None, what, seconds)
    check(proc.returncode == 0, f"{what}: exit {proc.returncode}")


def opened(project, seconds=15):
    return until(lambda: [w for w in windows(MAIN) if project in w[1]], f"{project} shown", seconds)[0][0]


def active():
    found = re.search(r"0x[0-9a-f]+", out("xprop", "-root", "_NET_ACTIVE_WINDOW"))
    return int(found[0], 16) if found else 0


def key(*keys):
    subprocess.run(["xdotool", "key", "--clearmodifiers", *keys], check=True)
    time.sleep(.3)


def focus(window):
    subprocess.run(["xdotool", "windowactivate", window], capture_output=True)
    until(lambda: active() == int(window), "window focus", 5)
    time.sleep(.2)


def dirty(window):
    """Type into the text box, as a user would."""
    focus(window)
    key("ctrl+t")
    subprocess.run(["xdotool", "type", "--delay", "40", "EDIT"], check=True)
    until(lambda: any("*" in title for _, title in windows(MAIN)), "unsaved mark in the title")


def shot(name):
    if shutil.which("import"):
        subprocess.run(["import", "-window", "root", str(pictures / f"{name}.png")], capture_output=True)


def first(*args, **options):
    proc = start(*args, **options)
    window = until(lambda: windows(MAIN), "main window")[0][0]
    time.sleep(1)  # past the start-up recovery offer
    check(proc.poll() is None, "first copy stays open")
    return proc, window


def quit_all():
    for proc in running:
        if proc.poll() is None:
            proc.send_signal(signal.SIGCONT)
            proc.kill()
            proc.wait()
    until(lambda: not windows(MAIN), "windows closed")
    running.clear()


def one_window():
    check(len(windows(MAIN)) == 1, f"one main window, not {len(windows(MAIN))}")


def duplicate_launch():
    a, window = first()
    b = start()
    gone(b, "second launch exits")
    check(a.poll() is None, "first copy stays open")
    one_window()
    started = time.time()
    b = start()
    gone(b, "third launch exits")
    check(time.time() - started < 2, "a repeated launch is quick")


def simultaneous_start():
    for _ in range(3):
        group = [start() for _ in range(8)]
        until(lambda: windows(MAIN), "a main window")
        until(lambda: sum(p.poll() is None for p in group) == 1, "exactly one of eight stays open", 30)
        check(all(p.returncode == 0 for p in group if p.poll() is not None), "the others exit cleanly")
        time.sleep(.5)
        one_window()
        quit_all()


def raised():
    a, window = first()
    other = start(command=["xmessage", "-geometry", "1200x900+0+0", "cover"])
    cover = until(lambda: windows("xmessage"), "covering window")[0][0]
    focus(cover)
    gone(start(), "second launch exits")
    until(lambda: active() == int(window), "existing window activated")
    subprocess.run(["xdotool", "windowminimize", window], check=True)
    hidden = lambda: "_NET_WM_STATE_HIDDEN" in out("xprop", "-id", window, "_NET_WM_STATE")
    until(hidden, "minimised")
    gone(start(), "second launch exits")
    until(lambda: windows(MAIN) and not hidden() and active() == int(window), "minimised window restored")
    other.kill()


def files():
    a, window = first()
    gone(start(here / "legacy-v4.rbsb3d"), "file launch exits")
    opened("legacy-v4")
    # A relative path belongs to the folder of the second launch.
    odd = temp / "Ünï cödé 'quoted' & spaces"
    odd.mkdir(exist_ok=True)
    shutil.copy(here / "legacy-v3.rbsb3d", odd / "my project.RBSB3D")
    gone(start("my project.RBSB3D", cwd=odd), "relative file launch exits")
    opened("my project")
    gone(start("--open-project", here / "legacy-v4.rbsb3d"), "--open-project launch exits")
    opened("legacy-v4")
    # Unsaved work: cancel keeps it, discard replaces it.
    dirty(window)
    b = start(here / "legacy-v3.rbsb3d")
    until(lambda: windows("Unsaved project"), "unsaved prompt")
    shot("unsaved-prompt")
    check(b.poll() is None, "launch waits for the answer")
    key("Escape")
    gone(b, "cancelled launch exits")
    check("legacy-v4" in windows(MAIN)[0][1] and "*" in windows(MAIN)[0][1], "cancel keeps the unsaved project")
    # The project already open is only brought forward.
    gone(start(here / "legacy-v4.rbsb3d"), "same file launch exits")
    check("*" in windows(MAIN)[0][1] and not windows("Unsaved project"), "same file keeps the edit")
    b = start(here / "legacy-v3.rbsb3d")
    until(lambda: windows("Unsaved project"), "unsaved prompt")
    key("Tab", "space")  # Discard
    gone(b, "discarded launch exits")
    opened("legacy-v3")
    # A broken or missing file is reported and changes nothing.
    b = start(temp / "missing.rbsb3d")
    until(lambda: windows("Open project failed"), "missing file message")
    key("Escape")
    gone(b, "missing file launch exits")
    opened("legacy-v3")
    check(a.poll() is None, "first copy stays open")
    one_window()


def busy():
    """Files wait for dialogs, in order, and nothing opens behind one."""
    a, window = first(here / "legacy-v1.rbsb3d")
    focus(window)
    key("ctrl+shift+e")
    until(lambda: active() != int(window) and len(windows("")) > 1, "export dialog")
    dialog = active()
    b = start(here / "legacy-v3.rbsb3d")
    time.sleep(.7)
    c = start(here / "legacy-v4.rbsb3d")
    plain = start()
    gone(plain, "launch without a file does not wait")
    time.sleep(1)
    check("legacy-v1" in windows(MAIN)[0][1] and b.poll() is None and c.poll() is None, "files wait for the dialog")
    check(active() == dialog, "the dialog in use stays in front")
    key("Escape")
    gone(b, "first queued file")
    gone(c, "second queued file")
    opened("legacy-v4")
    # Production Studio: the file waits until the studio is closed.
    focus(window)
    # The fifth Animation menu entry; opening it with the keyboard picks the
    # first, and this does not depend on fonts or the window size.
    key("alt+a", "Down", "Down", "Down", "Down", "Return")
    until(lambda: windows("Production Studio"), "Production Studio")
    b = start(here / "legacy-v3.rbsb3d")
    gone(start(), "launch without a file does not wait")
    time.sleep(1)
    check(b.poll() is None and "legacy-v4" in windows(MAIN)[0][1], "the file waits for Production Studio")
    shot("studio-waiting")
    focus(windows("Production Studio")[0][0])
    key("Escape")
    gone(b, "file opens after Production Studio closes")
    opened("legacy-v3")
    one_window()


def takeover():
    """The open copy quits before it handled the file: the new one opens it."""
    a, window = first(here / "legacy-v1.rbsb3d")
    dirty(window)
    key("alt+F4")
    until(lambda: windows("Unsaved project"), "prompt on closing")
    b = start(here / "legacy-v3.rbsb3d")
    time.sleep(.7)
    check(b.poll() is None, "file waits")
    key("Tab", "space")  # Discard
    gone(a, "first copy closes")
    opened("legacy-v3")
    check(b.poll() is None, "the second copy took over")
    gone(start(), "a further launch finds it")
    # Quitting normally frees the place at once.
    focus(windows(MAIN)[0][0])
    key("alt+F4")
    gone(b, "normal quit")
    for _ in range(3):
        c = start()
        window = until(lambda: windows(MAIN), "start after quitting")[0][0]
        time.sleep(1)
        focus(window)
        key("alt+F4")
        d = start(here / "legacy-v4.rbsb3d")  # while the first is closing
        gone(c, "quit")
        opened("legacy-v4")
        check(d.poll() is None, "launch during closing opens the file")
        quit_all()


def crash():
    a, _ = first()
    a.kill()
    a.wait()
    b, _ = first()
    gone(start(), "launch after a crash finds the new copy")
    # A crash while a file is waiting hands the file over.
    focus(windows(MAIN)[0][0])
    key("ctrl+shift+e")
    time.sleep(.5)
    c = start(here / "legacy-v4.rbsb3d")
    time.sleep(.7)
    b.kill()
    b.wait()
    opened("legacy-v4")
    check(c.poll() is None, "waiting launch took over")


def frozen():
    a, _ = first()
    a.send_signal(signal.SIGSTOP)
    b = start(here / "legacy-v4.rbsb3d")
    until(lambda: windows("RBSB 3D Text Maker is not responding"), "not responding message", 40)
    shot("not-responding")
    a.send_signal(signal.SIGCONT)
    message = windows("RBSB 3D Text Maker is not responding")[0][0]
    focus(message)
    key("Return")  # Try again
    gone(b, "retry reaches the open copy")
    opened("legacy-v4")
    a.send_signal(signal.SIGSTOP)
    b = start()
    message = until(lambda: windows("RBSB 3D Text Maker is not responding"), "not responding message", 40)[0][0]
    focus(message)
    key("Escape")
    until(lambda: b.poll() is not None, "closing the message ends the launch")
    a.send_signal(signal.SIGCONT)


def separate():
    """Other settings folders, checks and helper processes are not affected."""
    a, _ = first()
    b = start(env=environment("other"))
    until(lambda: len(windows(MAIN)) == 2, "a separate configuration opens")
    b.kill()
    b.wait()
    probe = start("--graphics-probe")
    gone(probe, "graphics probe")
    check("renderer" in Path(probe.log).read_text(), "graphics probe result")
    smoke = start("--smoke", temp / "smoke.png")
    gone(smoke, "smoke check", 30)
    check("smoke passed" in Path(smoke.log).read_text(), "smoke check result")
    check(a.poll() is None, "first copy stays open")
    # Without a private runtime folder the application must still start.
    unusable = temp / "unusable"
    unusable.write_text("not a folder")
    c = start(env=environment("third", XDG_RUNTIME_DIR=str(unusable)))
    until(lambda: len(windows(MAIN)) == 2, "opens without a runtime folder")
    c.kill()
    c.wait()


def desktop():
    entry = "/usr/share/applications/rbsb-3d-maker.desktop"
    env = environment()
    a, window = first(env=env)
    start(command=["gio", "launch", entry, str(here / "legacy-v4.rbsb3d")], env=env)
    opened("legacy-v4")
    subprocess.run(["xdg-mime", "default", "rbsb-3d-maker.desktop", "application/x-rbsb3d"], env=env, check=True)
    kind = subprocess.run(["gio", "info", "-a", "standard::content-type", str(here / "legacy-v3.rbsb3d")], env=env, capture_output=True, text=True).stdout
    check("application/x-rbsb3d" in kind, f"file type: {kind}")
    start(command=["gio", "open", str(here / "legacy-v3.rbsb3d")], env=env)
    opened("legacy-v3")
    start(command=["gio", "launch", entry], env=env)
    time.sleep(1.5)
    one_window()
    check(a.poll() is None and len([p for p in out("ps", "-C", "rbsb-3d-maker", "-o", "stat=").split() if p[0] != "Z"]) == 1, "one process")


scenarios = [duplicate_launch, simultaneous_start, raised, files, busy, takeover, crash, frozen, separate]
if installed:
    scenarios.append(desktop)
only = [a[7:] for a in sys.argv if a.startswith("--only=")]
manager = subprocess.Popen([wm] + (["--replace"] if wm == "metacity" else []), env=environment("wm"),
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    until(lambda: re.search("0x", out("xprop", "-root", "_NET_SUPPORTING_WM_CHECK")), "window manager")
    for scenario in scenarios:
        if only and scenario.__name__ not in only:
            continue
        began = time.time()
        scenario()
        quit_all()
        print(f"{scenario.__name__}: passed in {time.time() - began:.0f} s", flush=True)
    print("Single window checks passed.")
finally:
    for proc in running:
        if proc.poll() is None:
            proc.kill()
    manager.kill()
    shutil.rmtree(temp, ignore_errors=True)
