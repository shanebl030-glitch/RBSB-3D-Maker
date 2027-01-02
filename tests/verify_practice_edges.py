"""The part of verify_practice.py about steps that could be skipped: playback
that goes on, a result undone just before Next, and a next step that is already
done. Created By Shane BlackbuRn"""
import time

from verify_practice_pace import at, drag_slider, moves, slider, stays, wait_done


def begin(v, lesson, step):
    """A practice window of its own at this step."""
    import practice_folder
    folder = practice_folder.make(v.home / ".cache/rbsb-3d-maker/practice")
    proc = practice_folder.start(v.binary, folder, lesson, step, env=v.environment(), stdout=v.subprocess.DEVNULL, stderr=v.subprocess.DEVNULL)
    proc.log = "/dev/null"
    v.running.append(proc)
    v.until(lambda: v.report().get("card"), "the card", 60)
    window = v.until(lambda: v.windows("Practice — "), "practice window")[0]
    v.x("windowactivate", "--sync", window)
    at(v, step)

    def end():
        proc.terminate()
        proc.wait(20)
        practice_folder.delete(folder)
    return end


def run(part, v):
    {"playback": playback, "undone": undone, "ready": ready, "ending": ending, "keys": keys, "search": search, "own": own}[part](v)
    if part == "undone":
        typing(v)


def playback(v):
    """Play the example: it loops, and only stopping it ends the step."""
    end = begin(v, "first-production", 1)
    v.click(at(v, 1)["target"])
    stays(v, 1, "playback that goes on", 9)
    v.check(not v.report()["done"] and v.report()["hint"], "it says what is missing")
    v.click(v.report()["next"])
    stays(v, 1, "Next while it plays", 1)
    v.click(v.report()["target"])
    stopped = time.time()
    wait_done(v, 1)
    moves(v, 1, "stopped with the mouse", 1, stopped)
    v.click(at(v, 2)["back"])
    at(v, 1)
    v.key("F7", "space")
    stays(v, 1, "playback started with the keyboard", 5)
    v.key("space")
    wait_done(v, 1)
    v.key("space")  # once more during the wait
    v.until(lambda: not v.report()["done"], "playing again")
    stays(v, 1, "played again during the wait", 4)
    v.key("space")
    stopped = time.time()
    wait_done(v, 1)
    moves(v, 1, "stopped with the keyboard", 1, stopped)
    v.click(at(v, 2)["back"])
    v.click(at(v, 1)["doIt"])
    v.until(lambda: v.report()["done"] and not v.report()["working"], "done for me: started and stopped")
    stays(v, 1, "Do it for me")
    end()


def undone(v):
    """Undo and Next as fast as they can come."""
    end = begin(v, "first-text", 2)
    for wait in (.2, .5, 1, 1.5, 2, 2.5):
        drag_slider(v, slider(v, 2))
        wait_done(v, 2)
        time.sleep(wait)
        v.x("key", "--delay", 0, "ctrl+z", "alt+n")
        stays(v, 2, f"Undo and Next at once, {wait} s after the action", .8)
        v.check(not v.report()["done"], "undone")
    end()


def ready(v):
    """The next step is done before it begins: it is shown, not skipped."""
    end = begin(v, "first-keyframes", 1)
    start = v.report()["target"]  # Start keyframes, where it is once the panel is open
    v.click(v.report()["back"])
    at(v, 0)
    for late in (0, 1.2, 1.4, 1.5, 1.6, 1.8, 2.2):
        v.click(at(v, 0)["target"])
        v.until(lambda: v.report()["done"], "open")
        last = time.time()
        if not late:  # left alone
            v.click(start)
            v.until(lambda: v.report()["step"] == 1, "goes on")
            stays(v, 1, "a step that was done before it began")
            v.check(v.report()["done"], "and Next is on")
            v.key("alt+n")
            at(v, 2)
            v.click(v.report()["back"])
        else:
            v.click(start)
            time.sleep(max(0, last + late - time.time()))
            v.x("key", "--delay", 40, "alt+n", "alt+n", "alt+n")
            v.until(lambda: v.report()["step"] != 0, "goes on")
            stays(v, 1, f"Next three times with the next step done, {late} s after the action")
        v.click(at(v, 1)["back"])
        at(v, 0)
    end()


