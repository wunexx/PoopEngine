#include "Bindings.h"
#include "core/DebugOptions.h"

void BindDebugDraw(sol::state& lua, DebugOptions& debug) {
	sol::table table = lua.create_named_table("debug_draw");

	table.set_function("set_colliders", [&debug](bool enabled) { debug.showColliders = enabled; });
	table.set_function("colliders", [&debug]() { return debug.showColliders; });
}
