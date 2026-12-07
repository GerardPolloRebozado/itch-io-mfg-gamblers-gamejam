# Hamster Heist: Cranked to 11

C++20 + [raylib 6.2](https://www.raylib.com/) game for the itch.io gamblers game jam.
Targets: **Linux**, **Windows**, **Web (WebAssembly via Emscripten)**.

raylib and [raylib-cpp](https://github.com/RobLoach/raylib-cpp) (C++ wrapper, `#include <raylib-cpp.hpp>`) are downloaded automatically by CMake (`FetchContent`), so no system install is needed.

## Project layout

```
.
├── CMakeLists.txt          # build for all platforms
├── CMakePresets.json       # debug / release / windows-cross presets
├── cmake/
│   └── mingw-w64-x86_64.cmake  # toolchain for Linux -> Windows cross-compile
├── src/                    # game sources (*.cpp picked up automatically)
│   └── main.cpp
├── assets/                 # textures, sounds, fonts... (copied next to the exe / preloaded on web)
├── web/
│   └── shell.html          # HTML page template for the web build
├── devenv.nix / devenv.yaml  # Nix dev environment (cmake, gcc, emscripten, mingw, X11/GL libs)
└── .envrc                  # direnv: auto-enters the devenv shell
```

## Dev environment (Nix)

With [devenv](https://devenv.sh) + direnv, run once:

```sh
direnv allow
```

The shell loads automatically every time you `cd` into the project. Without direnv, run `devenv shell`.

On other distros, install `cmake`, `ninja`, a C++ compiler, the X11/GL dev packages
([raylib's list](https://github.com/raysan5/raylib/wiki/Working-on-GNU-Linux)), plus `emsdk` and `mingw-w64` if you need those builds.

## Build

### Linux (native)

```sh
cmake --preset debug -G Ninja      # or: --preset release
cmake --build build/debug
./build/debug/HamsterHeist
```

### Windows

On Windows, with Visual Studio or MinGW:

```sh
cmake --preset release
cmake --build build/release --config Release
```

Cross-compiled from Linux with MinGW-w64:

```sh
cmake --preset windows-cross -G Ninja
cmake --build build/windows-cross
# -> build/windows-cross/HamsterHeist.exe (statically linked, no DLLs needed)
```

### Web (WebAssembly)

Requires Emscripten (`emcmake` / `emcc` on PATH; it's included in the devenv shell).

```sh
emcmake cmake -S . -B build/web -G Ninja
cmake --build build/web
python3 -m http.server -d build/web 8080   # open http://localhost:8080
```

## Notes

- Load assets with paths like `"assets/hamster.png"`. This works on desktop (the folder is copied next to the exe)
  and on web (the folder is preloaded into the virtual filesystem at `/assets`).
