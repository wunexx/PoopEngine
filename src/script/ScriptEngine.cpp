#include "ScriptEngine.h"
#include "Bindings.h"
#include "ui/Ui.h"
#include "world/Physics.h"

bool ScriptEngine::Init(const std::filesystem::path& gameDir, const ScriptHost& host) {
	m_lua.open_libraries(sol::lib::base, sol::lib::package, sol::lib::coroutine, sol::lib::string, sol::lib::math, sol::lib::table, sol::lib::utf8);
	m_lua["package"]["path"] = (gameDir / "?.lua").string();

	BindMaterials(m_lua);
	BindWorld(m_lua, host.sim);
	BindPhysics(m_lua, host.physics, host.sim, host.physicsEnabled, host.control);
	BindInput(m_lua, host.input);
	BindDebugDraw(m_lua, host.debug);
	BindEngine(m_lua, host.control);
	BindUi(m_lua, host.ui, host.painter, m_clickHandlers);

	std::filesystem::path mainScript = gameDir / "main.lua";
	if (!std::filesystem::exists(mainScript)) {
		m_error = "[lua] missing " + mainScript.string();
		return false;
	}

	if (!Check(m_lua.safe_script_file(mainScript.string(), sol::script_pass_on_error), "main.lua")) return false;

	sol::object onStart = m_lua["on_start"];
	if (onStart.is<sol::protected_function>()) {
		if (!Check(onStart.as<sol::protected_function>()(), "on_start")) return false;
	}

	m_onUpdate = FindCallback("on_update");
	m_onCollisionEnter = FindCallback("on_collision_enter");
	m_onCollisionExit = FindCallback("on_collision_exit");

	m_running = true;
	return true;
}

void ScriptEngine::Update(float dt) {
	if (!m_running || !m_onUpdate.valid()) return;
	if (!Check(m_onUpdate(dt), "on_update")) m_running = false;
}

void ScriptEngine::DispatchClicks(Ui& ui) {
	for (uint32_t id : ui.TakeClicks()) {
		if (!m_running) return;
		if (!ui.Find(id)) continue;

		auto handler = m_clickHandlers.find(id);
		if (handler == m_clickHandlers.end()) continue;

		sol::protected_function callback = handler->second;
		if (!Check(callback((int)id), "on_click")) m_running = false;
	}
}

void ScriptEngine::DispatchCollisions(const Physics& physics) {
	for (const CollisionEvent& event : physics.GetCollisionEvents()) {
		if (!m_running) return;
		if (!physics.BodyExists(event.body)) continue;

		sol::protected_function& callback = event.began ? m_onCollisionEnter : m_onCollisionExit;
		if (!callback.valid()) continue;

		const char* name = event.began ? "on_collision_enter" : "on_collision_exit";
		if (!Check(callback((int)event.body, (int)event.other), name)) m_running = false;
	}
}

sol::protected_function ScriptEngine::FindCallback(const char* name) {
	sol::object callback = m_lua[name];
	if (callback.is<sol::protected_function>()) return callback.as<sol::protected_function>();
	return sol::protected_function();
}

bool ScriptEngine::Check(const sol::protected_function_result& result, const char* where) {
	if (result.valid()) return true;
	sol::error err = result;
	m_error = std::string("[lua] error in ") + where + ": " + err.what();
	return false;
}
