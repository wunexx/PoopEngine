#include "Bindings.h"
#include "world/Simulation.h"

#include <optional>
#include <string>

void BindWorld(sol::state& lua, Simulation& sim) {
	sol::table world = lua.create_named_table("world");

	world.set_function("width", [&sim]() { return sim.GetWidth(); });
	world.set_function("height", [&sim]() { return sim.GetHeight(); });

	world.set_function("get", [&sim](int x, int y) -> std::optional<std::string> {
		int id = sim.GetMaterial(x, y);
		if (id < 0) return std::nullopt;
		return g_materials[id].name;
	});

	world.set_function("set", [&sim](int x, int y, const sol::object& material) {
		return sim.SetMaterial(x, y, ResolveMaterial(material));
	});

	world.set_function("fill_rect", [&sim](int x0, int y0, int x1, int y1, const sol::object& material) {
		sim.FillRect(x0, y0, x1, y1, ResolveMaterial(material));
	});

	world.set_function("fill_circle", [&sim](int cx, int cy, int radius, const sol::object& material) {
		sim.FillCircle(cx, cy, radius, ResolveMaterial(material));
	});
}
