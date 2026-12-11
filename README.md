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

- `materials`: `define{ name, state, color, density, drag, viscosity, friction, fall_speed }` returns the new id (solids need a density above 0, numbers are checked), `id(name)`
- `world`: `width()`, `height()`, `get(x, y)`, `set(x, y, material)`, `fill_rect(x0, y0, x1, y1, material)`, `fill_circle(x, y, r, material)`
- `physics`: `create_box(x, y, w, h, material, angle, vary_color)`, `create_body(x, y, w, h, pixels, angle, vary_color)` (`vary_color` defaults to false), `enabled()`, `destroy(id)`, `exists(id)`, `set_tag(id, tag)`, `tag(id)`, `find_by_tag(tag)`, `apply_force`, `apply_impulse`, `apply_torque`, `set_velocity`, `position`, `velocity`, `angle`, `mass`, `set_gravity(g)`, `gravity()`
- `input`: `down(key)`, `pressed(key)`, `mouse_position()` (in world pixels), `mouse_down(button)`, `mouse_pressed(button)` (`"left"`, `"middle"`, `"right"`)
- `debug_draw`: `set_colliders(enabled)`, `colliders()`
- `engine`: `quit()` closes the game after the current tick, `set_paused(paused)`, `paused()`
- `ui`: menus and labels, see below

`engine.set_paused(true)` freezes the world: the cellular automata, physics and collision callbacks stop until `engine.set_paused(false)`. `on_update`, input and the interface keep running, so a pause menu works as usual. While paused `world` and `physics` can still be changed and new bodies appear right away, impulses and `set_velocity` take effect on resume, `apply_force` and `apply_torque` do nothing since no time passes.

Only `Air` is built in, every other material is defined by the game. `state` is `powder`, `liquid`, `solid` or `gas`, heavier materials sink through lighter ones except that a liquid never moves into powder, so lava stays on top of sand while sand still sinks through water, `fall_speed` is the most pixels per second a powder, liquid or gas moves (falling, spreading, or rising for gas), so lava with `fall_speed = 12` oozes while water without one moves a cell every tick, `color` is `{ r, g, b, a }` with alpha optional. Materials are passed by name (`"sand"`) or id, positions and forces are in pixels. Other files in the game folder can be loaded with `require`.

## Interface

The `ui` table builds menus, labels and HUDs drawn over the world. Each create function takes a table of properties and returns an id. `ui.set(id, props)` changes any of them later, `ui.destroy(id)` removes an element with everything inside it, `ui.clear()` removes all, `ui.exists(id)`, `ui.rect(id)` returns the element's `x, y, w, h` on screen (nothing while it is hidden), `ui.mouse_over()` is true while the mouse is over a panel or button, `ui.screen_size()` returns the window size. `ui.set_style(type, props)` changes the starting properties of every element of that type created afterwards (`panel`, `text`, `button`, `progress_bar`, `image`), any property except `parent` and `on_click`.

```lua
local menu = ui.create_panel{ anchor = "center", w = 280, h = 160, border = 2, border_color = { 255, 228, 120 } }
ui.create_text{ parent = menu, anchor = "top", y = 16, text = "PAUSED", size = 24 }
ui.create_button{ parent = menu, anchor = "bottom", y = -16, w = 200, h = 32, text = "Quit", on_click = engine.quit }
local hp = ui.create_progress_bar{ x = 8, y = 8, w = 120, h = 10, value = 1 }
ui.create_image{ anchor = "top_right", x = -8, y = 8, image = "ui/icon.png", scale = 2 }
ui.set(hp, { value = 0.5 })
```

- `create_panel{}`: a filled rectangle, needs `w` and `h`, `clip = true` hides the parts of its children outside it
- `create_text{}`: `text`, `font`, `size`, `text_color`, `align`
- `create_button{}`: the text properties plus `on_click`, `hover_color`, `press_color`, `enabled`, `padding`
- `create_progress_bar{}`: `value` from 0 to 1, `back_color`, needs `w` and `h`
- `create_image{}`: `image` (a `.png` or `.bmp` path in the game folder), `scale`, `color` tints it

Every element has `x`, `y`, `w`, `h`, `anchor`, `parent`, `visible` and `color`, panels, buttons, progress bars and images also `border` and `border_color`. Positions are in window pixels. `anchor` (`top_left`, `top`, `top_right`, `left`, `center`, `right`, `bottom_left`, `bottom`, `bottom_right`) picks the point of the parent that `x`, `y` are measured from and the same point of the element, so `anchor = "center"` with no offset centers it. Without a `parent` the parent is the window. Text, buttons and images without `w` and `h` size themselves to their content.

Text uses the built-in 8x8 pixel font unless `font` is a `.ttf` path in the game folder. `size` is the text height in pixels (default 16), the pixel font scales in whole steps of 8. `align` is `left`, `center` or `right` and also aligns the lines of multi-line text. `on_click` runs with the button id when the left mouse button is pressed and released on it, `on_click = false` removes it. Clicks on panels and buttons do not reach `input.mouse_pressed` and `input.mouse_down`, so clicking a menu does not shoot into the world. Text that does not fit its element is cut off at the edge. Unknown properties, wrong values and missing files raise an error and change nothing.

## Libraries

- SDL3
- SDL3_ttf
- Box2d
- Lua
- Sol2
- vcpkg