require("material_defs")
local hud = require("hud")

local PUSH_ACCELERATION = 400
local JUMP_SPEED = 250
local PROJECTILE_SPEED = 300
local RELOAD_TIME = 0.4

local w = world.width()
local h = world.height()

local player
local bodies = {}
local reload = RELOAD_TIME

local function track(id)
	bodies[#bodies + 1] = id
	return id
end

local function build_terrain()
	world.fill_rect(0, h - 8, w, h, "stone")

	world.fill_rect(0, h * 3 // 4, w * 3 // 8, h - 8, "sand")

	local shelfY = h // 3
	local shelfLeft = w // 16
	local shelfRight = w // 4
	local gap = (shelfLeft + shelfRight) // 2
	world.fill_rect(shelfLeft, shelfY, gap - 3, shelfY + 3, "stone")
	world.fill_rect(gap + 3, shelfY, shelfRight, shelfY + 3, "stone")
	world.fill_rect(shelfLeft, shelfY - 24, shelfLeft + 3, shelfY, "stone")
	world.fill_rect(shelfRight - 3, shelfY - 24, shelfRight, shelfY, "stone")
	world.fill_rect(shelfLeft + 3, shelfY - 20, shelfRight - 3, shelfY, "sand")

	local rampLeft = w * 3 // 8
	local rampRight = w * 5 // 8
	local rampTop = h * 3 // 10
	local rampBottom = h * 3 // 4
	for x = rampLeft, rampRight - 1 do
		local y = rampTop + (rampBottom - rampTop) * (x - rampLeft) // (rampRight - rampLeft)
		world.fill_rect(x, y, x + 1, h - 8, "stone")
	end
	world.fill_circle(rampLeft + 8, rampTop - 8, 6, "lava")

	local waterTop = h * 4 // 5
	world.fill_rect(rampRight, waterTop, w, h - 8, "water")

	local sandLeft = rampRight + 5
	world.fill_rect(sandLeft, waterTop - 30, sandLeft + 30, waterTop, "sand")

	local tankLeft = w * 3 // 4
	local tankRight = w - 4
	local tankFloor = h // 4
	world.fill_rect(tankLeft, tankFloor, tankRight - 12, tankFloor + 3, "stone")
	world.fill_rect(tankRight - 6, tankFloor, tankRight, tankFloor + 3, "stone")
	world.fill_rect(tankLeft, tankFloor - 20, tankLeft + 3, tankFloor, "stone")
	world.fill_rect(tankRight, tankFloor - 20, tankRight + 3, tankFloor + 3, "stone")
	world.fill_rect(tankLeft + 3, tankFloor - 16, tankRight, tankFloor - 8, "water")
	world.fill_rect(tankLeft + 3, tankFloor - 8, tankRight, tankFloor, "oil")

	world.fill_circle(w // 2, h // 4, h // 12, "stone")

	world.fill_circle(w * 3 // 8, h // 8, 8, "smoke")
end

local VASE_HALF_WIDTHS = { 4, 2, 2, 2, 3, 4, 5, 6, 6, 6, 6, 6, 5, 5, 4, 4, 3, 4, 4 }
local VASE_WIDTH = 13
local VASE_HEIGHT = #VASE_HALF_WIDTHS

local function vase_pixels(material)
	local pixels = {}
	local center = VASE_WIDTH // 2
	for y = 1, VASE_HEIGHT do
		local half = VASE_HALF_WIDTHS[y]
		for x = 0, VASE_WIDTH - 1 do
			pixels[#pixels + 1] = math.abs(x - center) <= half and material or "air"
		end
	end
	return pixels
end

local function spawn_bodies()
	track(physics.create_box(w * 0.16, h * 0.55, 10, 10, "wood"))
	track(physics.create_box(w * 0.16, h * 0.45, 10, 10, "wood", 0.1))
	track(physics.create_box(w * 0.05, h * 0.6, 20, 8, "stone", 0.2))
	track(physics.create_box(w * 0.28, h * 0.6, 26, 6, "wood", -0.2))
	track(physics.create_box(w * 0.34, h * 0.45, 8, 8, "lead", 0.3))

	track(physics.create_box(w * 0.5, h * 0.08, 44, 5, "wood", 0.05))

	track(physics.create_box(w * 0.42, h * 0.25, 18, 8, "wood", 0.7))
	track(physics.create_box(w * 0.46, h * 0.28, 12, 12, "stone", 0.7))

	track(physics.create_box(w * 0.86, h * 0.7, 36, 5, "wood"))
	track(physics.create_box(w * 0.7, h * 0.45, 12, 12, "stone", 0.7))

	track(physics.create_body(w * 0.11, h * 0.62, VASE_WIDTH, VASE_HEIGHT, vase_pixels("stone"), 0.3))
	player = track(physics.create_body(w * 0.76, h * 0.55, VASE_WIDTH, VASE_HEIGHT, vase_pixels("poop"), 0.4, true))
	physics.set_tag(player, "player")
end

local function shoot()
	local x, y = physics.position(player)
	local mx, my = input.mouse_position()
	local dx, dy = mx - x, my - y
	local length = math.sqrt(dx * dx + dy * dy)
	if length < 1 then return end
	dx, dy = dx / length, dy / length

	local projectile = physics.create_box(x + dx * 16, y + dy * 16, 3, 3, "stone")
	physics.set_tag(projectile, "projectile")
	physics.set_velocity(projectile, dx * PROJECTILE_SPEED, dy * PROJECTILE_SPEED)
end

local function reset()
	for _, id in ipairs(bodies) do
		if physics.exists(id) then physics.destroy(id) end
	end
	for _, id in ipairs(physics.find_by_tag("projectile")) do
		physics.destroy(id)
	end
	bodies = {}

	world.fill_rect(0, 0, w, h, "air")
	build_terrain()
	spawn_bodies()
end

function on_start()
	build_terrain()
	spawn_bodies()
	hud.create({ reset = reset })
end

function on_update(dt)
	if input.pressed("escape") then
		hud.toggle_menu()
	end

	if input.pressed("c") then
		hud.toggle_colliders()
	end

	if engine.paused() then return end

	local mass = physics.mass(player)

	local ax, ay = 0, 0
	if input.down("left") then ax = ax - PUSH_ACCELERATION end
	if input.down("right") then ax = ax + PUSH_ACCELERATION end
	if input.down("up") then ay = ay - PUSH_ACCELERATION end
	if input.down("down") then ay = ay + PUSH_ACCELERATION end

	physics.apply_force(player, mass * ax, mass * ay)

	if input.pressed("space") then
		physics.apply_impulse(player, 0, -mass * JUMP_SPEED)
	end

	reload = math.min(reload + dt, RELOAD_TIME)
	if reload >= RELOAD_TIME and (input.mouse_pressed("left") or input.pressed("f")) then
		shoot()
		reload = 0
	end
	hud.set_reload(reload / RELOAD_TIME)
end

function on_collision_enter(body, other)
	if physics.tag(body) == "projectile" then
		physics.destroy(body)
	end
end
