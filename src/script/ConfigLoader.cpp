#include "ConfigLoader.h"

#include <sol/sol.hpp>

#include <cmath>
#include <set>
#include <stdexcept>
#include <string>

namespace {

const std::set<std::string> kKeys = { "title", "width", "height", "scale", "tick_rate", "realtime", "physics", "gravity", "edge_friction" };

int ReadPositiveInt(const sol::table& table, const char* key, int fallback) {
	sol::object value = table[key];
	if (value.get_type() == sol::type::lua_nil) return fallback;
	if (value.get_type() != sol::type::number) throw std::runtime_error(std::string(key) + " must be a number");
	double number = value.as<double>();
	if (number != std::floor(number) || number < 1 || number > 16384) throw std::runtime_error(std::string(key) + " must be a whole number from 1 to 16384");
	return (int)number;
}

float ReadNumber(const sol::table& table, const char* key, float fallback, double min, double max) {
	sol::object value = table[key];
	if (value.get_type() == sol::type::lua_nil) return fallback;
	if (value.get_type() != sol::type::number) throw std::runtime_error(std::string(key) + " must be a number");
	double number = value.as<double>();
	if (!(number >= min && number <= max)) throw std::runtime_error(std::string(key) + " must be from " + std::to_string((int)min) + " to " + std::to_string((int)max));
	return (float)number;
}

bool ReadBool(const sol::table& table, const char* key, bool fallback) {
	sol::object value = table[key];
	if (value.get_type() == sol::type::lua_nil) return fallback;
	if (value.get_type() != sol::type::boolean) throw std::runtime_error(std::string(key) + " must be true or false");
	return value.as<bool>();
}

void ReadConfig(const sol::table& table, GameConfig& config) {
	for (const auto& entry : table) {
		if (entry.first.get_type() != sol::type::string || !kKeys.count(entry.first.as<std::string>())) {
			std::string name = entry.first.get_type() == sol::type::string ? entry.first.as<std::string>() : "non-string key";
			throw std::runtime_error("unknown setting '" + name + "'");
		}
	}

	sol::object title = table["title"];
	if (title.get_type() == sol::type::string) config.title = title.as<std::string>();
	else if (title.get_type() != sol::type::lua_nil) throw std::runtime_error("title must be a string");

	config.width = ReadPositiveInt(table, "width", config.width);
	config.height = ReadPositiveInt(table, "height", config.height);
	config.scale = ReadPositiveInt(table, "scale", config.scale);
	if (config.scale > config.width || config.scale > config.height) throw std::runtime_error("scale must not be larger than width or height");

	sol::object tickRate = table["tick_rate"];
	if (tickRate.get_type() == sol::type::number) {
		double rate = tickRate.as<double>();
		if (!(rate > 0.0 && rate <= 10000.0)) throw std::runtime_error("tick_rate must be above 0 and at most 10000");
		config.tickRate = (float)rate;
	} else if (tickRate.get_type() != sol::type::lua_nil) {
		throw std::runtime_error("tick_rate must be a number");
	}

	config.gravity = ReadNumber(table, "gravity", config.gravity, -100000.0, 100000.0);
	config.edgeFriction = ReadNumber(table, "edge_friction", config.edgeFriction, 0.0, 100.0);

	config.physics = ReadBool(table, "physics", config.physics);
	config.realtime = ReadBool(table, "realtime", config.realtime);
}

}

bool LoadGameConfig(const std::filesystem::path& gameDir, GameConfig& config, std::string& error) {
	std::filesystem::path path = gameDir / "conf.lua";
	if (!std::filesystem::exists(path)) return true;

	sol::state lua;
	lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table);

	sol::protected_function_result result = lua.safe_script_file(path.string(), sol::script_pass_on_error);
	if (!result.valid()) {
		sol::error err = result;
		error = std::string("[conf] error in conf.lua: ") + err.what();
		return false;
	}

	if (result.return_count() < 1 || result.get_type() != sol::type::table) {
		error = "[conf] conf.lua must return a table";
		return false;
	}

	try {
		ReadConfig(result.get<sol::table>(), config);
	} catch (const std::exception& e) {
		error = std::string("[conf] ") + e.what();
		return false;
	}

	return true;
}