def typing(v):
    """After a long pause the lesson goes on, but the words still arrive."""
    end = begin(v, "first-text", 0)
    v.key("F7", "ctrl+a")
    v.words("HEL")
    at(v, 1)
    v.check(v.report()["focus"] == "artworkText", "typing can go on")
    v.words("LO")
    stays(v, 1, "words that come later", 4)
    end()


def ending(v):
    """The last step of every lesson: when it counts, what it says, and what
    is remembered after a new start."""
    settings = v.home / ".config/RBSB/RBSB 3D Maker.ini"
    settings.parent.mkdir(parents=True)
    settings.write_text("[learning]\n" + "".join(f"{name}\\step={step}\n{name}\\assisted=false\n" for name, step in
                                               (("first-text", 6), ("first-production", 7), ("first-keyframes", 8))) + "offered=true\n")

    def completed(lesson):
        return f"{lesson}\\finished=true" in settings.read_text()

    def go_on(lesson):
        v.open_centre(window)
        v.key(*v.to_lesson(lesson), "space")
        v.until(lambda: v.child(app) and v.report().get("lesson") == lesson and v.report()["card"], f"{lesson} opens", 60)
        return v.settled(v.report())

    def play(seconds=None):
        for _ in range(3):
            r = v.settled(v.report())
            if r["name"] == "productionPlay":
                break
            v.click(r["target"])  # Restart
        v.click(r["target"])
        if seconds:
            time.sleep(seconds)
            v.key("space")

    def picture(name):
        time.sleep(.5)
        v.subprocess.run(["import", "-window", "root", str(v.pictures / f"ending-{name}.png")], check=False)

    def back_to_centre(how):
        how()
        v.until(lambda: not v.child(app) and not v.sessions(), "the practice window closes")
        v.until(lambda: "Learning Centre" in v.x("getactivewindow", "getwindowname"), "the Learning Centre is in front")

    # Keyframes, by itself.
    app, window = v.main_window()
    r = go_on("first-keyframes")
    practice = v.windows("Practice — ")[-1]
    v.x("windowactivate", "--sync", v.windows("Learning Centre")[0])
    v.key("Escape")
    v.until(lambda: not v.windows("Learning Centre"), "the Learning Centre is closed meanwhile")
    v.x("windowactivate", "--sync", practice)
    r = v.settled(v.report())
    v.check(r["button"] == "Next", "one more step")  # an older version kept its last step: it is found again
    v.click(r["next"])
    stays(v, 8, "Next before the result")
    play(.8)
    stays(v, 8, "playback that was stopped early")
    play()
    v.until(lambda: v.report()["step"] == 9, "the last step", 30)
    r = v.settled(v.report())
    v.check(r["button"] == "Finish", "Finish instead of Next")
    v.click(r["next"])
    stays(v, 9, "Finish before the last action")
    v.check(not completed("first-keyframes"), "not completed yet")
    v.click(r["target"])  # Timeline / Keyframes…
    v.until(lambda: v.report()["note"], "the Timeline window")
    time.sleep(4)
    v.check(not v.report()["finished"] and not completed("first-keyframes"), "it can be looked at for as long as one likes")
    v.click(v.item("Cancel", "Timeline window"))
    v.until(lambda: v.report()["done"], "the last action")
    v.until(lambda: completed("first-keyframes"), "completion is saved at once", 2)
    picture("keyframes-done")
    v.until(lambda: v.report()["finished"], "finishes by itself", 8)
    v.check(v.report()["title"] == "✓ Tutorial completed" and v.report()["next"], "confirmation, and the next tutorial")
    picture("keyframes-completed")
    back_to_centre(lambda: v.click(v.report()["close"]))
    picture("centre")
    print("Keyframes: completed by itself, back in the Learning Centre", flush=True)

    # The same from the Studio of the main window, which blocks the rest.
    v.key("Escape")
    v.x("windowactivate", "--sync", window)
    v.key("alt+a")
    v.key("Down", "Down", "Down", "Down", "Return")
    studio = v.until(lambda: v.windows("Production Studio"), "the Studio")[0]
    v.x("windowactivate", "--sync", studio)
    time.sleep(1)
    v.click_in(studio, 1107, 17)  # Learn
    v.until(lambda: v.windows("Learning Centre"), "Learn")
    time.sleep(.5)
    v.key(*v.to_lesson("first-text"), "space")
    v.until(lambda: v.report().get("lesson") == "first-text" and v.report()["card"], "first-text opens", 60)
    v.act_mouse(at(v, 6))
    v.until(lambda: v.report()["finished"], "finishes by itself", 12)
    v.check(completed("first-text"), "first-text is completed")
    picture("text-completed")
    back_to_centre(lambda: v.key("alt+l"))
    print("First text: started from the Studio, and back there", flush=True)
    v.key("Escape")
    v.x("windowactivate", "--sync", studio)
    v.key("Escape")
    v.quit_app(app, window)

    # By hand, after a new start; then the next tutorial.
    settings.write_text(settings.read_text().replace("offered=true", "offered=true\nautomatic=false"))
    app, window = v.main_window()
    r = go_on("first-production")
    play()
    v.until(lambda: v.report()["done"], "the result", 30)
    stays(v, 7, "the last step, by hand", 5)
    v.click(v.report()["next"])
    v.until(lambda: v.report()["finished"], "Finish")
    v.check(v.report()["button"] == "Start next tutorial", "the next tutorial is offered")
    picture("production-completed")
    time.sleep(1.5)
    v.click(v.report()["next"])
    v.until(lambda: v.report().get("lesson") == "first-keyframes" and v.report()["card"], "the next tutorial", 60)
    v.quit_app(app, window)

    # Closed at the last moment: the result was right, so it counts.
    settings.write_text("[learning]\nfirst-text\\step=6\nfirst-text\\assisted=false\noffered=true\n")
    app, window = v.main_window()
    go_on("first-text")
    v.key("alt+F4")
    v.until(lambda: not v.child(app), "closed before the result")
    v.check(not completed("first-text"), "nothing done, nothing completed")
    v.quit_app(app, window)  # the Learning Centre would keep its focus
    app, window = v.main_window()
    go_on("first-text")
    v.act_mouse(at(v, 6))
    v.until(lambda: v.report()["done"], "the result")
    v.key("alt+F4")
    v.until(lambda: not v.child(app), "closed after the result")
    v.check(completed("first-text"), "completed, although the window was closed")
    v.quit_app(app, window)
    app, window = v.main_window()
    v.open_centre(window)
    picture("centre-after-restart")
    v.check(completed("first-text"), "still completed after a new start")
    print("Closed at the end: completed, also after a new start", flush=True)
    v.key("Escape")
    v.quit_app(app, window)


