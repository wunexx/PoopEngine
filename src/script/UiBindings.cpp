#include "Bindings.h"
#include "render/UiPainter.h"
#include "ui/Ui.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <tuple>

namespace {

using ClickHandlers = std::unordered_map<uint32_t, sol::protected_function>;

struct UiContext {
	Ui& ui;
	UiPainter& painter;
	ClickHandlers& handlers;
};

const char* KindName(UiKind kind) {
	switch (kind) {
	case UiKind::Panel: return "panel";
	case UiKind::Text: return "text";
	case UiKind::Button: return "button";
	case UiKind::ProgressBar: return "progress bar";
	case UiKind::Image: return "image";
	}
	return "element";
}

bool Allows(UiKind kind, const std::string& key) {
	if (key == "x" || key == "y" || key == "w" || key == "h" || key == "anchor" || key == "parent" || key == "visible" || key == "color") return true;

	bool framed = kind == UiKind::Panel || kind == UiKind::Button || kind == UiKind::ProgressBar || kind == UiKind::Image;
	bool labelled = kind == UiKind::Text || kind == UiKind::Button;

	if (key == "border" || key == "border_color") return framed;
	if (key == "text" || key == "font" || key == "size" || key == "text_color" || key == "align") return labelled;
	if (key == "hover_color" || key == "press_color" || key == "on_click" || key == "enabled" || key == "padding") return kind == UiKind::Button;
	if (key == "value" || key == "back_color") return kind == UiKind::ProgressBar;
	if (key == "image" || key == "scale") return kind == UiKind::Image;
	if (key == "clip") return kind == UiKind::Panel;
	return false;
}

float Number(const sol::object& value, const std::string& key) {
	if (value.get_type() != sol::type::number) throw std::runtime_error(key + " must be a number");
	double number = value.as<double>();
	if (!std::isfinite(number)) throw std::runtime_error(key + " must be a finite number");
	return (float)number;
}

float NonNegative(const sol::object& value, const std::string& key) {
	float number = Number(value, key);
	if (number < 0.0f) throw std::runtime_error(key + " must be at least 0");
	return number;
}

float Positive(const sol::object& value, const std::string& key) {
	float number = Number(value, key);
	if (number <= 0.0f) throw std::runtime_error(key + " must be above 0");
	return number;
}

bool Boolean(const sol::object& value, const std::string& key) {
	if (value.get_type() != sol::type::boolean) throw std::runtime_error(key + " must be true or false");
	return value.as<bool>();
}

std::string String(const sol::object& value, const std::string& key) {
	if (value.get_type() == sol::type::string) return value.as<std::string>();
	if (value.get_type() == sol::type::number) {
		double number = value.as<double>();
		if (number == std::floor(number) && std::abs(number) < 1e15) return std::to_string((long long)number);
		return std::to_string(number);
	}
	throw std::runtime_error(key + " must be a string");
}

UiColor Color(const sol::object& value) {
	Rgba rgba = ReadColor(value);
	return { rgba.r, rgba.g, rgba.b, rgba.a };
}

void ParseAnchor(const std::string& name, float& x, float& y) {
	static const struct {
		const char* name;
		float x;
		float y;
	} kAnchors[] = {
		{ "top_left", 0.0f, 0.0f }, { "top", 0.5f, 0.0f }, { "top_right", 1.0f, 0.0f },
		{ "left", 0.0f, 0.5f }, { "center", 0.5f, 0.5f }, { "right", 1.0f, 0.5f },
		{ "bottom_left", 0.0f, 1.0f }, { "bottom", 0.5f, 1.0f }, { "bottom_right", 1.0f, 1.0f },
	};

	for (const auto& anchor : kAnchors) {
		if (name != anchor.name) continue;
		x = anchor.x;
		y = anchor.y;
		return;
	}

	throw std::runtime_error("unknown anchor '" + name + "' (top_left, top, top_right, left, center, right, bottom_left, bottom, bottom_right)");
}

float ParseAlign(const std::string& name) {
	if (name == "left") return 0.0f;
	if (name == "center") return 0.5f;
	if (name == "right") return 1.0f;
	throw std::runtime_error("unknown align '" + name + "' (left, center, right)");
}

uint32_t ElementId(int id) {
	return id > 0 ? (uint32_t)id : 0;
}

UiElement& Require(Ui& ui, int id) {
	UiElement* element = ui.Find(ElementId(id));
	if (!element) throw std::runtime_error("no ui element with id " + std::to_string(id));
	return *element;
}

UiKind ParseKind(const std::string& name) {
	if (name == "panel") return UiKind::Panel;
	if (name == "text") return UiKind::Text;
	if (name == "button") return UiKind::Button;
	if (name == "progress_bar") return UiKind::ProgressBar;
	if (name == "image") return UiKind::Image;
	throw std::runtime_error("unknown element type '" + name + "' (panel, text, button, progress_bar, image)");
}

struct Staged {
	UiElement next;
	bool parentChanged = false;
	uint32_t parent = 0;
	bool handlerChanged = false;
	sol::protected_function handler;
};

Staged Stage(UiContext& ctx, const UiElement& current, const sol::table& props, bool style) {
	Staged staged;
	staged.next = current;
	UiElement& element = staged.next;
	bool fontChanged = false;
	bool imageChanged = false;

	for (const auto& [keyObject, value] : props) {
		if (keyObject.get_type() != sol::type::string) throw std::runtime_error("property names must be strings");
		std::string key = keyObject.as<std::string>();
		if (!Allows(element.kind, key)) throw std::runtime_error(std::string(KindName(element.kind)) + " has no property '" + key + "'");
		if (style && (key == "parent" || key == "on_click")) throw std::runtime_error("a style can not set '" + key + "'");

		if (key == "x") element.x = Number(value, key);
		else if (key == "y") element.y = Number(value, key);
		else if (key == "w") element.width = NonNegative(value, key);
		else if (key == "h") element.height = NonNegative(value, key);
		else if (key == "anchor") ParseAnchor(String(value, key), element.anchorX, element.anchorY);
		else if (key == "parent") {
			uint32_t parent = 0;
			if (value.get_type() != sol::type::boolean || value.as<bool>()) {
				if (value.get_type() != sol::type::number) throw std::runtime_error("parent must be an element id, or false for none");
				parent = ElementId(value.as<int>());
				if (!ctx.ui.Find(parent)) throw std::runtime_error("no ui element with id " + std::to_string(value.as<int>()));
			}
			if (!ctx.ui.CanParent(current.id, parent)) throw std::runtime_error("an element can not be inside itself");
			staged.parentChanged = true;
			staged.parent = parent;
		}
		else if (key == "visible") element.visible = Boolean(value, key);
		else if (key == "enabled") element.enabled = Boolean(value, key);
		else if (key == "clip") element.clip = Boolean(value, key);
		else if (key == "color") element.color = Color(value);
		else if (key == "hover_color") element.hoverColor = Color(value);
		else if (key == "press_color") element.pressColor = Color(value);
		else if (key == "back_color") element.backColor = Color(value);
		else if (key == "border_color") element.borderColor = Color(value);
		else if (key == "text_color") element.textColor = Color(value);
		else if (key == "border") element.border = NonNegative(value, key);
		else if (key == "padding") element.padding = NonNegative(value, key);
		else if (key == "text") element.text = String(value, key);
		else if (key == "font") {
			element.font.path = String(value, key);
			fontChanged = true;
		}
		else if (key == "size") {
			element.font.size = Positive(value, key);
			fontChanged = true;
		}
		else if (key == "align") element.textAlign = ParseAlign(String(value, key));
		else if (key == "value") element.value = Number(value, key);
		else if (key == "image") {
			element.image = String(value, key);
			imageChanged = true;
		}
		else if (key == "scale") element.scale = Positive(value, key);
		else if (key == "on_click") {
			if (value.get_type() == sol::type::function) staged.handler = value.as<sol::protected_function>();
			else if (value.get_type() != sol::type::boolean || value.as<bool>()) throw std::runtime_error("on_click must be a function, or false to remove it");
			staged.handlerChanged = true;
		}
	}

	if (fontChanged) ctx.painter.LoadFont(element.font);
	if (imageChanged) ctx.painter.LoadImage(element.image);
	return staged;
}

void Commit(UiContext& ctx, UiElement& element, Staged& staged) {
	if (staged.parentChanged) ctx.ui.SetParent(element.id, staged.parent);

	UiElement next = std::move(staged.next);
	next.parent = element.parent;
	next.children = std::move(element.children);
	next.rect = element.rect;
	next.visibleArea = element.visibleArea;
	next.shown = element.shown;
	next.hovered = element.hovered;
	next.held = element.held;
	element = std::move(next);

	if (!staged.handlerChanged) return;
	if (staged.handler.valid()) ctx.handlers[element.id] = staged.handler;
	else ctx.handlers.erase(element.id);
}

void ForgetDestroyed(UiContext& ctx) {
	for (auto it = ctx.handlers.begin(); it != ctx.handlers.end();) {
		if (ctx.ui.Find(it->first)) ++it;
		else it = ctx.handlers.erase(it);
	}
}

int Create(UiContext& ctx, UiKind kind, const sol::optional<sol::table>& props) {
	uint32_t id = ctx.ui.Create(kind);

	try {
		UiElement& element = *ctx.ui.Find(id);
		Staged staged;
		staged.next = element;
		if (props) staged = Stage(ctx, element, *props, false);

		bool sized = staged.next.width > 0.0f && staged.next.height > 0.0f;
		if ((kind == UiKind::Panel || kind == UiKind::ProgressBar) && !sized) throw std::runtime_error(std::string(KindName(kind)) + " needs w and h");
		if (kind == UiKind::Image && staged.next.image.empty()) throw std::runtime_error("image needs an image path");

		Commit(ctx, element, staged);
	} catch (...) {
		ctx.ui.Destroy(id);
		ForgetDestroyed(ctx);
		throw;
	}

	return (int)id;
}

}

