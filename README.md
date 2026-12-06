# PoopEngine

Inspired by Noita.

## Requirements

- CMake 3.30+ and a C++20 compiler
  - Windows: Visual Studio 2022 with "C++ CMake tools for Windows"
  - macOS: Xcode command line tools (Ninja optional: `brew install ninja`)
- Git

## Building

```sh
git clone --recursive <repo-url>
cd PoopEngine
cmake -B build -G Ninja
cmake --build build
./build/PoopEngine
```

vcpkg is a submodule; CMake points at its toolchain and installs the dependencies from `vcpkg.json` on first configure.

## Libraries

- SDL3
- Box2d
- Lua
- Sol2
- vcpkg