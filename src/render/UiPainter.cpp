#include "UiPainter.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

bool UiPainter::Init(SDL_Renderer* renderer, SDL_Window* window, const std::filesystem::path& assetDir, std::string& error) {
	m_renderer = renderer;
	m_window = window;
	m_assetDir = assetDir;

	if (!TTF_Init()) {
		error = std::string("Could not start the font library: ") + SDL_GetError();
		return false;
	}

	m_ttfReady = true;
	return true;
}

UiPainter::~UiPainter() {
	for (auto& [key, text] : m_texts) SDL_DestroyTexture(text.texture);
	for (auto& [path, texture] : m_images) SDL_DestroyTexture(texture);
	for (auto& [key, font] : m_fonts) TTF_CloseFont(font);
	if (m_ttfReady) TTF_Quit();
}

float UiPainter::BuiltinScale(const UiFont& font) {
	return std::max(1.0f, std::round(font.size / kBuiltinGlyph));
}

std::string UiPainter::FontKey(const UiFont& font) const {
	return font.path + "@" + std::to_string((int)std::round(font.size * m_density));
}

TTF_Font* UiPainter::GetFont(const UiFont& font) {
	std::string key = FontKey(font);
	auto it = m_fonts.find(key);
	if (it != m_fonts.end()) return it->second;

	TTF_Font* loaded = TTF_OpenFont((m_assetDir / font.path).string().c_str(), std::round(font.size * m_density));
	if (loaded) m_fonts.emplace(key, loaded);
	return loaded;
}

SDL_Texture* UiPainter::GetImage(const std::string& path) {
	auto it = m_images.find(path);
	if (it != m_images.end()) return it->second;

	std::filesystem::path file = m_assetDir / path;
	std::string extension = file.extension().string();
	std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return (char)std::tolower(c); });

	SDL_Surface* surface = nullptr;
	if (extension == ".png") surface = SDL_LoadPNG(file.string().c_str());
	else if (extension == ".bmp") surface = SDL_LoadBMP(file.string().c_str());
	else SDL_SetError("only .png and .bmp images are supported");
	if (!surface) return nullptr;

	SDL_Texture* texture = SDL_CreateTextureFromSurface(m_renderer, surface);
	SDL_DestroySurface(surface);
	if (!texture) return nullptr;

	SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
	m_images.emplace(path, texture);
	return texture;
}

void UiPainter::LoadFont(const UiFont& font) {
	if (font.path.empty()) return;
	if (!GetFont(font)) throw std::runtime_error("could not load font '" + font.path + "': " + SDL_GetError());
}

void UiPainter::LoadImage(const std::string& path) {
	if (!GetImage(path)) throw std::runtime_error("could not load image '" + path + "': " + SDL_GetError());
}

void UiPainter::Begin() {
	m_frame++;

	int windowWidth = 0;
	int outputWidth = 0;
	SDL_GetWindowSize(m_window, &windowWidth, nullptr);
	SDL_GetCurrentRenderOutputSize(m_renderer, &outputWidth, nullptr);
	m_density = windowWidth > 0 && outputWidth > 0 ? (float)outputWidth / (float)windowWidth : 1.0f;

	SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
}

void UiPainter::End() {
	SDL_SetRenderClipRect(m_renderer, nullptr);

	for (auto it = m_texts.begin(); it != m_texts.end();) {
		if (it->second.frame == m_frame) {
			++it;
			continue;
		}
		SDL_DestroyTexture(it->second.texture);
		it = m_texts.erase(it);
	}
}

const UiPainter::TextTexture* UiPainter::GetText(const UiFont& font, const std::string& text, float align) {
	TTF_HorizontalAlignment alignment = align < 0.25f ? TTF_HORIZONTAL_ALIGN_LEFT : (align > 0.75f ? TTF_HORIZONTAL_ALIGN_RIGHT : TTF_HORIZONTAL_ALIGN_CENTER);
	std::string key = FontKey(font) + '\n' + std::to_string((int)alignment) + '\n' + text;
	auto it = m_texts.find(key);
	if (it != m_texts.end()) {
		it->second.frame = m_frame;
		return &it->second;
	}

	TTF_Font* ttf = GetFont(font);
	if (!ttf || text.empty()) return nullptr;

	TTF_SetFontWrapAlignment(ttf, alignment);
	SDL_Surface* surface = TTF_RenderText_Blended_Wrapped(ttf, text.c_str(), 0, SDL_Color{ 255, 255, 255, 255 }, 0);
	if (!surface) return nullptr;

	TextTexture entry;
	entry.texture = SDL_CreateTextureFromSurface(m_renderer, surface);
	entry.frame = m_frame;
	SDL_DestroySurface(surface);
	if (!entry.texture) return nullptr;

	return &m_texts.emplace(key, entry).first->second;
}

