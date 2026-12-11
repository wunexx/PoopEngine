#include "Ui.h"

#include "core/Input.h"
#include "render/UiPainter.h"

#include <algorithm>

static UiColor Dimmed(UiColor color) {
	color.a = (uint8_t)(color.a / 2);
	return color;
}

Ui::Ui() {
	for (size_t i = 0; i < kKindCount; i++) m_styles[i].kind = (UiKind)i;

	UiElement& panel = Style(UiKind::Panel);
	panel.color = { 20, 20, 28, 200 };

	UiElement& button = Style(UiKind::Button);
	button.color = { 60, 60, 76, 255 };
	button.hoverColor = { 84, 84, 104, 255 };
	button.pressColor = { 40, 40, 52, 255 };
	button.padding = 8.0f;
	button.textAlign = 0.5f;

	UiElement& bar = Style(UiKind::ProgressBar);
	bar.color = { 90, 200, 110, 255 };
	bar.backColor = { 30, 30, 38, 255 };
}

uint32_t Ui::Create(UiKind kind) {
	uint32_t id = m_nextId++;

	UiElement element = Style(kind);
	element.id = id;
	element.parent = 0;
	element.children.clear();

	m_elements.emplace(id, std::move(element));
	m_roots.push_back(id);
	return id;
}

UiElement* Ui::Find(uint32_t id) {
	auto it = m_elements.find(id);
	return it == m_elements.end() ? nullptr : &it->second;
}

std::vector<uint32_t>& Ui::SiblingsOf(const UiElement& element) {
	if (element.parent == 0) return m_roots;
	return m_elements.at(element.parent).children;
}

bool Ui::CanParent(uint32_t id, uint32_t parent) const {
	if (m_elements.find(id) == m_elements.end()) return false;

	for (uint32_t ancestor = parent; ancestor != 0;) {
		if (ancestor == id) return false;
		auto it = m_elements.find(ancestor);
		if (it == m_elements.end()) return false;
		ancestor = it->second.parent;
	}
	return true;
}

void Ui::SetParent(uint32_t id, uint32_t parent) {
	UiElement& element = m_elements.at(id);
	if (element.parent == parent) return;

	std::vector<uint32_t>& oldSiblings = SiblingsOf(element);
	oldSiblings.erase(std::find(oldSiblings.begin(), oldSiblings.end(), id));

	element.parent = parent;
	SiblingsOf(element).push_back(id);
}

void Ui::DestroyTree(uint32_t id) {
	auto it = m_elements.find(id);
	if (it == m_elements.end()) return;

	std::vector<uint32_t> children = std::move(it->second.children);
	m_elements.erase(it);
	if (m_pressed == id) m_pressed = 0;

	for (uint32_t child : children) DestroyTree(child);
}

void Ui::Destroy(uint32_t id) {
	UiElement* element = Find(id);
	if (!element) return;

	std::vector<uint32_t>& siblings = SiblingsOf(*element);
	siblings.erase(std::find(siblings.begin(), siblings.end(), id));
	DestroyTree(id);
	m_order.erase(std::remove_if(m_order.begin(), m_order.end(), [&](uint32_t entry) { return !Find(entry); }), m_order.end());
}

void Ui::Clear() {
	m_elements.clear();
	m_roots.clear();
	m_order.clear();
	m_clicks.clear();
	m_pressed = 0;
	m_mouseOver = false;
}

UiSize Ui::ContentSize(UiPainter& painter, const UiElement& element) const {
	switch (element.kind) {
	case UiKind::Text:
		return painter.MeasureText(element.font, element.text);
	case UiKind::Button: {
		UiSize text = painter.MeasureText(element.font, element.text);
		return { text.w + element.padding * 2.0f, text.h + element.padding * 2.0f };
	}
	case UiKind::Image: {
		UiSize image = painter.ImageSize(element.image);
		return { image.w * element.scale, image.h * element.scale };
	}
	default:
		return {};
	}
}

void Ui::Layout(UiPainter& painter, float screenWidth, float screenHeight) {
	for (auto& [id, element] : m_elements) element.shown = false;
	m_order.clear();

	UiRect screen = { 0.0f, 0.0f, screenWidth, screenHeight };
	for (uint32_t id : m_roots) LayoutTree(painter, id, screen, screen);
}

