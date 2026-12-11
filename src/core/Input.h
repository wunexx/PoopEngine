#pragma once

#include <SDL3/SDL.h>

#include <array>

class Input {
public:
	static constexpr int kMouseButtonCount = 6;

	void OnKeyDown(SDL_Scancode key);
	void OnMouseDown(int button);
	void SetMousePosition(float x, float y);
	void EndTick();

	bool IsDown(SDL_Scancode key) const;
	bool WasPressed(SDL_Scancode key) const;

	bool IsMouseDown(int button) const;
	bool WasMousePressed(int button) const;
	float GetMouseX() const { return m_mouseX; }
	float GetMouseY() const { return m_mouseY; }

private:
	std::array<bool, SDL_SCANCODE_COUNT> m_pressed{};
	std::array<bool, kMouseButtonCount> m_mousePressed{};
	float m_mouseX = 0.0f;
	float m_mouseY = 0.0f;
};
