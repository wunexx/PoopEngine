#include "Input.h"

void Input::OnKeyDown(SDL_Scancode key) {
	if (key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT) m_pressed[key] = true;
}

void Input::OnMouseDown(int button) {
	if (button > 0 && button < kMouseButtonCount) m_mousePressed[button] = true;
}

void Input::OnMouseUp(int button) {
	if (button > 0 && button < kMouseButtonCount) m_mouseReleased[button] = true;
}

void Input::SetMousePosition(float x, float y) {
	m_mouseX = x;
	m_mouseY = y;
}

void Input::SetScreenMousePosition(float x, float y) {
	m_screenMouseX = x;
	m_screenMouseY = y;
}

void Input::ConsumeMouse(int button) {
	if (button > 0 && button < kMouseButtonCount) m_mouseConsumed[button] = true;
}

void Input::EndTick() {
	m_pressed.fill(false);
	for (int button = 0; button < kMouseButtonCount; button++) {
		if (m_mouseReleased[button]) m_mouseConsumed[button] = false;
	}
	m_mousePressed.fill(false);
	m_mouseReleased.fill(false);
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
	if (button <= 0 || button >= kMouseButtonCount || m_mouseConsumed[button]) return false;
	return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(button)) != 0;
}

bool Input::WasMousePressed(int button) const {
	if (button <= 0 || button >= kMouseButtonCount || m_mouseConsumed[button]) return false;
	return m_mousePressed[button];
}

bool Input::WasMouseReleased(int button) const {
	if (button <= 0 || button >= kMouseButtonCount) return false;
	return m_mouseReleased[button];
}
