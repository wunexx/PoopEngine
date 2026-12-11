#pragma once

#include "DebugLine.h"
#include "RendererConfig.h"

#include <SDL3/SDL.h>
#include <iostream>
#include <cstdint>
#include <vector>

class Renderer {
public:
	bool Init(const RendererConfig& config);
	~Renderer();

	void UploadPixels(const std::vector<uint32_t>& pixels);
	void BeginFrame();
	void DrawLines(const std::vector<DebugLine>& lines);
	void EndFrame();

	int GetGridWidth() const { return m_gridWidth; }
	int GetGridHeight() const { return m_gridHeight; }
	SDL_FPoint WindowToGrid(float x, float y) const;
	SDL_Window* GetWindow() const { return m_window; }
	SDL_Renderer* GetSdlRenderer() const { return m_renderer; }

private:
	SDL_Window* m_window = nullptr;
	SDL_Renderer* m_renderer = nullptr;
	SDL_Texture* m_texture = nullptr;

	int m_gridWidth = 0;
	int m_gridHeight = 0;

	bool CreateTexture();
};
