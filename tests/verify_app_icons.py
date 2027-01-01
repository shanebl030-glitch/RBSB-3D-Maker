"""Check the actual installed launcher and native sizes; run after CPack install."""
import configparser
import pathlib
import struct
import sys
import xml.etree.ElementTree as ET

root = pathlib.Path(sys.argv[1])
source = pathlib.Path(__file__).resolve().parent.parent / "assets" / "icons"
desktop = root / "share" / "applications" / "rbsb-3d-maker.desktop"
entry = configparser.ConfigParser(interpolation=None)
entry.read(desktop, encoding="utf-8")
assert entry["Desktop Entry"]["Name"] == "RBSB 3D Text Maker"
assert entry["Desktop Entry"]["Icon"] == "rbsb-3d-maker"
assert entry["Desktop Entry"]["StartupWMClass"] == "rbsb-3d-maker"
assert entry["Desktop Entry"]["Exec"] == "rbsb-3d-maker %f"
theme = root / "share" / "icons" / "hicolor"
for size in (16, 22, 24, 32, 48, 64, 128, 256, 512):
    path = theme / f"{size}x{size}" / "apps" / "rbsb-3d-maker.png"
    data = path.read_bytes()
    assert data == (source / f"{size}x{size}" / path.name).read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    width, height, depth, mode = struct.unpack_from(">IIBB", data, 16)
    assert (width, height, depth, mode) == (size, size, 8, 6), path
svg = theme / "scalable" / "apps" / "rbsb-3d-maker.svg"
assert svg.read_bytes() == (source / svg.name).read_bytes()
assert ET.parse(svg).getroot().attrib["viewBox"] == "0 0 256 256"
print("Installed launcher, original SVG and all nine native PNG sizes verified")
