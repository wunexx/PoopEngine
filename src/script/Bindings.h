#pragma once

#include <sol/sol.hpp>

class Simulation;
class Physics;
class Input;
struct DebugOptions;

int ResolveMaterial(const sol::object& value);

void BindMaterials(sol::state& lua);
void BindWorld(sol::state& lua, Simulation& sim);
void BindPhysics(sol::state& lua, Physics& physics, Simulation& sim, bool enabled);
void BindInput(sol::state& lua, Input& input);
void BindDebugDraw(sol::state& lua, DebugOptions& debug);
void BindEngine(sol::state& lua, bool& quit);
