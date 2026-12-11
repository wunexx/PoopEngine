#pragma once

#include <sol/sol.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

class Simulation;
class Physics;
class Input;
struct EngineControl;
class Ui;
class UiPainter;
struct DebugOptions;

struct ScriptHost {
	Simulation& sim;
	Physics& physics;
	bool physicsEnabled;
	Input& input;
	DebugOptions& debug;
	Ui& ui;
	UiPainter& painter;
	EngineControl& control;
};

class ScriptEngine {
public:
	bool Init(const std::filesystem::path& gameDir, const ScriptHost& host);
	void Update(float dt);
	void DispatchClicks(Ui& ui);
	void DispatchCollisions(const Physics& physics);
	bool Failed() const { return !m_error.empty(); }
	const std::string& Error() const { return m_error; }

private:
	sol::state m_lua;
	sol::protected_function m_onUpdate;
	sol::protected_function m_onCollisionEnter;
	sol::protected_function m_onCollisionExit;
	std::unordered_map<uint32_t, sol::protected_function> m_clickHandlers;
	bool m_running = false;
	std::string m_error;

	sol::protected_function FindCallback(const char* name);
	bool Check(const sol::protected_function_result& result, const char* where);
};
