#pragma once 

#include "render/Renderer.h"
#include "world/Physics.h"
#include "world/Simulation.h"

#include <iostream>
#include <SDL3/SDL.h>

class Engine {
public:
	Engine(const RendererConfig& rendererConfig, float tickRate);
	void Run();

private:
	float m_tickRate = 60.0f;
	float m_fixedDT = 1.0f / 60.0f;

	static constexpr float kMaxFrameTime = 0.25f;
	static constexpr float kPushAcceleration = 400.0f;
	static constexpr float kJumpSpeed = 250.0f;

	Renderer m_renderer;
	Simulation m_simulation;
	Physics m_physics;

	bool m_running = true;
	bool m_showColliders = false;
	bool m_jumpRequested = false;
	uint16_t m_controlledBody = 0;
	std::vector<DebugLine> m_debugLines;

	void Update(float dt);
	void ControlBody();
	void ProcessInput();
	void Render();
};
