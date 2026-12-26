# Falling Engine

A small and performant data-oriented C++ game engine with:
1. Centralized Asset Database
2. Sparse-Set Entity Component System
3. A (mostly) Stateless OpenGL Rendering Backend
4. Custom C++ component support (scripts)
5. Rigidbody Physics with Sphere and Box colliders

For now, you can inspect the and run the code (main execution is in `game/main.cpp`).

## How to Run the Demo

These instructions target Debian/Ubuntu Linux. I haven't tried it on a Windows machine yet (sorry!).

You will need:

- Git, CMake 3.16 or newer, Ninja, and a C++20-compatible compiler
- [vcpkg](https://github.com/microsoft/vcpkg) (for library dependencies)
- A machine with OpenGL 3.3 support
- Linux dev. packages used by GLFW and OpenGL

Install the system dependencies:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build git curl zip unzip tar \
  pkg-config libgl1-mesa-dev libglu1-mesa-dev libxinerama-dev \
  libxcursor-dev xorg-dev
```

Install vcpkg if you do not already have it, then set `VCPKG_ROOT` to its
absolute path:

```bash
git clone https://github.com/microsoft/vcpkg.git
./vcpkg/bootstrap-vcpkg.sh
export VCPKG_ROOT=/absolute/path/to/vcpkg
```

Clone the repository, then configure and build a debug version of the game:

```bash
git clone https://github.com/ng-daniel/falling-engine.git falling-engine
cd falling-engine
cmake --preset debug
cmake --build build/debug --target game
```

*To build all executables (such as the asset browser/inspector and some
engine tests), run this instead of targeting the game specifically:*

```bash
cmake --build build/debug
```

The configure step reads `vcpkg.json` and installs the C++ dependencies
(OpenGL, GLFW, GLAD, GLM, and Dear ImGui) automatically. Then, from the
repository root, run:

```bash
./build/debug/game/game
```

For an optimized release build, use the release preset and its corresponding
build directory:

```bash
cmake --preset release
cmake --build build/release --target game
./build/release/game/game
```

Run the executable from the repository root because the demo loads assets from
`./game/assets`. Use `WASD` to move,
`Q/E` to move vertically, and the arrow keys to look around.
Close the window to exit.

## Roadmap

Goal
- make a minimum viable engine with solid fundamentals and expandability
- make some example projects
- develop a small singleplayer FPS game with this engine

Completed
- asset manager + serialization (BASICALLY DONE!!!)
- scenes, ECS, components (ALSO DONE!!!)
- renderer, (debug) camera (DONE!!!)
- profiler (to identify bottlenecks) (DONE, for CPU, no GPU profiling yet)
- input system (DONE)
- scripting and custom game logic (DONE)
- physics and collisions (DONE!!!)

MVP Remaining Items
- polish and cleanup (applying what I've learned implementing and testing the engine to improve it)
- making it an actually usable library
- documenting systems (assets, ECS, rendering, input, scripting, transforms, physics)
