#include "Input.h"

void Input::OnKeyDown(SDL_Scancode key) {
	if (key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT) m_pressed[key] = true;
}

void Input::OnMouseDown(int button) {
	if (button > 0 && button < kMouseButtonCount) m_mousePressed[button] = true;
}

void Input::SetMousePosition(float x, float y) {
	m_mouseX = x;
	m_mouseY = y;
}

void Input::EndTick() {
	m_pressed.fill(false);
	m_mousePressed.fill(false);
}

bool Input::IsDown(SDL_Scancode key) const {
	if (key <= SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT) return false;
	return SDL_GetKeyboardState(nullptr)[key];
}

bool Input::WasPressed(SDL_Scancode key) const {
	if (key <= SDL_SCANCODE_UNKNOWN || key >= SDL_SCANCODE_COUNT) return false;
	return m_pressed[key];
}

bool Input::IsMouseDown(int button) const {
	if (button <= 0 || button >= kMouseButtonCount) return false;
	return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(button)) != 0;
}

bool Input::WasMousePressed(int button) const {
	if (button <= 0 || button >= kMouseButtonCount) return false;
	return m_mousePressed[button];
}