UiSize UiPainter::MeasureText(const UiFont& font, const std::string& text) {
	if (font.path.empty()) {
		float scale = BuiltinScale(font);
		size_t lines = 1;
		size_t longest = 0;
		size_t current = 0;
		for (char c : text) {
			if (c == '\n') {
				lines++;
				current = 0;
				continue;
			}
			longest = std::max(longest, ++current);
		}
		return { (float)longest * kBuiltinGlyph * scale, (float)lines * kBuiltinGlyph * scale };
	}

	TTF_Font* ttf = GetFont(font);
	if (!ttf) return {};
	if (text.empty()) return { 0.0f, (float)TTF_GetFontHeight(ttf) / m_density };

	int w = 0;
	int h = 0;
	if (!TTF_GetStringSizeWrapped(ttf, text.c_str(), 0, 0, &w, &h)) return {};
	return { (float)w / m_density, (float)h / m_density };
}

UiSize UiPainter::ImageSize(const std::string& path) {
	SDL_Texture* texture = GetImage(path);
	if (!texture) return {};

	float w = 0.0f;
	float h = 0.0f;
	SDL_GetTextureSize(texture, &w, &h);
	return { w, h };
}

UiSize UiPainter::ScreenSize() const {
	int w = 0;
	int h = 0;
	SDL_GetWindowSize(m_window, &w, &h);
	return { (float)w, (float)h };
}

SDL_FRect UiPainter::ToPixels(const UiRect& rect) const {
	return { std::round(rect.x * m_density), std::round(rect.y * m_density), std::round(rect.w * m_density), std::round(rect.h * m_density) };
}

void UiPainter::SetClip(const UiRect& rect) {
	SDL_FRect pixels = ToPixels(rect);
	m_clip = { (int)pixels.x, (int)pixels.y, (int)pixels.w, (int)pixels.h };
	ApplyClip(1.0f);
}

void UiPainter::ApplyClip(float scale) {
	SDL_Rect scaled = {
		(int)std::floor((float)m_clip.x / scale),
		(int)std::floor((float)m_clip.y / scale),
		(int)std::ceil((float)(m_clip.x + m_clip.w) / scale) - (int)std::floor((float)m_clip.x / scale),
		(int)std::ceil((float)(m_clip.y + m_clip.h) / scale) - (int)std::floor((float)m_clip.y / scale),
	};
	SDL_SetRenderClipRect(m_renderer, &scaled);
}

void UiPainter::FillRect(const UiRect& rect, UiColor color) {
	if (color.a == 0 || rect.w <= 0.0f || rect.h <= 0.0f) return;

	SDL_FRect pixels = ToPixels(rect);
	SDL_SetRenderDrawColor(m_renderer, color.r, color.g, color.b, color.a);
	SDL_RenderFillRect(m_renderer, &pixels);
}

void UiPainter::DrawBorder(const UiRect& rect, float width, UiColor color) {
	if (width <= 0.0f || color.a == 0) return;

	float w = std::min(width, std::min(rect.w, rect.h) * 0.5f);
	FillRect({ rect.x, rect.y, rect.w, w }, color);
	FillRect({ rect.x, rect.y + rect.h - w, rect.w, w }, color);
	FillRect({ rect.x, rect.y + w, w, rect.h - w * 2.0f }, color);
	FillRect({ rect.x + rect.w - w, rect.y + w, w, rect.h - w * 2.0f }, color);
}

void UiPainter::DrawText(const UiFont& font, const std::string& text, float x, float y, float align, UiColor color) {
	if (text.empty() || color.a == 0) return;

	if (font.path.empty()) {
		float scale = BuiltinScale(font) * m_density;
		float left = std::round(x * m_density) / scale;
		float top = std::round(y * m_density) / scale;

		SDL_SetRenderScale(m_renderer, scale, scale);
		ApplyClip(scale);
		SDL_SetRenderDrawColor(m_renderer, color.r, color.g, color.b, color.a);

		float block = MeasureText(font, text).w / BuiltinScale(font);
		size_t start = 0;
		for (int line = 0; start <= text.size(); line++) {
			size_t end = text.find('\n', start);
			if (end == std::string::npos) end = text.size();
			std::string part = text.substr(start, end - start);
			float offset = std::round((block - (float)part.size() * kBuiltinGlyph) * align);
			SDL_RenderDebugText(m_renderer, left + offset, top + (float)line * kBuiltinGlyph, part.c_str());
			start = end + 1;
		}

		SDL_SetRenderScale(m_renderer, 1.0f, 1.0f);
		ApplyClip(1.0f);
		return;
	}

	const TextTexture* entry = GetText(font, text, align);
	if (!entry) return;

	SDL_SetTextureColorMod(entry->texture, color.r, color.g, color.b);
	SDL_SetTextureAlphaMod(entry->texture, color.a);

	float w = 0.0f;
	float h = 0.0f;
	SDL_GetTextureSize(entry->texture, &w, &h);
	SDL_FRect target = { std::round(x * m_density), std::round(y * m_density), w, h };
	SDL_RenderTexture(m_renderer, entry->texture, nullptr, &target);
}

void UiPainter::DrawImage(const std::string& path, const UiRect& rect, UiColor tint) {
	SDL_Texture* texture = GetImage(path);
	if (!texture || tint.a == 0) return;

	SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b);
	SDL_SetTextureAlphaMod(texture, tint.a);

	SDL_FRect target = ToPixels(rect);
	SDL_RenderTexture(m_renderer, texture, nullptr, &target);
}
