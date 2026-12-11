#include "Bindings.h"

void BindEngine(sol::state& lua, bool& quit) {
	sol::table table = lua.create_named_table("engine");

	table.set_function("quit", [&quit]() { quit = true; });
}
