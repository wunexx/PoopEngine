#pragma once

#include <sol/sol.hpp>

#include <cstdint>
#include <filesystem>
#include <unordered_map>

class Simulation;
struct EngineControl;
class Ui;
class UiPainter;
class Physics;
class Input;
struct DebugOptions;

struct Rgba {
	uint8_t r = 0;
	uint8_t g = 0;
	uint8_t b = 0;
	uint8_t a = 255;
};

int ResolveMaterial(const sol::object& value);
Rgba ReadColor(const sol::object& value);

void BindMaterials(sol::state& lua);
void BindWorld(sol::state& lua, Simulation& sim);
void BindPhysics(sol::state& lua, Physics& physics, Simulation& sim, bool enabled, const EngineControl& control);
void BindInput(sol::state& lua, Input& input);
void BindDebugDraw(sol::state& lua, DebugOptions& debug);
void BindEngine(sol::state& lua, EngineControl& control);
void BindUi(sol::state& lua, Ui& ui, UiPainter& painter, std::unordered_map<uint32_t, sol::protected_function>& clickHandlers);