def search(v):
    """Categories and search in the Learning Centre, with what was finished."""
    settings = v.home / ".config/RBSB/RBSB 3D Maker.ini"
    settings.parent.mkdir(parents=True)
    settings.write_text("[learning]\ncamera\\finished=true\nsaving\\step=4\nsaving\\assisted=false\noffered=true\n")
    app, window = v.main_window()
    centre = v.open_centre(window)

    def picture(name):
        time.sleep(.4)
        v.subprocess.run(["import", "-window", centre, str(v.pictures / f"search-{name}.png")], check=False)

    picture("all")
    v.key("ctrl+f")
    v.words("nothing like this")
    picture("none")
    v.key("Tab", "Tab", "space")  # Show all lessons, which goes back to the search
    v.words("recovery")
    picture("recovery")
    v.key("Tab", "Tab", "space")
    v.until(lambda: v.child(app) and v.report().get("lesson") == "saving" and v.report()["card"], "the lesson that was found", 60)
    at(v, 4)
    v.key("alt+F4")
    v.until(lambda: not v.child(app), "closed")
    # A category: the first lesson of Export is then the first button.
    v.x("windowactivate", "--sync", centre)
    v.key("ctrl+f", "ctrl+a", "BackSpace", "Tab", "End", "Tab")
    picture("export")
    v.key("space")
    v.until(lambda: v.report().get("lesson") == "export-video" and v.report()["card"], "the lesson of the category", 60)
    v.key("alt+F4")
    v.until(lambda: not v.child(app) and not v.sessions(), "closed")
    v.check("camera\\finished=true" in settings.read_text() and "saving\\step=4" in settings.read_text(), "progress is kept")
    v.quit_app(app, window)


