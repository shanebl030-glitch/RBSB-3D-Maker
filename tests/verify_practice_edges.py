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
    {"playback": playback, "undone": undone, "ready": ready}[part](v)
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
