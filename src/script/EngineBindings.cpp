#include "Bindings.h"
#include "core/EngineControl.h"

void BindEngine(sol::state& lua, EngineControl& control) {
	sol::table table = lua.create_named_table("engine");

	table.set_function("quit", [&control]() { control.quit = true; });
	table.set_function("set_paused", [&control](bool paused) { control.paused = paused; });
	table.set_function("paused", [&control]() { return control.paused; });
}