def own(v):
    """Without a lesson: from a saved project to keyframes of one's own, by
    both ways that the lesson names."""
    import json

    def save(name):
        path = v.home / "Documents" / name
        v.until(lambda: v.windows("Save"), "the Save window")
        time.sleep(.5)
        v.key("ctrl+a")
        v.words(str(path))
        v.key("Return")
        v.until(path.exists, f"{name} is saved")
        time.sleep(.5)
        return path

    def moments(path):
        """The keys of every track of the only layer, as they are in the file."""
        layer = json.loads(path.read_text())["scenes"][0]["layers"][0]
        text = json.dumps(layer["artwork"])
        v.check('"tracks"' in text, "the layer has keyframes")

        def find(node):
            if isinstance(node, dict):
                return node["tracks"] if "tracks" in node else next((f for f in map(find, node.values()) if f), None)
            return None
        return [track["keys"] for track in find(layer["artwork"])]

    def picture(name):
        v.subprocess.run(["import", "-window", "root", str(v.pictures / f"own-{name}.png")], check=False)

    (v.home / "Documents").mkdir(exist_ok=True)
    app, window = v.main_window()
    v.key("ctrl+s")
    project = save("mine.rbsb3d")
    content = project.read_bytes()
    v.key("alt+a")
    time.sleep(.4)
    picture("menu")
    v.key("Down", "Down", "Down", "Down", "Return")  # Production Studio
    studio = v.until(lambda: v.windows("Production Studio"), "the Studio")[0]
    time.sleep(1.5)
    v.click_in(studio, 60, 80)  # the layer
    v.click_in(studio, 1200, 271)  # Timeline / Keyframes…
    timeline = v.until(lambda: v.windows("Professional animation timeline"), "the Timeline window")[0]
    time.sleep(1)
    v.click_in(timeline, 697, 568)  # halfway along the seconds
    v.click_in(timeline, 980, 532)  # Add key
    v.click_in(timeline, 960, 238)  # Rotate Y
    v.key("ctrl+a")
    v.words("90")
    v.key("Tab")
    picture("timeline")
    v.click_in(timeline, 1068, 806)  # Apply timeline
    v.until(lambda: not v.windows("Professional animation timeline"), "it closes")
    v.key("ctrl+s")
    first = moments(save("window.rbsbshow"))
    v.check(len(first) == 1 and len(first[0]) == 3, f"three keys from the Timeline window: {first}")
    v.check("90" in json.dumps(first[0][1]), f"and the middle one is turned: {first}")
    v.key("ctrl+z")
    time.sleep(.5)
    v.click_in(studio, 58, 701)  # Keyframes, below Play
    time.sleep(.8)
    picture("panel")
    v.click_in(studio, 66, 671)  # Start keyframes
    time.sleep(.5)
    v.click_in(studio, 700, 617)  # the seconds
    v.click_in(studio, 1110, 592)  # Add key
    time.sleep(.5)
    picture("keys")
    v.key("ctrl+s")
    time.sleep(2)
    second = moments(v.home / "Documents/window.rbsbshow")
    v.check(len(second) == 1 and len(second[0]) == 3 and second != first, f"three keys from the panel: {second}")
    v.x("windowactivate", "--sync", studio)
    v.key("alt+F4")
    v.until(lambda: not v.windows("Production Studio"), "the Studio closes")
    v.check(project.read_bytes() == content and not v.sessions(), "the project itself is as it was, and no practice began")
    v.quit_app(app, window)


