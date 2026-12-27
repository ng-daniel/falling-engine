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

- Git, CMake 3.24 or newer, Ninja, and a C++20-compatible compiler
- A machine with OpenGL 3.3 support
- Linux dev. packages used by GLFW and OpenGL

Install the system dependencies:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build git curl zip unzip tar \
  pkg-config libgl1-mesa-dev libglu1-mesa-dev libxinerama-dev \
  libxcursor-dev xorg-dev
```

Clone the repository, then configure and build a debug version of the game:

```bash
git clone https://github.com/ng-daniel/falling-engine.git falling-engine
cd falling-engine
cmake --preset debug
cmake --build build/debug --target game
```

*To build everything, including the asset header generator and the engine
tests, run this instead of targeting the game specifically:*

```bash
cmake --build build/debug
```

The configure step uses GLFW and GLM from your system if they are installed, and
otherwise downloads pinned versions. The downloaded GLFW supports X11 only by
default; add `-DGLFW_BUILD_WAYLAND=ON` for Wayland, which needs
[extra packages](https://www.glfw.org/docs/3.4/compile.html#compile_deps_wayland).

Then, from the repository root, run:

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

### Using vcpkg (optional)

If you prefer to get GLFW and GLM from [vcpkg](https://github.com/microsoft/vcpkg),
set `VCPKG_ROOT` to its absolute path and use the `debug-vcpkg` or
`release-vcpkg` preset. They build into `build/debug-vcpkg` and
`build/release-vcpkg`.

## Using the Engine in Your Project

The API is not stable yet. With CMake 3.24 or newer:

```cmake
include(FetchContent)
FetchContent_Declare(falling_engine
    GIT_REPOSITORY https://github.com/ng-daniel/falling-engine.git
    GIT_TAG main # preferably a specific commit
)
FetchContent_MakeAvailable(falling_engine)

target_link_libraries(my_game PRIVATE falling::engine)
```

Only the library is built by default. To also build the rest, turn on
`FALLING_BUILD_EXAMPLES`, `FALLING_BUILD_TOOLS` or `FALLING_BUILD_TESTS`.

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
