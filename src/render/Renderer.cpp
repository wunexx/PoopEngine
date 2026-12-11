#include "Renderer.h"

bool Renderer::Init(const RendererConfig& rendererConfig) {

	m_gridWidth = rendererConfig.width / rendererConfig.cellSize;
	m_gridHeight = rendererConfig.height / rendererConfig.cellSize;

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		std::cout << "SDL_Init failed!" << SDL_GetError() << std::endl;
		return false;
	}

	m_window = SDL_CreateWindow(rendererConfig.name, rendererConfig.width, rendererConfig.height, 0);

	if (!m_window) {
		std::cout << "SDL_CreateWindow failed!" << SDL_GetError() << std::endl;
		return false;
	}

	m_renderer = SDL_CreateRenderer(m_window, nullptr);

	if (!m_renderer) {
		std::cout << "SDL_CreateRenderer failed!" << SDL_GetError() << std::endl;
		return false;
	}

	if (!SDL_SetRenderVSync(m_renderer, 1)) {
		std::cout << "VSync unavailable: " << SDL_GetError() << std::endl;
	}

	if (!CreateTexture()) {
		std::cout << "CreateTexture failed!" << std::endl;
		return false;
	}

	return true;
}

bool Renderer::CreateTexture() {
	m_texture = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, m_gridWidth, m_gridHeight);

	if (!m_texture) {
		std::cout << "SDL_CreateTexture failed: " << SDL_GetError() << std::endl;
		return false;
	}

	SDL_SetTextureScaleMode(m_texture, SDL_SCALEMODE_NEAREST);

	return true;
}

void Renderer::UploadPixels(const std::vector<uint32_t>& pixels) {
	if (pixels.size() != (size_t)m_gridWidth * m_gridHeight) return;
	SDL_UpdateTexture(m_texture, nullptr, pixels.data(), m_gridWidth * (int)sizeof(uint32_t));
}

void Renderer::BeginFrame() {
	SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 255);
	SDL_RenderClear(m_renderer);
	SDL_RenderTexture(m_renderer, m_texture, nullptr, nullptr);
}

void Renderer::DrawLines(const std::vector<DebugLine>& lines) {
	int outW = 0;
	int outH = 0;
	SDL_GetCurrentRenderOutputSize(m_renderer, &outW, &outH);
	float scaleX = (float)outW / (float)m_gridWidth;
	float scaleY = (float)outH / (float)m_gridHeight;

	for (const DebugLine& line : lines) {
		SDL_SetRenderDrawColor(m_renderer, (line.rgb >> 16) & 0xFF, (line.rgb >> 8) & 0xFF, line.rgb & 0xFF, 255);
		SDL_RenderLine(m_renderer, line.x1 * scaleX, line.y1 * scaleY, line.x2 * scaleX, line.y2 * scaleY);
	}
}

void Renderer::EndFrame() {
	SDL_RenderPresent(m_renderer);
}

Renderer::~Renderer() {
	SDL_DestroyTexture(m_texture);
	SDL_DestroyRenderer(m_renderer);
	SDL_DestroyWindow(m_window);
	SDL_Quit();
}

SDL_FPoint Renderer::WindowToGrid(float x, float y) const {
	int windowWidth = 0;
	int windowHeight = 0;
	if (!SDL_GetWindowSize(m_window, &windowWidth, &windowHeight) || windowWidth <= 0 || windowHeight <= 0) return { x, y };
	return { x * m_gridWidth / windowWidth, y * m_gridHeight / windowHeight };
}