void BindUi(sol::state& lua, Ui& ui, UiPainter& painter, ClickHandlers& clickHandlers) {
	sol::table table = lua.create_named_table("ui");
	auto ctx = std::make_shared<UiContext>(UiContext{ ui, painter, clickHandlers });

	table.set_function("create_panel", [ctx](sol::optional<sol::table> props) { return Create(*ctx, UiKind::Panel, props); });
	table.set_function("create_text", [ctx](sol::optional<sol::table> props) { return Create(*ctx, UiKind::Text, props); });
	table.set_function("create_button", [ctx](sol::optional<sol::table> props) { return Create(*ctx, UiKind::Button, props); });
	table.set_function("create_progress_bar", [ctx](sol::optional<sol::table> props) { return Create(*ctx, UiKind::ProgressBar, props); });
	table.set_function("create_image", [ctx](sol::optional<sol::table> props) { return Create(*ctx, UiKind::Image, props); });

	table.set_function("set", [ctx](int id, const sol::table& props) {
		UiElement& element = Require(ctx->ui, id);
		Staged staged = Stage(*ctx, element, props, false);
		Commit(*ctx, element, staged);
	});

	table.set_function("set_style", [ctx](const std::string& kind, const sol::table& props) {
		UiElement& style = ctx->ui.Style(ParseKind(kind));
		style = Stage(*ctx, style, props, true).next;
	});

	table.set_function("exists", [ctx](int id) { return ctx->ui.Find(ElementId(id)) != nullptr; });

	table.set_function("rect", [ctx](int id, sol::this_state state) {
		Require(ctx->ui, id);
		UiSize screen = ctx->painter.ScreenSize();
		ctx->ui.Layout(ctx->painter, screen.w, screen.h);

		sol::variadic_results results;
		const UiElement& element = *ctx->ui.Find(ElementId(id));
		if (!element.shown) return results;
		for (float value : { element.rect.x, element.rect.y, element.rect.w, element.rect.h }) results.push_back(sol::make_object(state, value));
		return results;
	});

	table.set_function("destroy", [ctx](int id) {
		ctx->ui.Destroy(ElementId(id));
		ForgetDestroyed(*ctx);
	});

	table.set_function("clear", [ctx]() {
		ctx->ui.Clear();
		ctx->handlers.clear();
	});

	table.set_function("mouse_over", [ctx]() { return ctx->ui.IsMouseOver(); });
	table.set_function("screen_size", [ctx]() {
		UiSize size = ctx->painter.ScreenSize();
		return std::make_tuple(size.w, size.h);
	});
}
