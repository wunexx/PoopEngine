#include "Engine.h"

#include <iterator>
#include <vector>

Engine::Engine(const RendererConfig& rendererConfig, float tickRate) {
	bool res = m_renderer.Init(rendererConfig);

	if (!res) {
		m_running = false;
		return;
	}

	m_simulation.Init(m_renderer.GetGridWidth(), m_renderer.GetGridHeight());
	m_physics.Init();

	const uint16_t STONE = 3;
	const uint16_t WOOD = 5;
	const uint16_t LEAD = 6;
	float w = (float)m_simulation.GetWidth();
	float h = (float)m_simulation.GetHeight();

	m_physics.CreateBoxBody(w * 0.16f, h * 0.55f, 0.0f, 10, 10, WOOD);
	m_physics.CreateBoxBody(w * 0.16f, h * 0.45f, 0.1f, 10, 10, WOOD);
	m_physics.CreateBoxBody(w * 0.05f, h * 0.6f, 0.2f, 20, 8, STONE);
	m_physics.CreateBoxBody(w * 0.28f, h * 0.6f, -0.2f, 26, 6, WOOD);
	m_physics.CreateBoxBody(w * 0.34f, h * 0.45f, 0.3f, 8, 8, LEAD);

	m_physics.CreateBoxBody(w * 0.5f, h * 0.08f, 0.05f, 44, 5, WOOD);

	m_physics.CreateBoxBody(w * 0.42f, h * 0.25f, 0.7f, 18, 8, WOOD);
	m_physics.CreateBoxBody(w * 0.46f, h * 0.28f, 0.7f, 12, 12, STONE);

	m_physics.CreateBoxBody(w * 0.86f, h * 0.7f, 0.0f, 36, 5, WOOD);
	m_physics.CreateBoxBody(w * 0.7f, h * 0.45f, 0.7f, 12, 12, STONE);

	const int vaseHalfWidths[] = { 4, 2, 2, 2, 3, 4, 5, 6, 6, 6, 6, 6, 5, 5, 4, 4, 3, 4, 4 };
	const int vaseWidth = 13;
	const int vaseHeight = (int)std::size(vaseHalfWidths);

	auto makeVase = [&](uint16_t material) {
		std::vector<uint16_t> pixels((size_t)vaseWidth * vaseHeight, 0);
		for (int y = 0; y < vaseHeight; y++) {
			for (int x = vaseWidth / 2 - vaseHalfWidths[y]; x <= vaseWidth / 2 + vaseHalfWidths[y]; x++) {
				pixels[(size_t)y * vaseWidth + x] = material;
			}
		}
		return pixels;
	};

	m_physics.CreateBody(w * 0.11f, h * 0.62f, 0.3f, vaseWidth, vaseHeight, makeVase(STONE));
	m_controlledBody = m_physics.CreateBody(w * 0.76f, h * 0.55f, 0.4f, vaseWidth, vaseHeight, makeVase(WOOD));

	if (tickRate <= 0.0f) {
		std::cout << "tickRate must be > 0, defaulting to 60" << std::endl;
		tickRate = 60.0f;
	}

	m_tickRate = tickRate;
	m_fixedDT = 1.0f / tickRate;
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

		while (accumulator >= m_fixedDT) {
			Update(m_fixedDT);
			accumulator -= m_fixedDT;
		}

		Render();
	}
}

void Engine::ControlBody() {
	const bool* keys = SDL_GetKeyboardState(nullptr);
	float mass = m_physics.GetMass(m_controlledBody);

	float ax = 0.0f;
	float ay = 0.0f;
	if (keys[SDL_SCANCODE_LEFT]) ax -= kPushAcceleration;
	if (keys[SDL_SCANCODE_RIGHT]) ax += kPushAcceleration;
	if (keys[SDL_SCANCODE_UP]) ay -= kPushAcceleration;
	if (keys[SDL_SCANCODE_DOWN]) ay += kPushAcceleration;

	m_physics.ApplyForce(m_controlledBody, mass * ax, mass * ay);

	if (m_jumpRequested) {
		m_physics.ApplyImpulse(m_controlledBody, 0.0f, -mass * kJumpSpeed);
		m_jumpRequested = false;
	}
}

void Engine::Update(float dt) {
	ControlBody();
	m_physics.Update(dt, m_simulation);
	m_simulation.Update(dt);
}

void Engine::Render() {
	m_renderer.UploadPixels(m_simulation.GetColorGrid());
	m_renderer.BeginFrame();

	if (m_showColliders) {
		m_physics.CollectColliderLines(m_debugLines);
		m_renderer.DrawLines(m_debugLines);
	}

	m_renderer.EndFrame();
}

void Engine::ProcessInput() {
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		if (event.type == SDL_EVENT_QUIT)
			m_running = false;

		if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_C)
			m_showColliders = !m_showColliders;

		if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_SPACE)
			m_jumpRequested = true;
	}
}
