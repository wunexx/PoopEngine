#pragma once

#include "UiTypes.h"

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

class Input;
class UiPainter;

class Ui {
public:
	Ui();

	uint32_t Create(UiKind kind);
	UiElement* Find(uint32_t id);
	UiElement& Style(UiKind kind) { return m_styles[(size_t)kind]; }
	bool CanParent(uint32_t id, uint32_t parent) const;
	void SetParent(uint32_t id, uint32_t parent);
	void Destroy(uint32_t id);
	void Clear();

	void Layout(UiPainter& painter, float screenWidth, float screenHeight);
	void Update(Input& input);
	void Draw(UiPainter& painter, float screenWidth, float screenHeight);

	std::vector<uint32_t> TakeClicks();
	bool IsMouseOver() const { return m_mouseOver; }

private:
	static constexpr size_t kKindCount = (size_t)UiKind::Image + 1;

	std::array<UiElement, kKindCount> m_styles;
	std::unordered_map<uint32_t, UiElement> m_elements;
	std::vector<uint32_t> m_roots;
	std::vector<uint32_t> m_order;
	std::vector<uint32_t> m_clicks;
	uint32_t m_nextId = 1;
	uint32_t m_pressed = 0;
	bool m_mouseOver = false;

	std::vector<uint32_t>& SiblingsOf(const UiElement& element);
	void DestroyTree(uint32_t id);
	uint32_t HitTest(float x, float y) const;
	UiSize ContentSize(UiPainter& painter, const UiElement& element) const;
	void LayoutTree(UiPainter& painter, uint32_t id, const UiRect& parent, const UiRect& visibleArea);
	void DrawElement(UiPainter& painter, const UiElement& element) const;
	void DrawLabel(UiPainter& painter, const UiElement& element, UiColor color) const;
};
