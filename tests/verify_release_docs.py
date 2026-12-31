#!/usr/bin/env python3
"""Creator credit and version agree across the source tree. Usage: verify_release_docs.py ROOT"""
import re
import sys
from pathlib import Path

root = Path(sys.argv[1])
credit = "Created By Shane BlackbuRn"
text = {name: (root / name).read_text(encoding="utf-8")
        for name in ("CMakeLists.txt", "README.md", "CHANGELOG.md", "docs/ROADMAP.md", "src/app_info.h")}
cmake = text["CMakeLists.txt"]
version = (re.search(r"project\(\S+ VERSION (\S+)", cmake).group(1) + "-" +
           re.search(r"set\(RBSB_PRERELEASE (\S+)\)", cmake).group(1))
for name in ("README.md", "CHANGELOG.md", "docs/ROADMAP.md", "src/app_info.h"):
    assert credit in text[name], f"{name}: missing creator credit"
newest = re.search(r"^## (\S+)", text["CHANGELOG.md"], re.M).group(1)
assert newest == version, f"CHANGELOG starts at {newest}, but the build is {version}"
assert f"Current development version: {version}" in text["README.md"], "README version"
print(f"Release documents agree: {version}, {credit}")
