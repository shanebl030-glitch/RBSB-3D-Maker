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
name = "RBSB 3D Text Maker"
for file in ("README.md", "CHANGELOG.md", "docs/ROADMAP.md", "packaging/rbsb-3d-maker.desktop",
             "packaging/rbsb-3d-maker.xml", "src/main.cpp", "src/help_center.cpp", "docs/help_topics.json"):
    assert name in (root / file).read_text(encoding="utf-8"), f"{file}: missing application name"
# The former name may remain only in history and where changing it would lose
# a user's settings: the settings file keeps its original name.
former = "RBSB 3D Maker"
settings = '"RBSB","RBSB 3D Maker"'
assert settings in (root / "src/graphics_preferences.cpp").read_text(encoding="utf-8"), "settings file was renamed"
files = [root / "CMakeLists.txt", root / "README.md", root / "docs/help_topics.json"]
for folder in ("src", "packaging", "assets"):
    files += [p for p in sorted((root / folder).rglob("*")) if p.suffix in (".cpp", ".h", ".qrc", ".desktop", ".xml", ".svg")]
for path in files:
    content = path.read_text(encoding="utf-8").replace(settings, "").replace(".config/RBSB/RBSB 3D Maker.ini", "")
    content = content.replace("was called RBSB 3D Maker until 0.9.0-dev15.", "")
    assert former not in content, f"{path.relative_to(root)}: still uses the former name"
# What keeps updates, projects and protection working must not follow the name.
desktop = (root / "packaging/rbsb-3d-maker.desktop").read_text(encoding="utf-8")
for kept in ("Exec=rbsb-3d-maker %f", "Icon=rbsb-3d-maker", "StartupWMClass=rbsb-3d-maker", "MimeType=application/x-rbsb3d;"):
    assert kept in desktop.splitlines(), f"desktop entry: {kept}"
assert 'set(CPACK_PACKAGE_NAME "rbsb-3d-maker")' in cmake, "package name"
print(f"Release documents agree: {version}, {credit}")
