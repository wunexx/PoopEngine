local hud = {}

local ACCENT = { 255, 228, 120 }

local menu
local menu_visible = false
local reload_bar
local colliders_button

local function colliders_label()
	return debug_draw.colliders() and "Colliders: on" or "Colliders: off"
end

local function menu_button(y, text, on_click)
	return ui.create_button{ parent = menu, anchor = "top", y = y, text = text, on_click = on_click }
end

function hud.toggle_menu()
	menu_visible = not menu_visible
	ui.set(menu, { visible = menu_visible })
	engine.set_paused(menu_visible)
end

function hud.toggle_colliders()
	debug_draw.set_colliders(not debug_draw.colliders())
	ui.set(colliders_button, { text = colliders_label() })
end

function hud.set_reload(fraction)
	ui.set(reload_bar, { value = fraction, color = fraction < 1 and { 200, 120, 60 } or { 90, 200, 110 } })
end

function hud.create(actions)
	ui.set_style("button", { w = 240, h = 32, border = 1, border_color = { 255, 255, 255, 40 } })

	local status = ui.create_panel{ x = 8, y = 8, w = 260, h = 52, color = { 0, 0, 0, 150 } }
	ui.create_text{ parent = status, x = 10, y = 10, text = "SANDBOX", size = 16, text_color = ACCENT }
	ui.create_text{ parent = status, x = 10, y = 32, text = "Esc: menu", size = 8, text_color = { 190, 190, 200 } }
	ui.create_image{ parent = status, anchor = "top_right", x = -96, y = 9, image = "ui/pellet.png", scale = 2 }
	reload_bar = ui.create_progress_bar{
		parent = status,
		anchor = "top_right",
		x = -10,
		y = 12,
		w = 80,
		h = 10,
		value = 1,
		border = 1,
		border_color = { 255, 255, 255, 60 },
	}

	menu = ui.create_panel{
		anchor = "center",
		w = 280,
		h = 230,
		visible = false,
		color = { 16, 16, 24, 230 },
		border = 2,
		border_color = ACCENT,
	}
	ui.create_text{ parent = menu, anchor = "top", y = 18, text = "MENU", size = 24, text_color = ACCENT }
	menu_button(64, "Resume", hud.toggle_menu)
	colliders_button = menu_button(104, colliders_label(), hud.toggle_colliders)
	menu_button(144, "Reset scene", function()
		actions.reset()
		hud.toggle_menu()
	end)
	menu_button(184, "Quit", engine.quit)
end

return hud
