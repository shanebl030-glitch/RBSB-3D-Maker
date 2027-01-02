"""Plays the lessons with the real mouse and keyboard on a real X11 desktop,
and checks that a practice window leaves everything else alone.

Usage: xvfb-run python3 verify_practice.py BINARY PICTURES PART [--wm NAME]
Parts: mouse, keyboard, manual (lessons 1 to 4), studio-mouse, studio-keyboard, studio-manual
(lessons 5 to 8), search, pace, switch, playback, undone, ready, ending, keys, own, safety, files, trouble
Needs xdotool, x11-utils, a window manager and, for "files", strace.
Created By Shane BlackbuRn
"""
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import practice_folder

binary = os.path.abspath(sys.argv[1])
pictures = Path(sys.argv[2]).resolve()
pictures.mkdir(parents=True, exist_ok=True)
part = sys.argv[3]
wm = sys.argv[sys.argv.index("--wm") + 1] if "--wm" in sys.argv else "metacity"
temp = Path(tempfile.mkdtemp(prefix="rbsb-practice-"))
home = temp / "home"
# Steps with typing, numbers, sliders, colours or playback wait longer.
SLOW = {"type", "depth", "edge", "colour", "turn", "words", "move", "pose", "change", "drag", "undo", "result", "find",
        "redo", "more", "copy", "again", "length", "overlap", "middle", "before", "word", "angle", "effects", "zoom", "dark", "fps", "check", "export"}
READ = {"look", "crash", "formats"}  # only to read: these wait for Next
LAST = {"first-text": "undo", "first-production": "result", "first-keyframes": "find", "saving": "again", "timing": "result",
        "smoother": "result", "camera": "result", "export-video": "export"}
LESSONS = ["first-text", "saving", "first-production", "first-keyframes", "timing", "smoother", "camera", "export-video"]  # as listed
NUMBERS = {"sceneDuration": 2000, "sceneOverlap": 1000, "keyY": 60, "cameraAngle1": 25, "keyIntensity": 0, "productionFps": 24}
MAIN = "RBSB 3D Text Maker • Development"
running = []


def environment(**extra):
    for name in ("runtime", ".config", ".cache", ".local/share", "Documents"):
        (home / name).mkdir(parents=True, exist_ok=True)
    (home / "runtime").chmod(0o700)
    env = {k: v for k, v in os.environ.items() if not k.startswith("XDG_")}
    env.update(HOME=str(home), XDG_RUNTIME_DIR=str(home / "runtime"), LIBGL_ALWAYS_SOFTWARE="1", QT_QPA_PLATFORM="xcb", RBSB_PRACTICE_REPORT="1")
    env.update(extra)
    return env


def start(*args, **extra):
    log = open(temp / f"log{len(running)}", "w+")
    proc = subprocess.Popen([binary, *map(str, args)], env=environment(**extra), cwd=home / "Documents", stdout=log, stderr=subprocess.STDOUT)
    proc.log = log.name
    running.append(proc)
    return proc


def x(*command):
    return subprocess.run(["xdotool", *map(str, command)], capture_output=True, text=True).stdout


def windows(text):
    found = []
    for window in x("search", "--onlyvisible", "--name", ".").split():
        title = x("getwindowname", window).strip()
        if text in title:
            found.append(window)
    return found


def until(check, what, seconds=20):
    end = time.time() + seconds
    while time.time() < end:
        value = check()
        if value:
            return value
        time.sleep(.05)
    subprocess.run(["import", "-window", "root", str(pictures / f"{part}-failure.png")], check=False)
    for proc in running:
        print(f"--- {proc.args} -> {proc.poll()}\n{Path(proc.log).read_text()[-800:]}")
    print("Report:", report())
    raise AssertionError(f"Timed out: {what}")


def check(ok, what):
    if not ok:
        until(lambda: False, what, 0)


def sessions():
    return sorted((home / ".cache/rbsb-3d-maker/practice").glob("session-*"))


