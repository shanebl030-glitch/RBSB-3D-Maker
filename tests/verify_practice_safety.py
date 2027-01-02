"""The parts of verify_practice.py about what a practice window must leave
alone. Created By Shane BlackbuRn"""
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

STUDIO_ADD = ("SVG", "Artwork")
STUDIO_FILE = ("New", "Open", "Save as", "Recovery")


def run(part, v):
    {"safety": safety, "files": files, "trouble": trouble}[part](v)


def start_lesson(v, app, window):
    v.open_centre(window)
    v.key(*v.to_lesson("first-text"), "space")
    v.until(lambda: v.child(app), "the lesson starts")
    return v.until(lambda: v.report() if v.report().get("card") else None, "the card", 60)


def routes(v, opener, names):
    """Each of these menu entries must answer that it is switched off."""
    for name in names:
        opener()
        rows = v.until(lambda: v.report().get("open"), "the menu")
        entry = [k for k in rows if k.startswith(name)]
        v.check(entry, f"{name} in {list(rows)}")
        v.click(rows[entry[0]])
        v.until(lambda: "switched off" in v.report()["refused"], f"{entry[0]} is switched off", 5)
        v.check(not v.report()["open"], f"{name} opens nothing")
    print("Switched off:", ", ".join(names), flush=True)


def settle(v):
    """The recovery copy of the main window follows a change after a while."""
    last = None
    for _ in range(40):
        now = v.snapshot()
        if now == last:
            return now
        last = now
        time.sleep(1.5)
    raise AssertionError("the home folder never comes to rest")


def same(v, before, what):
    after = v.snapshot()
    changed = [k for k in before.keys() | after.keys() if before.get(k) != after.get(k)]
    v.check(not changed, f"{what} changed {changed}")
    print(f"Unchanged after {what}: {len(before)} files", flush=True)


def safety(v):
    """Unsaved artwork stays as it is while lessons end in every way."""
    (v.home / "Documents/holiday.txt").write_text("not mine")
    outside = v.temp / "outside"
    outside.mkdir()
    (outside / "keep.txt").write_text("keep")
    (v.home / "Documents/link").symlink_to(outside)
    app, window = v.main_window()
    v.key("ctrl+t", "ctrl+a")
    v.words("MINE")
    time.sleep(.6)
    v.words("X")
    time.sleep(.6)
    title = v.x("getwindowname", window)
    v.until(lambda: list(v.home.rglob("*.recovery")), "the main window has a recovery copy", 60)
    before = settle(v)
    options = v.settings()

    start_lesson(v, app, window)
    v.key("F7", "ctrl+a")
    v.words("OTHER")
    v.until(lambda: v.report()["done"], "a step is done")
    # Every key that opens a file, saves or exports.
    for keys in ("ctrl+n", "ctrl+o", "ctrl+shift+e", "ctrl+shift+a", "ctrl+shift+m"):
        v.key(keys)
        time.sleep(.5)
        r = v.report()
        v.check(r["refused"] or r["open"] or v.windows("xport") or v.windows("Save"), f"{keys} says something")
        v.key("Escape")
        time.sleep(.2)
    routes(v, lambda: v.key("alt+f"), ("New", "Open", "Save project as", "Recovery"))
    # A copy made by hand belongs to the practice window, as the automatic ones do.
    v.key("alt+f")
    v.click(v.item("Create recovery copy now", "File menu"))
    v.until(lambda: list(v.report()["root"].rglob("*.recovery")), "the copy is in the practice folder", 5)
    v.key("ctrl+s")
    v.until(lambda: list(v.report()["root"].glob("work/*.rbsb3d")), "Save keeps a practice copy")
    os.kill(v.child(app), signal.SIGKILL)
    v.until(lambda: not v.sessions(), "the folder of a killed window is removed")
    v.check(app.poll() is None, "the main window goes on")
    time.sleep(4)
    same(v, before, "a killed practice window")

    start_lesson(v, app, window)
    practice = v.until(lambda: v.windows("Practice — "), "practice window")[0]
    v.x("windowactivate", "--sync", practice)
    v.key("F7", "ctrl+a")
    v.words("AGAIN")
    time.sleep(1)
    # The main window can be used at the same time.
    v.x("windowactivate", "--sync", window)
    v.key("ctrl+0")
    v.x("windowactivate", "--sync", practice)
    v.key("alt+F4")
    v.until(lambda: not v.child(app) and not v.sessions(), "closing the practice window leaves the lesson")
    time.sleep(4)
    same(v, before, "a cancelled lesson")

    start_lesson(v, app, window)
    for _ in range(7):  # all of it, with Do it for me
        v.until(lambda: not v.report()["working"] and v.report()["card"], "ready")
        step = v.report()["step"]
        v.click(v.report()["doIt"])
        v.until(lambda: v.report()["done"] and not v.report()["working"], "done for me")
        v.click(v.report()["next"])
        v.until(lambda: v.report()["finished"] or v.report()["step"] == step + 1, "next step")
    v.click(v.report()["close"])
    v.until(lambda: not v.sessions(), "the practice folder is removed")
    time.sleep(4)
    same(v, before, "a finished lesson")
    now = v.settings()
    v.check(now == options, f"settings changed: {set(now.items()) ^ set(options.items())}")
    v.check("first-text\\finishedWithHelp=true" in (v.home / ".config/RBSB/RBSB 3D Maker.ini").read_text(), "help is recorded")

    # The Undo history of the main window is its own.
    v.check(v.x("getwindowname", window) == title, "the title of the main window")
    v.x("windowactivate", "--sync", window)
    saved = v.home / "Documents/after.rbsb3d"
    v.key("ctrl+t", "ctrl+z")
    time.sleep(.5)
    v.key("ctrl+s")
    v.until(lambda: v.windows("Save"), "the Save window of the main program")
    time.sleep(.5)
    v.key("ctrl+a")
    v.words(str(saved))
    v.key("Return")
    v.until(saved.exists, "the main project is saved")
    time.sleep(.5)
    content = saved.read_bytes()
    try:
        import zipfile
        with zipfile.ZipFile(saved) as z:
            content = b"".join(z.read(n) for n in z.namelist())
    except zipfile.BadZipFile:
        pass
    v.check(b"MINE" in content and b"MINEX" not in content and b"OTHER" not in content, "Undo of the main window")
    v.check((outside / "keep.txt").read_text() == "keep", "outside")
    v.quit_app(app, window)


