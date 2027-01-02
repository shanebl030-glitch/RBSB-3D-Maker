"""Starts a practice window directly, as the application's own window does.
Created By Shane BlackbuRn"""
import json
import os
import random
import shutil
import string
import subprocess
from pathlib import Path


def make(parent):
    parent = Path(parent).resolve()
    parent.mkdir(parents=True, exist_ok=True)
    name = "session-" + "".join(random.choices(string.ascii_letters + string.digits, k=6))
    folder = parent / name
    folder.mkdir(mode=0o700)
    (folder / "in-use").touch(0o600)
    (folder / "practice.json").write_text(json.dumps({"format": "RBSB practice folder", "folder": name, "process": os.getpid()}))
    return folder


def start(binary, folder, lesson, step=0, *extra, env=None, **options):
    return subprocess.Popen([binary, "--practice", str(folder), lesson, str(step), *map(str, extra)],
                            env=env or dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1"), cwd=folder, **options)


def delete(folder):
    shutil.rmtree(folder, ignore_errors=True)


if __name__ == "__main__":  # BINARY PARENT LESSON STEP [more]: runs it and passes its result on
    import sys
    place = make(sys.argv[2])
    try:
        sys.exit(start(sys.argv[1], place, sys.argv[3], *sys.argv[4:]).wait())
    finally:
        delete(place)
