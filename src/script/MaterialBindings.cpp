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

uint8_t ColorChannel(const sol::table& color, int index, int fallback) {
	sol::object value = color[index];
	if (value.get_type() == sol::type::lua_nil) return (uint8_t)fallback;
	if (value.get_type() != sol::type::number) throw std::runtime_error("color channels must be numbers from 0 to 255");

	double channel = value.as<double>();
	if (channel != std::floor(channel) || channel < 0.0 || channel > 255.0) throw std::runtime_error("color channels must be whole numbers from 0 to 255");
	return (uint8_t)channel;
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
		sol::table channels = color.as<sol::table>();
		material.color = MakeColor(ColorChannel(channels, 1, 0), ColorChannel(channels, 2, 0), ColorChannel(channels, 3, 0), ColorChannel(channels, 4, 255));

		material.density = NonNegative(def, "density");
		material.drag = NonNegative(def, "drag");
		material.viscosity = NonNegative(def, "viscosity");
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
