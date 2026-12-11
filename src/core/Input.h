#pragma once

#include <SDL3/SDL.h>

#include <array>

class Input {
public:
	static constexpr int kMouseButtonCount = 6;

	void OnKeyDown(SDL_Scancode key);
	void OnMouseDown(int button);
	void OnMouseUp(int button);
	void SetMousePosition(float x, float y);
	void SetScreenMousePosition(float x, float y);
	void ConsumeMouse(int button);
	void EndTick();

	bool IsDown(SDL_Scancode key) const;
	bool WasPressed(SDL_Scancode key) const;

	bool IsMouseDown(int button) const;
	bool WasMousePressed(int button) const;
	bool WasMouseReleased(int button) const;
	float GetMouseX() const { return m_mouseX; }
	float GetMouseY() const { return m_mouseY; }
	float GetScreenMouseX() const { return m_screenMouseX; }
	float GetScreenMouseY() const { return m_screenMouseY; }

private:
	std::array<bool, SDL_SCANCODE_COUNT> m_pressed{};
	std::array<bool, kMouseButtonCount> m_mousePressed{};
	std::array<bool, kMouseButtonCount> m_mouseReleased{};
	std::array<bool, kMouseButtonCount> m_mouseConsumed{};
	float m_mouseX = 0.0f;
	float m_mouseY = 0.0f;
	float m_screenMouseX = 0.0f;
	float m_screenMouseY = 0.0f;
};
