#pragma once 

#include "DebugOptions.h"
#include "EngineControl.h"
#include "Input.h"
#include "render/Renderer.h"
#include "render/UiPainter.h"
#include "script/ScriptEngine.h"
#include "ui/Ui.h"
#include "world/Physics.h"
#include "world/Simulation.h"

#include <string>
#include <SDL3/SDL.h>

class Engine {
public:
	explicit Engine(const std::string& game);
	void Run();
	bool Failed() const { return m_failed; }

private:
	float m_tickRate = 60.0f;
	float m_fixedDT = 1.0f / 60.0f;

	static constexpr float kMaxFrameTime = 0.25f;
	static constexpr float kUnthrottledFrameTime = 1.0f / 60.0f;

	Renderer m_renderer;
	UiPainter m_uiPainter;
	Ui m_ui;
	Simulation m_simulation;
	Physics m_physics;
	Input m_input;
	DebugOptions m_debug;
	EngineControl m_control;
	ScriptEngine m_scripts;

	bool m_running = true;
	bool m_failed = false;
	std::string m_title;
	bool m_physicsEnabled = true;
	bool m_realtime = true;
	std::vector<DebugLine> m_debugLines;

	void Fail(const std::string& message);
	void Update(float dt);
	void ProcessInput();
	void Render();
	void RenderDebug();
};