def keys(v):
    """Select the first key: every place of the diamond counts, the other key
    does not, and the card never talks of another key when there is none."""
    def press(x, y, times=1):
        v.x("mousemove", x, y)
        for _ in range(times):
            v.x("click", 1)
            time.sleep(.08)

    def middle(r):
        return r["target"][0] + r["target"][2] // 2, r["target"][1] + r["target"][3] // 2

    def another():
        return "another key" in v.report()["hint"]

    def last_key(r):  # at the size the Studio opens with
        return middle(r)[0] + 1048, middle(r)[1]

    # Nothing clicked yet, so there is no other key.
    wrong = []
    end = begin(v, "first-keyframes", 2)
    for dx, dy in ((-9, 0), (-6, -3), (-4, 0), (-1, 5), (0, 0), (5, 0), (9, 0), (-9, -9), (9, 9)):
        r = at(v, 2)
        v.check(not r["done"] and not another(), f"before any click: {r['hint']!r}")
        x, y = middle(r)
        press(x + dx, y + dy)
        since = time.time()
        time.sleep(.5)
        if v.report()["done"]:
            moves(v, 2, f"one click at {dx:+d}, {dy:+d}", 1, since)
            v.click(at(v, 3)["back"])
        else:
            wrong.append((dx, dy))
    end()
    v.check(not wrong, f"the first key was not selected by a click at {wrong}")

    # The other key, and the empty line, are not the first key.
    end = begin(v, "first-keyframes", 2)
    r = at(v, 2)
    press(*last_key(r))
    v.until(another, "the other key: says so")
    stays(v, 2, "the other key")
    press(middle(r)[0] + 300, middle(r)[1])
    v.until(lambda: not another(), "no key selected: nothing about another key")
    stays(v, 2, "no key")
    press(*last_key(r), times=3)
    v.until(another, "the other key, three times")
    stays(v, 2, "the other key, three times")
    press(middle(r)[0] - 5, middle(r)[1])
    since = time.time()
    wait_done(v, 2)
    v.check(not v.report()["hint"], "the hint is gone")
    moves(v, 2, "first the other key, then the right one", 1, since)
    end()

    # Clicking again, on either half, keeps it selected and waits again.
    end = begin(v, "first-keyframes", 2)
    x, y = middle(at(v, 2))
    for dx in (4, -4, 0, -8, 8, -2):
        press(x + dx, y)
        time.sleep(.4)
        v.check(v.report()["step"] == 2 and v.report()["done"], f"clicked again at {dx:+d}")
    press(x - 3, y, times=4)
    since = time.time()
    v.check(v.report()["done"], "four fast clicks")
    moves(v, 2, "after repeated clicks", 1, since)
    end()

    # Selected with the keyboard before the step began (the card still covers
    # the key): it is done, and Next goes on.
    end = begin(v, "first-keyframes", 1)
    v.click(at(v, 1)["target"])
    v.until(lambda: v.report()["done"], "two keys")
    time.sleep(.3)
    v.key("Home")
    r = at(v, 2)
    v.check(r["done"] and not another(), "selected before the step began")
    time.sleep(1.5)
    v.click(v.report()["next"])
    at(v, 3)
    end()
