#pragma once

#include <sol/sol.hpp>

#include <filesystem>
#include <string>

class Simulation;
class Physics;
class Input;
struct DebugOptions;

class ScriptEngine {
public:
	bool Init(const std::filesystem::path& gameDir, Simulation& sim, Physics& physics, bool physicsEnabled, Input& input, DebugOptions& debug);
	void Update(float dt);
	void DispatchCollisions(const Physics& physics);
	bool QuitRequested() const { return m_quit; }
	bool Failed() const { return !m_error.empty(); }
	const std::string& Error() const { return m_error; }

private:
	sol::state m_lua;
	sol::protected_function m_onUpdate;
	sol::protected_function m_onCollisionEnter;
	sol::protected_function m_onCollisionExit;
	bool m_running = false;
	bool m_quit = false;
	std::string m_error;

	sol::protected_function FindCallback(const char* name);
	bool Check(const sol::protected_function_result& result, const char* where);
};
