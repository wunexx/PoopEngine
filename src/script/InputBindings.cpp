#include "Bindings.h"
#include "core/Input.h"

#include <stdexcept>
#include <string>
#include <tuple>

namespace {

int MouseButtonFromName(const std::string& name) {
	if (name == "left") return SDL_BUTTON_LEFT;
	if (name == "middle") return SDL_BUTTON_MIDDLE;
	if (name == "right") return SDL_BUTTON_RIGHT;
	throw std::runtime_error("unknown mouse button '" + name + "' (left, middle, right)");
}

SDL_Scancode KeyFromName(const std::string& name) {
	SDL_Scancode key = SDL_GetScancodeFromName(name.c_str());
	if (key == SDL_SCANCODE_UNKNOWN) throw std::runtime_error("unknown key '" + name + "'");
	return key;
}

}

void BindInput(sol::state& lua, Input& input) {
	sol::table table = lua.create_named_table("input");

	table.set_function("down", [&input](const std::string& key) { return input.IsDown(KeyFromName(key)); });
	table.set_function("pressed", [&input](const std::string& key) { return input.WasPressed(KeyFromName(key)); });

	table.set_function("mouse_position", [&input]() { return std::make_tuple(input.GetMouseX(), input.GetMouseY()); });
	table.set_function("mouse_down", [&input](const std::string& button) { return input.IsMouseDown(MouseButtonFromName(button)); });
	table.set_function("mouse_pressed", [&input](const std::string& button) { return input.WasMousePressed(MouseButtonFromName(button)); });
}
