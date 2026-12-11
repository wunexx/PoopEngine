#include "Bindings.h"
#include "world/Material.h"

#include <cmath>
#include <stdexcept>
#include <string>

namespace {

MaterialState ParseState(const std::string& state) {
	if (state == "powder") return MaterialState::Powder;
	if (state == "liquid") return MaterialState::Liquid;
	if (state == "solid") return MaterialState::Solid;
	if (state == "gas") return MaterialState::Gas;
	throw std::runtime_error("unknown material state '" + state + "' (powder, liquid, solid, gas)");
}

float NonNegative(const sol::table& def, const char* key) {
	sol::object value = def[key];
	if (value.get_type() == sol::type::lua_nil) return 0.0f;
	if (value.get_type() != sol::type::number) throw std::runtime_error(std::string(key) + " must be a number");

	double number = value.as<double>();
	if (!(number >= 0.0) || !std::isfinite(number)) throw std::runtime_error(std::string(key) + " must be a finite number of at least 0");
	return (float)number;
}

}

void BindMaterials(sol::state& lua) {
	sol::table table = lua.create_named_table("materials");

	table.set_function("define", [](const sol::table& def) {
		Material material;

		sol::object name = def["name"];
		if (name.get_type() != sol::type::string || name.as<std::string>().empty()) throw std::runtime_error("material needs a name");
		material.name = name.as<std::string>();

		sol::object state = def["state"];
		if (state.get_type() != sol::type::string) throw std::runtime_error("material '" + material.name + "' needs a state");
		material.state = ParseState(state.as<std::string>());

		sol::object color = def["color"];
		if (color.get_type() != sol::type::table) throw std::runtime_error("material '" + material.name + "' needs a color");
		Rgba rgba = ReadColor(color);
		material.color = MakeColor(rgba.r, rgba.g, rgba.b, rgba.a);

		material.density = NonNegative(def, "density");
		material.drag = NonNegative(def, "drag");
		material.viscosity = NonNegative(def, "viscosity");

		sol::object fallSpeed = def["fall_speed"];
		if (fallSpeed.get_type() != sol::type::lua_nil) {
			material.fallSpeed = NonNegative(def, "fall_speed");
			if (material.fallSpeed <= 0.0f) throw std::runtime_error("material '" + material.name + "' fall_speed must be above 0");
			if (material.state == MaterialState::Solid) throw std::runtime_error("material '" + material.name + "' is solid and can not have a fall_speed");
		}
		material.friction = NonNegative(def, "friction");
		if (material.state == MaterialState::Solid && material.density <= 0.0f) throw std::runtime_error("solid material '" + material.name + "' needs a density above 0");

		int id = g_materials.Register(material);
		if (id < 0) throw std::runtime_error("material '" + material.name + "' already exists");
		return id;
	});

	table.set_function("id", [](const sol::object& material) {
		return ResolveMaterial(material);
	});
}
