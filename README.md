# RBSB 3D Maker

An original, Linux-first desktop application for creating 3D text, logos and animations. Designed for Linux Mint 22 / Ubuntu 24.04 with a future Windows port in mind.

## Stage 1 — v0.1.0-dev

Development prototype, not a release. Features: system font selection, multiline text, real extruded glyph meshes with holes, front/side shading, independent three-axis rotation and mouse orbit, zoom, colour selection, and a hardware-accelerated OpenGL preview. No internet required at runtime.

Not yet implemented: bevels, advanced materials, textures, editable lights, shadows, graphic import, animation, project files, undo, and export. The project does not import proprietary Xara files.

## Build on Linux Mint

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev libqt6opengl6-dev libglu1-mesa-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/rbsb-3d-maker
```

GitHub Actions builds the project, runs geometry tests and a software OpenGL smoke test under Xvfb, and generates an installable development package. Real Intel/NVIDIA/AMD driver validation is a separate hardware acceptance gate. No production release without owner approval.

See [development roadmap](docs/ROADMAP.md).

License decision is pending owner approval; public visibility does not grant a software license.