def report():
    for folder in sessions():
        try:
            return dict(json.loads((folder / "report.json").read_text()), root=folder)
        except (OSError, ValueError):
            pass
    return {}


def child(parent):
    for pid in subprocess.run(["pgrep", "-P", str(parent.pid)], capture_output=True, text=True).stdout.split():
        try:
            if b"--practice" in Path(f"/proc/{pid}/cmdline").read_bytes():
                return int(pid)
        except OSError:
            pass
    return 0


def key(*names):
    x("key", "--clearmodifiers", *names)
    time.sleep(.12)


def words(text):
    x("type", "--delay", "15", "--", text)
    time.sleep(.1)


def click(box, fx=.5, fy=.5, times=1):
    check(len(box) == 4, f"nothing to click on ({box})")
    x("mousemove", round(box[0] + box[2] * fx), round(box[1] + box[3] * fy))
    time.sleep(.04)
    for _ in range(times):
        x("click", 1)
        time.sleep(.05)
    time.sleep(.1)


def drag(box, dx, dy):
    px, py = box[0] + box[2] // 2, box[1] + box[3] // 2
    x("mousemove", px, py, "mousedown", 1)
    for i in range(1, 9):
        x("mousemove", px + dx * i // 8, py + dy * i // 8)
        time.sleep(.03)
    x("mouseup", 1)
    time.sleep(.1)


def type_number(number):
    key("ctrl+a")
    words(str(number))
    key("Tab")


def export_dialog(mouse, frames="24/1,60"):
    """Chooses 480p, exports and answers the message at the end."""
    until(lambda: "animationExportResolution" in report().get("open", {}), "export window")
    until(lambda: report()["note"], "the export window says what to do")
    was = None
    for _ in range(20):  # it grows for the note: wait until it stands still
        now = report()["open"]
        if now == was:
            break
        was = now
        time.sleep(.5)
    if mouse:
        click(report()["open"]["animationExportResolution"])
        click(item("480p · 854 × 480", "resolutions"))
        click(item("Export…", "export window"))
    else:
        key("Tab", "Up", "Up", "F7", "Return")
    check(not report()["done"], "not done before the file is there")
    until(lambda: report().get("open", {}).get("OK"), "export complete", 120)
    made = list(report()["root"].glob("work/*.mp4"))
    size = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "stream=width,height,nb_frames,r_frame_rate", "-of", "csv=p=0", str(made[0])], capture_output=True, text=True).stdout.strip() if made else ""
    check(size == f"854,480,{frames}" or size and not frames, f"a video as chosen, in the practice folder: {made} {size!r}")
    subprocess.run(["import", "-window", "root", str(pictures / f"{part}-export-complete.png")], check=False)
    click(report()["open"]["OK"]) if mouse else key("Return")


def item(name, what):
    return until(lambda: report().get("open", {}).get(name), f"{what}: {name}")


