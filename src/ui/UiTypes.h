#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

struct UiColor {
	uint8_t r = 255;
	uint8_t g = 255;
	uint8_t b = 255;
	uint8_t a = 255;
};

struct UiSize {
	float w = 0.0f;
	float h = 0.0f;
};

struct UiRect {
	float x = 0.0f;
	float y = 0.0f;
	float w = 0.0f;
	float h = 0.0f;

	bool Contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }

	UiRect Intersect(const UiRect& other) const {
		float left = std::max(x, other.x);
		float top = std::max(y, other.y);
		float right = std::min(x + w, other.x + other.w);
		float bottom = std::min(y + h, other.y + other.h);
		return { left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top) };
	}
};

struct UiFont {
	std::string path;
	float size = 16.0f;
};

enum class UiKind {
	Panel,
	Text,
	Button,
	ProgressBar,
	Image,
};

struct UiElement {
	uint32_t id = 0;
	UiKind kind = UiKind::Panel;
	uint32_t parent = 0;
	std::vector<uint32_t> children;

	float x = 0.0f;
	float y = 0.0f;
	float width = 0.0f;
	float height = 0.0f;
	float anchorX = 0.0f;
	float anchorY = 0.0f;
	bool visible = true;
	bool enabled = true;
	bool clip = false;

	UiColor color;
	UiColor hoverColor;
	UiColor pressColor;
	UiColor backColor;
	UiColor borderColor;
	float border = 0.0f;
	float padding = 0.0f;

	std::string text;
	UiFont font;
	UiColor textColor;
	float textAlign = 0.0f;

	float value = 0.0f;
	std::string image;
	float scale = 1.0f;

	UiRect rect;
	UiRect visibleArea;
	bool shown = false;
	bool hovered = false;
	bool held = false;
};
