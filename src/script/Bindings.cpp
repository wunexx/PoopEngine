#include "Bindings.h"
#include "world/Material.h"

#include <cmath>
#include <stdexcept>
#include <string>

static uint8_t ColorChannel(const sol::table& color, int index, int fallback) {
	sol::object value = color[index];
	if (value.get_type() == sol::type::lua_nil) return (uint8_t)fallback;
	if (value.get_type() != sol::type::number) throw std::runtime_error("color channels must be numbers from 0 to 255");

	double channel = value.as<double>();
	if (channel != std::floor(channel) || channel < 0.0 || channel > 255.0) throw std::runtime_error("color channels must be whole numbers from 0 to 255");
	return (uint8_t)channel;
}

Rgba ReadColor(const sol::object& value) {
	if (value.get_type() != sol::type::table) throw std::runtime_error("color must be a table { r, g, b, a }");
	sol::table channels = value.as<sol::table>();
	return { ColorChannel(channels, 1, 0), ColorChannel(channels, 2, 0), ColorChannel(channels, 3, 0), ColorChannel(channels, 4, 255) };
}

int ResolveMaterial(const sol::object& value) {
	if (value.get_type() == sol::type::string) {
		std::string name = value.as<std::string>();
		int id = g_materials.Find(name);
		if (id < 0) throw std::runtime_error("unknown material '" + name + "'");
		return id;
	}

	if (value.get_type() == sol::type::number) {
		int id = value.as<int>();
		if (id < 0 || (size_t)id >= g_materials.Size()) throw std::runtime_error("unknown material id " + std::to_string(id));
		return id;
	}

	throw std::runtime_error("material must be a name or an id");
}