def act_mouse(r):
    name = r["name"]
    at = r["target"]
    if name == "artworkText":
        click(at)
        key("ctrl+a")
        words("Hello" if r["id"] == "type" else "Hello again")
    elif name == "fontFamily":
        click(at, .97)
        rows = until(lambda: report().get("open"), "font list")
        now = [f for f in rows if f != "DejaVu Sans"]
        check(now, "another font in the list")
        click(rows[now[-1]])
    elif name in ("extrusionDepth", "bevelWidth"):
        room = at[0] + at[2] - r["handle"][0]
        drag(r["handle"], room // 2 if room > 60 else -at[2] // 2, 0)
    elif name == "svField":
        click(at, .8, .3)
    elif name == "canvas":
        drag(at, 120, 30)
    elif name == "menu:File":
        click(at)
        click(item("Create recovery copy now" if r["id"] == "copy" else "Save project", "File menu"))
    elif name == "menu:Edit":
        for entry in ("Undo", "Redo") if r["lesson"] == "first-text" else (r["id"].capitalize(),):
            click(at)
            rows = until(lambda: report().get("open"), "Edit menu")
            click(next(v for k, v in rows.items() if k.startswith(entry)))
            time.sleep(.3)
    elif name == "productionAddMenu":
        click(at)
        click(item("Text", "+ Add menu"))
    elif name == "layerText":
        click(at)
        click(item("text", "text window"))
        check(report()["note"], "the text window says what to do")
        key("ctrl+a")
        words("WELCOME")
        click(item("OK", "text window"))
    elif name == "objectTransform1":
        click(at, .95, .25, 8)
    elif name == "sceneTransition":
        click(at)
        click(item("Fade through black" if r["lesson"] == "timing" else "Crossfade", "transition list"))
    elif name == "keyEase":
        click(at)
        click(item("Ease out" if r["lesson"] == "smoother" else "Smooth in/out", "easing list"))
    elif name in NUMBERS or r["id"] == "zoom" and name == "keyScale":
        click(at, .3, .5, 2)
        type_number(NUMBERS.get(name, 50))
    elif name == "productionScrub":
        drag(r["handle"], round(at[2] * .375), 0)
    elif name == "floorReflection":
        click(at, .05)
    elif name == "keyframesTarget":
        click(at)
        click(item("Scene, camera and lights", "what to animate"))
    elif name == "keyframesAddTrack":
        click(at)
        click(item("timelineTrackTarget", "track window"))
        click(item("Word" if r["lesson"] == "smoother" else "Light", "targets"))
        check(until(lambda: report()["note"], "the track window says what to do"), "note")
        click(item("OK", "track window"))
    elif name == "layerTimeline":
        click(at)
        check(until(lambda: report()["note"], "the Timeline window says what to do"), "note")
        check(not report()["done"], "not done before it was looked at")
        subprocess.run(["import", "-window", "root", str(pictures / f"{part}-timeline-window.png")], check=False)
        click(item("Cancel", "Timeline window"))
    elif name == "exportProduction":
        click(at)
        export_dialog(True)
    elif name in ("keyRotateY", "keyScale"):
        click(at, .3, .5, 2)
        key("ctrl+a")
        words("-80" if name == "keyRotateY" else "130")
        key("Tab")
    elif name in ("key:0", "lastkey:0"):  # people do not hit the exact middle
        click(at, .2, .3)
    elif name == "key:1" and r["id"] == "drag":
        drag(at, 130, 0)
    else:  # one click does it
        click(at)


def act_keys(r):
    name = r["name"]
    if r["id"] == "turn":
        key("F7")
        until(lambda: report()["focus"] == "turnY", "F7 goes to Turn Y", 3)  # the report follows within a moment
        words("30")
        key("Return")
        return
    if name.startswith("ruler:"):  # the long slider, as the card says
        for _ in range(60):
            if report()["focus"] == "productionScrub":
                break
            key("Tab")
        check(report()["focus"] == "productionScrub", "Tab reaches the slider")
        key(*["Prior"] * 4)
        return
    key("F7")
    name = report()["name"]  # it may have opened the page of the control
    if name == "artworkText":
        key("ctrl+a")
        words("Hello" if r["id"] == "type" else "Hello again")
    elif name == "fontFamily":
        key("alt+Down")
        until(lambda: report().get("open"), "font list")
        key("Down", "Down", "Return")
    elif name in ("extrusionDepth", "bevelWidth"):
        key("Prior" if name == "extrusionDepth" else "Next", "Prior" if name == "extrusionDepth" else "Next", "Prior" if name == "extrusionDepth" else "Next")
    elif name == "svField":
        key(*["Left"] * 12, *["Down"] * 12)
    elif name == "menu:File":
        key("Escape", "Escape")
        if r["id"] == "copy":
            key("alt+f", "Down", "Down", "Down", "Down", "Return")
        else:
            key("ctrl+s")
    elif name == "menu:Edit" and r["lesson"] == "saving":
        key("Escape", "Escape")
        key("ctrl+z" if r["id"] == "undo" else "ctrl+y")
    elif name == "menu:Edit":
        key("Escape", "Escape")
        key("ctrl+z")
        time.sleep(.3)
        key("ctrl+shift+z")
    elif name == "productionAddMenu":
        key("space")
        until(lambda: report().get("open"), "+ Add menu")
        rows = list(report()["open"])
        key("Down") if report()["open"] and rows and rows[0] != "Text" else None
        key("Return")
    elif name == "layerText":
        key("space")
        until(lambda: "text" in report().get("open", {}), "text window")
        key("ctrl+a")
        words("WELCOME")
        key("F7", "Return")
        until(lambda: not report().get("open"), "the text window closes")
    elif name.startswith("layer:"):
        key("End")
    elif name == "scene:0":
        key("Left")
    elif name == "objectTransform1":
        key("Prior", "Prior")
    elif name == "sceneTransition":
        key("Down", "Down")
    elif name == "keyEase":
        key("Down", "Down")
    elif name in NUMBERS or r["id"] == "zoom" and name == "keyScale":
        type_number(NUMBERS.get(name, 50))
    elif name == "productionScrub":
        key(*["Prior"] * 4)
    elif name == "keyframesTarget":
        key("Down")
    elif name == "keyframesAddTrack":
        key("space")
        until(lambda: "timelineTrackTarget" in report().get("open", {}), "track window")
        key(*["Down"] * (4 if r["lesson"] == "smoother" else 2), "Return")
        until(lambda: not report().get("open"), "the track window closes")
    elif name == "layerTimeline":
        key("space")
        until(lambda: report()["note"], "the Timeline window says what to do")
        key("Escape")
    elif name == "exportProduction":
        key("space")
        export_dialog(False)
    elif name in ("keyRotateY", "keyScale"):
        key("ctrl+a")
        words("-80" if name == "keyRotateY" else "130")
        key("Tab")
    elif name == "key:0":
        key("Home")
    elif name == "key:1" and r["id"] == "drag":
        key(*["alt+Right"] * 6)
    elif name == "key:1":
        key("Home", "Right")
    else:
        key("space")


def settled(r):
    """The report of a step once its window stands still."""
    last = None
    for _ in range(20):
        time.sleep(.3)
        now = report()
        if now and (now["card"], now["target"]) == last:
            return now
        last = (now.get("card"), now.get("target"))
    return report()


def goes_on(lesson, r, done_at):
    """The step ends by itself, neither at once nor late."""
    check(r["slow"] == (r["id"] in SLOW), f"{lesson}/{r['id']}: which pause")
    until(lambda: report().get("step") == r["step"] + 1, f"{lesson}/{r['id']} goes on by itself", 12)
    took = time.time() - done_at
    # The last input came before the result was seen, by less than a second.
    check(took > (2 if r["slow"] else .5), f"{lesson}/{r['id']} went on after only {took:.1f} s")
    return took


def play(lesson, act, mouse, automatic=True):
    r = until(lambda: report() if report().get("lesson") == lesson else None, f"{lesson} opens", 60)
    count = 0
    while True:
        r = until(lambda: report() if report().get("card") or report().get("finished") else None, "the card")
        if r["finished"]:
            break
        r = settled(r)
        step = r["step"]
        check(step == count, f"{lesson}: step {step} instead of {count}")
        if r["id"] not in READ:
            check(not r["done"], f"{lesson}/{r['id']}: done before anything happened")
            click(r["next"]) if mouse else key("alt+n")  # must do nothing yet
            time.sleep(.2)
            check(report()["step"] == step, f"{lesson}/{r['id']}: Next works too early")
        tries, acted = 0, 0
        while report()["step"] == step and not report()["done"]:
            tries += 1
            check(tries < 2 or r["id"] != "select", "one click on the first key is enough")
            check(tries < 9, f"{lesson}/{r['id']}: not done after {tries} actions, last at {report().get('name')}")
            r = settled(r)
            if r["step"] != step or r["done"]:
                break
            if r["name"] == "productionPreview":  # playing: wait and watch
                until(lambda: report()["done"] or report()["name"] != "productionPreview", "playback", 40)
                acted = time.time()
                continue
            act(r)
            if r["id"] == "play":  # Play, and a little later stop
                time.sleep(1.5)
                check(not report()["done"], "playing is not the end of this step")
                act(r)
            acted = time.time()  # drawing may be slow after this
            time.sleep(.35)
            now = report()
            print(f"  {r['id']}: {r['name']} -> step {now['step']} done {now['done']} {now['name']} hint {now['hint']!r} focus {now['focus']}", flush=True)
        done_at = acted
        check(report()["step"] == step, f"{lesson}/{r['id']}: went on at once")
        check(not report()["assisted"], "nothing was done for the learner")
        by_itself = automatic and r["id"] not in READ
        last = r["id"] == LAST[lesson]
        check(report()["button"] == ("Finish" if last else "Next"), "the name of the button")
        check(report()["automatic"] == automatic, "the setting")
        subprocess.run(["import", "-window", "root", str(pictures / f"{part}-{lesson}-{r['id']}.png")], check=False)
        count += 1
        if by_itself and last:
            until(lambda: report()["finished"], f"{lesson} finishes by itself", 12)
            took = time.time() - done_at
            check(took > 2, f"{lesson} finished after only {took:.1f} s")
            print(f"  {r['id']}: finished after {took:.1f} s", flush=True)
            continue
        if by_itself:
            print(f"  {r['id']}: went on after {goes_on(lesson, r, done_at):.1f} s", flush=True)
            continue
        if r["id"] not in READ:
            time.sleep(3.6 if r["id"] in ("depth", LAST[lesson]) else .3)
            check(report()["step"] == step and not report()["going"] and not report()["finished"], f"{lesson}/{r['id']}: waits for Next")
        click(report()["next"]) if mouse else key("alt+n")
        until(lambda: report().get("finished") or report().get("step") == count, f"{lesson}: step {count} begins")
    check(report()["title"] == "✓ Tutorial completed", "the confirmation")
    time.sleep(.5)
    subprocess.run(["import", "-window", "root", str(pictures / f"{part}-{lesson}-completed.png")], check=False)
    print(f"{lesson}: {count} steps, {'mouse' if mouse else 'keyboard only'}", flush=True)


def settings():
    found = {}
    for path in home.glob(".config/**/*"):
        if path.is_file():
            group = ""
            for line in path.read_text(errors="replace").splitlines():
                if line.startswith("["):
                    group = line
                elif "=" in line and group != "[learning]":
                    found[f"{path.name}{group}{line.split('=')[0]}"] = line.split("=", 1)[1]
    return found


def snapshot():
    """Everything in the home folder except the practice folders and settings files."""
    found = {}
    for base, folders, files in os.walk(home):
        if "practice" in folders and base.endswith("rbsb-3d-maker"):
            folders.remove("practice")
        for name in files:
            path = Path(base, name)
            if path.is_symlink():
                found[str(path)] = os.readlink(path)
            elif path.is_file() and ".config" not in path.parts:
                found[str(path)] = hashlib.sha256(path.read_bytes()).hexdigest()
    return found


def main_window(*args, **extra):
    app = start(*args, **extra)
    window = until(lambda: windows(MAIN), "main window", 60)[0]
    x("windowactivate", "--sync", window)
    time.sleep(1.5)
    return app, window


def click_in(window, px, py):
    """Somewhere in a main window, at the size it opens with."""
    x("mousemove", "--window", window, px, py)
    time.sleep(.05)
    x("click", 1)
    time.sleep(.2)


def open_centre(window):
    """Help > Learning Centre, and the button of a lesson, with the keyboard."""
    x("windowactivate", "--sync", window)
    time.sleep(.3)
    if not windows("Learning Centre"):
        key("alt+h")
        time.sleep(.3)
        key("Down")  # below Help Centre, which the menu marks first
        key("Return")
    centre = until(lambda: windows("Learning Centre"), "Learning Centre")[0]
    x("windowactivate", "--sync", centre)
    time.sleep(.4)
    return centre


def to_lesson(lesson):
    """The keys to the button of a lesson, wherever the focus is."""
    return ["ctrl+f"] + ["Tab"] * (LESSONS.index(lesson) + 2)  # from the search past the category


def quit_app(app, window):
    x("windowactivate", "--sync", window)
    key("ctrl+q")
    time.sleep(.5)
    if app.poll() is None:  # unsaved work: Discard
        key("alt+d")
    until(lambda: app.poll() is not None, "main window closes")


def play_part(mouse, automatic=True, later=False):
    todo = LESSONS[4:] if later else LESSONS[:4]
    if not automatic:
        folder = home / ".config/RBSB"
        folder.mkdir(parents=True)
        (folder / "RBSB 3D Maker.ini").write_text("[learning]\nautomatic=false\n")
    app, window = main_window()
    offer = pictures / f"{part}-offer.png"
    subprocess.run(["import", "-window", "root", str(offer)], check=False)
    if later:  # found with the search, so only its button is left
        open_centre(window)
        key("ctrl+f")
        words("overlap black")
        time.sleep(.3)
        subprocess.run(["import", "-window", "root", str(pictures / f"{part}-search.png")], check=False)
        key("Tab", "Tab", "space")  # past the category
    elif mouse:  # the offer of a first start, in the corner of the picture
        for height in range(740, 670, -8):  # how high it is depends on the font
            click_in(window, 635, height)
            time.sleep(.3)
            if child(app):
                break
    else:
        centre = open_centre(window)
        subprocess.run(["import", "-window", centre, str(pictures / f"{part}-centre.png")], check=False)
        key("Tab", "Tab", "Tab", "space")  # past Help articles, the search and the category
    until(lambda: child(app), "the lesson starts")
    for i, lesson in enumerate(todo):
        until(lambda: windows("Practice — "), "practice window", 60)
        play(lesson, act_mouse if mouse else act_keys, mouse, automatic)
        last = child(app)
        time.sleep(1.5)  # Next pressed twice must not open another lesson, so it waits a moment
        r = report()
        check(bool(r["next"]) == (lesson != LESSONS[-1]), "a next tutorial, except after the last one")
        if i + 1 < len(todo):
            click(r["next"]) if mouse else key("alt+n")
        else:
            click(r["close"]) if mouse else key("alt+l")
        until(lambda: child(app) != last, "the practice window closes")
        if i + 1 == len(todo):
            until(lambda: windows("Learning Centre"), "the Learning Centre comes back")
            key("Escape")
    until(lambda: not sessions(), "practice folders are removed")
    saved = (home / ".config/RBSB/RBSB 3D Maker.ini").read_text()
    for lesson in todo:
        check(re.search(lesson + r".finished=true", saved), f"{lesson} is remembered as finished")
    check(later or "offered=true" in saved, "the offer is not made again")
    check("finishedWithHelp=true" not in saved, "finished without help")
    quit_app(app, window)


if __name__ == "__main__":
    manager = subprocess.Popen(wm.split(), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1.5)
    try:
        environment()
        if part in ("mouse", "keyboard", "manual"):
            play_part(part != "keyboard", part != "manual")
        elif part.startswith("studio-"):
            play_part(part != "studio-keyboard", part != "studio-manual", True)
        elif part in ("playback", "undone", "ready", "ending", "keys", "search", "own"):
            import verify_practice_edges
            verify_practice_edges.run(part, sys.modules["__main__"])
        elif part in ("pace", "switch"):
            import verify_practice_pace
            verify_practice_pace.run(part, sys.modules["__main__"])
        else:
            import verify_practice_safety
            verify_practice_safety.run(part, sys.modules["__main__"])
        print(f"Practice check passed: {part}")
    finally:
        for proc in running:
            if proc.poll() is None:
                proc.kill()
        manager.terminate()
        shutil.rmtree(temp, ignore_errors=True)