def files(v):
    """Every file that the practice window and its helpers open to write."""
    import practice_folder
    parent = v.home / ".cache/rbsb-3d-maker/practice"
    for lesson, steps in (("first-text", 2), ("first-production", 3)):
        folder = practice_folder.make(parent)
        trace = v.temp / f"trace-{lesson}"
        proc = subprocess.Popen(["strace", "-f", "-qq", "-y", "-o", str(trace), "-e", "trace=file,ftruncate,fchmod,connect", v.binary,
                                 "--practice", str(folder), lesson, "0"], env=v.environment(), cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        v.running.append(proc)
        proc.log = str(trace)
        # strace stands between: the window must accept only its real parent.
        code = proc.wait(60)
        v.check(code != 0 and not v.windows("Practice"), "a window whose parent did not make the folder does not open")
        shutil.rmtree(folder)
    found, kept = {}, set()
    helper = v.temp / "traced.py"
    helper.write_text("import sys,time,subprocess;sys.path.insert(0,%r)\nimport practice_folder as p\nfrom pathlib import Path\n"
                      "f=p.make(%r);print(f,flush=True)\nc=p.start(%r,f,sys.argv[1],sys.argv[2]);sys.exit(c.wait())\n" % (str(Path(__file__).parent), str(parent), v.binary))
    (v.home / "Documents/keep.txt").write_text("keep")
    for lesson in ("first-text", "first-production", "export-video", "export-video by hand"):
        trace = v.temp / f"all-{lesson}"
        log = open(v.temp / f"files-{lesson}", "w+")
        proc = subprocess.Popen(["strace", "-f", "-qq", "-y", "-o", str(trace), "-e", "trace=file,ftruncate,fchmod", sys.executable, "-B", str(helper), lesson.split()[0], {"first-text": "0", "first-production": "2"}.get(lesson, "4")],
                                env=v.environment(), stdout=log, stderr=subprocess.STDOUT)
        proc.log = log.name
        v.running.append(proc)
        v.until(lambda: v.report().get("card"), "traced practice window", 90)
        time.sleep(1)
        before = v.snapshot()
        if lesson == "first-production":
            routes(v, lambda: v.click(v.report()["target"]), STUDIO_ADD)
            for _ in range(60):
                if v.report()["focus"] == "productionFileMenu":
                    break
                v.key("Tab")
            v.key("Escape", "Escape")  # does not end the lesson
            routes(v, lambda: v.key("space"), STUDIO_FILE)
        for keys in (["ctrl+s", "ctrl+shift+e"] if lesson == "first-text" else ["ctrl+s"]):
            v.key(keys)
            time.sleep(1.5)
            if keys != "ctrl+s":
                v.key("Return")
                time.sleep(2)
                v.key("Escape")
        for _ in range(1 if lesson.startswith("export-video") else 2):
            v.until(lambda: not v.report().get("working"), "ready", 40)
            if lesson.endswith("by hand"):  # through the export window
                v.click(v.report()["target"])
                v.export_dialog(True, None)
            elif v.report()["done"]:
                v.click(v.report()["next"])
            else:
                v.click(v.report()["doIt"])
            time.sleep(3)
        root = str(v.sessions()[0])
        if lesson.startswith("export-video"):  # a whole video, by FFmpeg
            v.until(lambda: v.report()["done"] and not v.report()["working"], "exported", 120)
        else:
            v.until(lambda: list(Path(root).rglob("*.recovery")), "a recovery copy inside the practice folder", 60)
        made = [str(p.relative_to(root)) for p in Path(root).rglob("*") if p.is_file()]
        kept.update(m.rsplit(".", 1)[-1] for m in made)
        for pid in subprocess.run(["pgrep", "-f", "--", f"--practice {root}"], capture_output=True, text=True).stdout.split():
            os.kill(int(pid), signal.SIGTERM)
        proc.wait(20)
        same(v, before, f"practice with {lesson}")
        outside, inside = set(), 0
        for line in trace.read_text(errors="replace").splitlines():
            call = line.split(None, 1)[1] if " " in line else ""
            name = call.split("(", 1)[0]
            if " = -1 " in call:
                continue
            opened = name in ("open", "openat", "creat") and ("O_WRONLY" in call or "O_RDWR" in call or "O_CREAT" in call)
            if not opened and name not in ("rename", "renameat", "renameat2", "unlink", "unlinkat", "mkdir", "mkdirat", "symlink", "symlinkat", "link", "linkat", "chmod", "fchmod", "fchmodat", "truncate", "ftruncate", "utimensat", "rmdir"):
                continue
            paths = re.findall(r'"(/[^"]*)"', call) or re.findall(r"<(/[^>]*)>", call)
            relative = re.findall(r'"([^"/][^"]*)"', call)
            if not paths and relative:
                paths = re.findall(r"AT_FDCWD<(/[^>]*)>", call)
            for path in paths:
                if path == root or path.startswith(root + "/"):
                    inside += 1
                elif not re.match(r"/(dev/(null|shm/|dri/|tty|nvidia|ptmx|urandom|udmabuf)|proc/|memfd:|dev/shm)", path) and not path.endswith(".pyc") and "__pycache__" not in path:
                    outside.add(f"{name} {path}")
        # The helper that stands for the main window makes the folder itself.
        outside = {o for o in outside if not o.startswith("mkdir") or root not in o}
        found[lesson] = (inside, sorted(outside))
        practice_dir = Path(root)
        shutil.rmtree(practice_dir, ignore_errors=True)
    v.check({"recovery", "rbsb3d", "png", "rbsbshow", "mp4"} <= kept, f"recovery copy, practice project, production, video and picture are kept inside: {kept}")
    for lesson, (inside, outside) in found.items():
        v.check(inside > 10, f"{lesson}: the trace shows the writes ({inside})")
        v.check(not outside, f"{lesson} wrote outside its folder: {outside}")
        print(f"{lesson}: {inside} changes to files, all inside the practice folder", flush=True)


def ended(pid):
    try:
        return "State:\tZ" in Path(f"/proc/{pid}/status").read_text()
    except (FileNotFoundError, ProcessLookupError):  # it may go while this reads
        return True


def trouble(v):
    """Failed starts, old folders, crashes and a second start."""
    parent = v.home / ".cache/rbsb-3d-maker/practice"
    parent.mkdir(parents=True, mode=0o700)
    outside = v.temp / "outside"
    outside.mkdir()
    (outside / "keep.txt").write_text("keep")
    import practice_folder
    old = practice_folder.make(parent)
    (old / "work").mkdir()
    (old / "work/link").symlink_to(outside)
    (old / "work/file").write_text("old")
    strange = parent / "my-own-folder"
    strange.mkdir()
    (strange / "file").write_text("x")
    (parent / "session-AAAAAA").symlink_to(outside)

    # Nothing but the main window may start one.
    for arguments in (["--practice"], ["--practice", str(v.home / "Documents"), "first-text", "0"], ["--practice", str(outside), "first-text", "0"],
                      ["--practice", str(old), "no-such-lesson", "0"], ["--practice", str(old), "first-text", "99"]):
        done = subprocess.run([v.binary, *arguments], env=v.environment(), capture_output=True, timeout=30)
        v.check(done.returncode not in (0, -6, -11), f"{arguments} is refused ({done.returncode})")
    print("Refused: five wrong starts", flush=True)
    folder = practice_folder.make(parent)
    done = practice_folder.start(v.binary, folder, "first-text", env=v.environment(QT_XCB_GL_INTEGRATION="none"), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    said = done.communicate(timeout=60)[0]
    v.check(done.returncode not in (0, -6, -11) and b"could not start its 3D graphics" in said, f"no graphics: {done.returncode} {said}")
    practice_folder.delete(folder)
    print("No 3D graphics: it says so and ends", flush=True)

    app, window = v.main_window()
    v.until(lambda: not old.exists(), "an old practice folder is removed", 15)
    v.check((outside / "keep.txt").exists() and (strange / "file").exists(), "only practice folders are removed, and links are not followed")
    (parent / "session-AAAAAA").unlink()
    print("Old folders cleaned up", flush=True)

    # A second start while a lesson is open still goes to the main window.
    start_lesson(v, app, window)
    pid = v.child(app)
    second = v.start()
    v.until(lambda: second.poll() is not None, "a second start ends", 30)
    v.check(second.returncode == 0 and len(v.windows(v.MAIN)) == 1 and v.child(app) == pid, "one main window, and the lesson goes on")
    print("Second start: one main window", flush=True)
    # It must end with the main window, also when that one is killed.
    app.kill()
    app.wait()
    v.until(lambda: ended(pid), "the practice window ends with the main window")
    left = v.sessions()
    v.check(left, "the folder is left for the next start")
    print("Main window killed: the practice window ended too", flush=True)

    # No room for the folder: the main window says so and goes on.
    app, window = v.main_window()
    for _ in range(10):  # a recovery offer may be open
        if not v.windows("Recover"):
            break
        v.key("Escape")
        time.sleep(.3)
    v.until(lambda: not [p for p in v.sessions() if p in left], "the folder of the killed one is removed", 15)
    shutil.rmtree(parent)
    parent.write_text("a file is in the way")
    v.open_centre(window)
    v.key(*v.to_lesson("first-text"), "space")
    time.sleep(1)
    centre = v.windows("Learning Centre")[0]
    subprocess.run(["import", "-window", centre, str(v.pictures / "trouble-message.png")], check=False)
    v.check(app.poll() is None and not v.child(app), "no practice window, and the main window goes on")
    parent.unlink()
    v.x("windowactivate", "--sync", centre)
    v.key("space")
    v.until(lambda: v.child(app), "it starts when the obstacle is gone")
    v.until(lambda: v.report().get("card"), "the card", 60)
    print("Failed start: message, and it works afterwards", flush=True)
    v.quit_app(app, window)
    v.until(lambda: not v.sessions(), "closing the main window closes the lesson")

    # One that dies while it starts.
    app, window = v.main_window()
    v.check(not v.windows("Learning Centre"), "nothing opens by itself")
    v.open_centre(window)
    v.key(*v.to_lesson("first-text"), "space")
    os.kill(v.until(lambda: v.child(app), "it starts"), signal.SIGKILL)
    v.until(lambda: not v.sessions(), "its folder is removed")
    time.sleep(.5)
    subprocess.run(["import", "-window", v.windows("Learning Centre")[0], str(v.pictures / "trouble-crash.png")], check=False)
    v.check(app.poll() is None, "the main window goes on")
    print("Killed while starting: the main window goes on", flush=True)

    # From the Studio, which blocks the designer but not the lesson.
    v.x("windowactivate", "--sync", v.windows("Learning Centre")[0])
    v.key("Escape")
    v.x("windowactivate", "--sync", window)
    time.sleep(.3)
    v.key("alt+a")
    time.sleep(.3)
    v.key("Down", "Down", "Down", "Down", "Return")
    studio = v.until(lambda: v.windows("Production Studio"), "the Studio")[0]
    time.sleep(1)
    v.click_in(studio, 1107, 18)
    centre = v.until(lambda: v.windows("Learning Centre"), "the Learning Centre of the Studio")[0]
    v.x("windowactivate", "--sync", centre)
    time.sleep(.3)
    v.key(*v.to_lesson("first-text"), "space")
    v.until(lambda: v.report().get("card"), "a lesson from the Studio", 60)
    subprocess.run(["import", "-window", "root", str(v.pictures / "trouble-studio.png")], check=False)
    v.key("F7", "ctrl+a")
    v.words("STUDIO")
    v.until(lambda: v.report()["done"], "the lesson can be used beside the Studio")
    v.x("windowactivate", "--sync", v.windows("Practice — ")[0])
    v.key("alt+F4")
    v.until(lambda: not v.sessions(), "it closes")
    print("Learn button of the Studio works", flush=True)
