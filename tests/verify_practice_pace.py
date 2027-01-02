"""The parts of verify_practice.py about lessons that go on by themselves:
when they must, and when they must not. Created By Shane BlackbuRn"""
import re
import time

from verify_practice_safety import start_lesson

LONG = 4.2  # longer than every pause


def run(part, v):
    {"pace": pace, "switch": switch}[part](v)


def stays(v, step, what, seconds=LONG):
    end = time.time() + seconds
    while time.time() < end:
        r = v.report()
        v.check(r["step"] == step and not r["finished"], what)
        time.sleep(.05)
    print("Stays:", what, flush=True)


def moves(v, step, what, least, since):
    v.until(lambda: v.report()["step"] == step + 1, f"goes on: {what}", 8)
    took = time.time() - since
    v.check(took >= least, f"{what}: went on after {took:.2f} s")
    print(f"Goes on after {took:.1f} s: {what}", flush=True)
    time.sleep(.3)
    v.check(v.report()["step"] == step + 1, "one step only")


def at(v, step):
    r = v.until(lambda: v.report() if v.report().get("step") == step and v.report()["card"] else None, f"step {step}")
    return v.settled(r)


def drag_slider(v, r, hold=0):
    x, y = r["handle"][0] + r["handle"][2] // 2, r["handle"][1] + r["handle"][3] // 2
    room = r["target"][0] + r["target"][2] - x
    by = room // 2 if room > 60 else -r["target"][2] // 2
    v.x("mousemove", x, y, "mousedown", 1)
    for i in range(1, 7):
        v.x("mousemove", x + by * i // 6, y)
    if hold:
        v.until(lambda: v.report()["done"], "done while the slider is held")
        stays(v, r["step"], "a slider that is held still", hold)
    v.x("mouseup", 1)


def slider(v, step):
    """Shows the slider of this step, by clicking its tool if it is hidden."""
    for _ in range(4):
        r = at(v, step)
        if r["handle"]:
            return r
        v.click(r["target"])
        time.sleep(.3)
    v.check(False, "the slider")


def wait_done(v, step):
    v.until(lambda: v.report()["done"] or v.report()["step"] != step, "done")
    v.check(v.report()["step"] == step, "not at once")


def pace(v):
    app, window = v.main_window()
    start_lesson(v, app, window)
    at(v, 0)
    stays(v, 0, "a new step without any action")
    v.key("F7", "ctrl+a")
    for letter in "ABC":  # slowly, one letter in two seconds
        v.words(letter)
        last = time.time()
        if letter != "C":
            stays(v, 0, f"a pause after typing {letter}", 2)
    moves(v, 0, "typing", 2.7, last)

    # The font: an open menu holds the lesson.
    v.act_mouse(at(v, 1))
    wait_done(v, 1)
    v.key("alt+h")
    v.until(lambda: v.report()["open"], "Help menu")
    stays(v, 1, "an open menu")
    v.key("Escape")
    closed = time.time()
    if v.report()["open"]:
        v.key("Escape")
    moves(v, 1, "after the menu closed", 1.2, closed)

    # The depth: a held slider, then Undo and Redo during the wait.
    drag_slider(v, slider(v, 2), LONG)
    time.sleep(1)
    v.key("ctrl+z")
    v.until(lambda: not v.report()["done"], "Undo takes the step back")
    stays(v, 2, "a result undone during the wait")
    v.key("ctrl+shift+z")
    redone = time.time()
    wait_done(v, 2)
    moves(v, 2, "after Redo", 2.6, redone)

    # The edge: Stay here, then Back, which needs a new action.
    drag_slider(v, slider(v, 3))
    wait_done(v, 3)
    v.until(lambda: v.report()["stay"], "Stay here")
    print("Card while it waits:", v.report()["card"], flush=True)
    v.subprocess.run(["import", "-window", "root", str(v.pictures / "pace-stay.png")], check=False)
    v.click(v.report()["stay"])
    stays(v, 3, "Stay here")
    v.check(not v.report()["stay"] and v.report()["next"], "Stay here makes room")
    v.click(v.report()["next"])
    at(v, 4)
    v.click(v.report()["back"])
    at(v, 3)
    stays(v, 3, "Back")
    drag_slider(v, slider(v, 3))
    wait_done(v, 3)
    v.key("alt+s")
    stays(v, 3, "Stay here with the keyboard")
    v.key("alt+n")
    at(v, 4)

    # Next at the very moment when the wait ends: one step, never two.
    for late in (2.6, 2.75, 2.85, 2.95, 3.1):
        for _ in range(3):
            r = at(v, 4)
            if r["name"] == "svField":
                break
            v.click(r["target"])
            time.sleep(.3)
        v.click(r["target"], .8, .3)
        last = time.time()
        wait_done(v, 4)
        box = v.report()["next"]
        v.x("mousemove", box[0] + box[2] // 2, box[1] + box[3] // 2)
        time.sleep(max(0, last + late - time.time()))
        v.x("click", "--repeat", 3, "--delay", 60, 1)
        v.until(lambda: v.report()["step"] != 4, "goes on")
        stays(v, 5, f"Next three times, {late} s after the action", 1.5)
        v.click(at(v, 5)["back"])
        at(v, 4)
    v.click(v.report()["doIt"])
    v.until(lambda: v.report()["done"] and not v.report()["working"], "done for me")
    stays(v, 4, "Do it for me")
    v.click(v.report()["next"])

    # Dragging, and the last step.
    r = at(v, 5)
    v.drag(r["target"], 120, 30)
    wait_done(v, 5)
    moves(v, 5, "after turning", 2, time.time())
    v.act_mouse(at(v, 6))
    wait_done(v, 6)
    v.click(v.until(lambda: v.report()["stay"], "Stay here"))
    stays(v, 6, "Stay here in the last step")
    v.click(v.report()["more"])
    v.click(next(b for k, b in v.until(lambda: v.report()["open"], "the card's menu").items() if k.startswith("Restart")))
    at(v, 0)
    stays(v, 0, "Restart")
    v.quit_app(app, window)


def switch(v):
    """An open dialog, Continue, and the setting."""
    settings = v.home / ".config/RBSB/RBSB 3D Maker.ini"
    settings.parent.mkdir(parents=True)
    settings.write_text("[learning]\nfirst-production\\step=3\nfirst-production\\assisted=false\nfirst-text\\finished=true\noffered=true\n")

    def go_on():
        v.open_centre(window)
        v.key("Tab", "Tab", "Tab", "space")  # Help articles, lesson 1, lesson 2
        v.until(lambda: v.child(app), "the lesson starts")
        v.until(lambda: v.report().get("card"), "the card", 60)
        v.check(v.report()["lesson"] == "first-production", "lesson 2")

    def leave():
        v.key("alt+F4")
        v.until(lambda: not v.child(app) and not v.sessions(), "the lesson closes")

    def toggle():
        v.click(v.report()["more"])
        rows = v.until(lambda: v.report()["open"], "the card's menu")
        v.subprocess.run(["import", "-window", "root", str(v.pictures / f"switch-menu-{v.report()['automatic']}.png")], check=False)
        v.click(next(b for k, b in rows.items() if "automatically" in k))

    def type_words(wait):
        v.click(at(v, 3)["target"])
        v.click(v.item("text", "text window"))
        v.key("ctrl+a")
        v.words("WELCOME")
        if wait:
            stays(v, 3, "a window that is still open")
        v.click(v.item("OK", "text window"))

    app, window = v.main_window()
    go_on()
    at(v, 3)
    stays(v, 3, "Continue")
    type_words(True)
    closed = time.time()
    wait_done(v, 3)
    moves(v, 3, "after the window closed", 2.4, closed)
    # Another window in front.
    v.act_mouse(at(v, 4))
    wait_done(v, 4)
    practice = v.windows("Practice — ")[0]
    v.x("windowactivate", "--sync", window)
    stays(v, 4, "another window in front")
    v.x("windowactivate", "--sync", practice)
    v.until(lambda: v.report()["step"] == 5, "goes on when it is in front again")
    v.click(at(v, 5)["back"])
    # Switched off during the wait.
    v.act_mouse(at(v, 4))
    wait_done(v, 4)
    toggle()
    v.check(not v.report()["automatic"], "switched off")
    stays(v, 4, "switched off")
    v.click(v.report()["next"])
    at(v, 5)
    leave()
    v.check("automatic=false" in settings.read_text(), "the setting is kept")
    v.quit_app(app, window)
    app, window = v.main_window()
    go_on()
    v.check(not v.report()["automatic"], "still off after a new start")
    v.click(at(v, 5)["back"])
    v.act_mouse(at(v, 4))
    wait_done(v, 4)
    stays(v, 4, "off after a new start")
    toggle()
    on = time.time()
    moves(v, 4, "switched on again", 2, on)
    leave()
    v.check(re.search("automatic=true", settings.read_text()), "on again")
    v.quit_app(app, window)