void Ui::LayoutTree(UiPainter& painter, uint32_t id, const UiRect& parent, const UiRect& visibleArea) {
	UiElement& element = m_elements.at(id);
	if (!element.visible) return;

	bool sized = element.width > 0.0f && element.height > 0.0f;
	UiSize content = sized ? UiSize{} : ContentSize(painter, element);
	float w = element.width > 0.0f ? element.width : content.w;
	float h = element.height > 0.0f ? element.height : content.h;

	element.rect = {
		parent.x + parent.w * element.anchorX + element.x - w * element.anchorX,
		parent.y + parent.h * element.anchorY + element.y - h * element.anchorY,
		w,
		h,
	};
	element.visibleArea = visibleArea;
	element.shown = true;
	m_order.push_back(id);

	UiRect childArea = element.clip ? visibleArea.Intersect(element.rect) : visibleArea;
	for (uint32_t child : element.children) LayoutTree(painter, child, element.rect, childArea);
}

uint32_t Ui::HitTest(float x, float y) const {
	for (auto it = m_order.rbegin(); it != m_order.rend(); ++it) {
		const UiElement& element = m_elements.at(*it);
		if (element.kind != UiKind::Panel && element.kind != UiKind::Button) continue;
		if (element.rect.Contains(x, y) && element.visibleArea.Contains(x, y)) return element.id;
	}
	return 0;
}

void Ui::Update(Input& input) {
	uint32_t hit = HitTest(input.GetScreenMouseX(), input.GetScreenMouseY());
	m_mouseOver = hit != 0;

	UiElement* target = Find(hit);
	bool clickable = target && target->kind == UiKind::Button && target->enabled;

	if (input.WasMousePressed(SDL_BUTTON_LEFT)) m_pressed = clickable ? hit : 0;

	for (int button = 1; button < Input::kMouseButtonCount; button++) {
		if (hit != 0 && input.WasMousePressed(button)) input.ConsumeMouse(button);
	}

	for (auto& [id, element] : m_elements) {
		element.hovered = false;
		element.held = false;
	}

	if (clickable) {
		target->hovered = true;
		target->held = m_pressed == hit;
	}

	if (input.WasMouseReleased(SDL_BUTTON_LEFT)) {
		if (m_pressed != 0 && m_pressed == hit && clickable) m_clicks.push_back(hit);
		m_pressed = 0;
	}
}

std::vector<uint32_t> Ui::TakeClicks() {
	std::vector<uint32_t> clicks;
	clicks.swap(m_clicks);
	return clicks;
}

void Ui::Draw(UiPainter& painter, float screenWidth, float screenHeight) {
	painter.Begin();
	Layout(painter, screenWidth, screenHeight);
	for (uint32_t id : m_order) DrawElement(painter, m_elements.at(id));
	painter.End();
}

void Ui::DrawLabel(UiPainter& painter, const UiElement& element, UiColor color) const {
	if (element.text.empty()) return;

	UiSize size = painter.MeasureText(element.font, element.text);
	float x = element.rect.x + element.padding + (element.rect.w - element.padding * 2.0f - size.w) * element.textAlign;
	float y = element.rect.y + (element.rect.h - size.h) * 0.5f;

	painter.SetClip(element.visibleArea.Intersect(element.rect));
	painter.DrawText(element.font, element.text, x, y, element.textAlign, color);
	painter.SetClip(element.visibleArea);
}

void Ui::DrawElement(UiPainter& painter, const UiElement& element) const {
	const UiRect& rect = element.rect;
	painter.SetClip(element.visibleArea);

	switch (element.kind) {
	case UiKind::Panel:
		painter.FillRect(rect, element.color);
		break;
	case UiKind::Text:
		DrawLabel(painter, element, element.textColor);
		break;
	case UiKind::Button: {
		UiColor fill = element.color;
		if (!element.enabled) fill = Dimmed(element.color);
		else if (element.held) fill = element.pressColor;
		else if (element.hovered) fill = element.hoverColor;
		painter.FillRect(rect, fill);
		DrawLabel(painter, element, element.enabled ? element.textColor : Dimmed(element.textColor));
		break;
	}
	case UiKind::ProgressBar: {
		painter.FillRect(rect, element.backColor);
		float fraction = std::clamp(element.value, 0.0f, 1.0f);
		painter.FillRect({ rect.x, rect.y, rect.w * fraction, rect.h }, element.color);
		break;
	}
	case UiKind::Image:
		painter.DrawImage(element.image, rect, element.color);
		break;
	}

	painter.DrawBorder(rect, element.border, element.borderColor);
}
