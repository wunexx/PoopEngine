#include "Bindings.h"
#include "world/Material.h"

#include <stdexcept>
#include <string>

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
