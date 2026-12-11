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
cmake -B build -G Ninja -DPOOP_GAME=sandbox
cmake --build build
./build/dist/sandbox
```

vcpkg is a submodule; CMake points at its toolchain and installs the dependencies from `vcpkg.json` on first configure.

## Games

Games are Lua scripts in `games/<name>/main.lua`. Each build contains one game, chosen with `POOP_GAME`. Configuring without it fails. The executable is named after the game, the game's files are copied into a `scripts` folder next to it and run on start.

```sh
cmake -S . -B build -DPOOP_GAME=sandbox -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/dist/sandbox
```

The value is remembered in the build folder, so it only has to be passed again to switch games.

`build/dist` holds only the finished game: the executable, `scripts` with the game's Lua files and on Windows the DLLs it needs. It is ready to zip and upload as it is. Switching `POOP_GAME` empties it first, so files of the previous game never stay behind. Everything else in `build` is CMake's own and stays out of `dist`. Visual Studio builds put it in `build/dist/<config>` instead.

A game can have a `conf.lua` that returns its settings. It runs before the window opens, every setting is optional and a missing file uses the defaults. Unknown settings or wrong values stop the game with a `[conf]` error.

```lua
return {
	title = "Sandbox",
	width = 1280,
	height = 720,
	scale = 4,
	tick_rate = 100,
	realtime = true,
	physics = true,
	gravity = 200,
	edge_friction = 0.6,
}
```

The defaults are the values above, with the game's folder name as the title. `scale` is the size of one cell in window pixels, so the world is `width / scale` by `height / scale` cells. `gravity` pulls bodies down in pixels per second squared and also sets how hard fluids push on them, `0` is zero gravity. `edge_friction` is the friction of the invisible walls around the world. With `realtime = false` the game runs ticks as fast as the computer allows instead of `tick_rate` per second, each tick still lasts `1 / tick_rate` of game time. The friction of the terrain comes from the `friction` of each solid material, so bodies slide differently on different materials. With `physics = false` Box2D is never created, only the cellular automata runs, `physics.enabled()` returns false and every other `physics` function raises an error.

A script can define `on_start()`, `on_update(dt)`, `on_collision_enter(body, other)` and `on_collision_exit(body, other)`. The collision callbacks run once per body when two bodies start or stop touching, `other` is `physics.TERRAIN` (0) for the static world. It can use these tables:

- `materials`: `define{ name, state, color, density, drag, viscosity, friction }` returns the new id (solids need a density above 0, numbers are checked), `id(name)`
- `world`: `width()`, `height()`, `get(x, y)`, `set(x, y, material)`, `fill_rect(x0, y0, x1, y1, material)`, `fill_circle(x, y, r, material)`
- `physics`: `create_box(x, y, w, h, material, angle, vary_color)`, `create_body(x, y, w, h, pixels, angle, vary_color)` (`vary_color` defaults to false), `enabled()`, `destroy(id)`, `exists(id)`, `set_tag(id, tag)`, `tag(id)`, `find_by_tag(tag)`, `apply_force`, `apply_impulse`, `apply_torque`, `set_velocity`, `position`, `velocity`, `angle`, `mass`, `set_gravity(g)`, `gravity()`
- `input`: `down(key)`, `pressed(key)`, `mouse_position()` (in world pixels), `mouse_down(button)`, `mouse_pressed(button)` (`"left"`, `"middle"`, `"right"`)
- `debug_draw`: `set_colliders(enabled)`, `colliders()`
- `engine`: `quit()` closes the game after the current tick

Only `Air` is built in, every other material is defined by the game. `state` is `powder`, `liquid`, `solid` or `gas`, `color` is `{ r, g, b, a }` with alpha optional. Materials are passed by name (`"sand"`) or id, positions and forces are in pixels. Other files in the game folder can be loaded with `require`.

## Libraries

- SDL3
- Box2d
- Lua
- Sol2
- vcpkg