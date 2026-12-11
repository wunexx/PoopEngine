#include "Engine.h"
#include "script/ConfigLoader.h"

#include <filesystem>
#include <iostream>

Engine::Engine(const std::string& game) {
	const char* basePath = SDL_GetBasePath();
	std::filesystem::path gameDir = std::filesystem::path(basePath ? basePath : "") / "scripts";

	GameConfig config;
	config.title = game;
	m_title = game;

	std::string error;
	if (!LoadGameConfig(gameDir, config, error)) {
		Fail(error);
		return;
	}
	m_title = config.title;

	RendererConfig rendererConfig = { config.width, config.height, config.scale, config.title.c_str() };
	if (!m_renderer.Init(rendererConfig)) {
		Fail(std::string("Could not open the window: ") + SDL_GetError());
		return;
	}

	if (!m_uiPainter.Init(m_renderer.GetSdlRenderer(), m_renderer.GetWindow(), gameDir, error)) {
		Fail(error);
		return;
	}

	m_tickRate = config.tickRate;
	m_fixedDT = 1.0f / config.tickRate;
	m_physicsEnabled = config.physics;
	m_realtime = config.realtime;

	m_simulation.Init(m_renderer.GetGridWidth(), m_renderer.GetGridHeight());
	if (m_physicsEnabled) m_physics.Init(config.gravity, config.edgeFriction);

	ScriptHost host = { m_simulation, m_physics, m_physicsEnabled, m_input, m_debug, m_ui, m_uiPainter, m_control };
	if (!m_scripts.Init(gameDir, host)) Fail(m_scripts.Error());
}

void Engine::Fail(const std::string& message) {
	std::cout << message << std::endl;
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, m_title.c_str(), message.c_str(), m_renderer.GetWindow());
	m_running = false;
	m_failed = true;
}

void Engine::Run() {
	const double freq = (double)SDL_GetPerformanceFrequency();
	Uint64 previous = SDL_GetPerformanceCounter();
	float accumulator = 0.0f;

	while (m_running) {
		Uint64 now = SDL_GetPerformanceCounter();
		float frameTime = (float)((now - previous) / freq);
		previous = now;

		if (frameTime > kMaxFrameTime) frameTime = kMaxFrameTime;
		accumulator += frameTime;

		ProcessInput();

		if (m_realtime) {
			while (m_running && accumulator >= m_fixedDT) {
				Update(m_fixedDT);
				accumulator -= m_fixedDT;
			}
		} else {
			do {
				Update(m_fixedDT);
			} while (m_running && (float)((SDL_GetPerformanceCounter() - now) / freq) < kUnthrottledFrameTime);
		}

		Render();
	}
}

void Engine::Update(float dt) {
	UiSize screen = m_uiPainter.ScreenSize();
	m_ui.Layout(m_uiPainter, screen.w, screen.h);
	m_ui.Update(m_input);
	m_scripts.DispatchClicks(m_ui);
	m_scripts.Update(dt);
	m_input.EndTick();
	if (!m_control.paused) {
		if (m_physicsEnabled) {
			m_physics.Update(dt, m_simulation);
			m_scripts.DispatchCollisions(m_physics);
		}
		m_simulation.Update(dt);
	}
	if (m_scripts.Failed()) Fail(m_scripts.Error());
	else if (m_control.quit) m_running = false;
}

void Engine::Render() {
	m_renderer.UploadPixels(m_simulation.GetColorGrid());
	m_renderer.BeginFrame();

	RenderDebug();
	UiSize screen = m_uiPainter.ScreenSize();
	m_ui.Draw(m_uiPainter, screen.w, screen.h);

	m_renderer.EndFrame();
}

void Engine::RenderDebug() {
	if (m_physicsEnabled && m_debug.showColliders) {
		m_physics.CollectColliderLines(m_debugLines);
		m_renderer.DrawLines(m_debugLines);
	}
}

void Engine::ProcessInput() {
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		if (event.type == SDL_EVENT_QUIT)
			m_running = false;

		if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
			m_input.OnKeyDown(event.key.scancode);

		if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
			m_input.OnMouseDown(event.button.button);

		if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
			m_input.OnMouseUp(event.button.button);
	}

	float mouseX = 0.0f;
	float mouseY = 0.0f;
	SDL_GetMouseState(&mouseX, &mouseY);
	m_input.SetScreenMousePosition(mouseX, mouseY);
	SDL_FPoint mouse = m_renderer.WindowToGrid(mouseX, mouseY);
	m_input.SetMousePosition(mouse.x, mouse.y);
}
