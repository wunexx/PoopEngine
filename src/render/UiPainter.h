#pragma once

#include "ui/UiTypes.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

class UiPainter {
public:
	bool Init(SDL_Renderer* renderer, SDL_Window* window, const std::filesystem::path& assetDir, std::string& error);
	~UiPainter();

	void LoadFont(const UiFont& font);
	void LoadImage(const std::string& path);

	void Begin();
	void End();

	UiSize MeasureText(const UiFont& font, const std::string& text);
	UiSize ImageSize(const std::string& path);
	UiSize ScreenSize() const;

	void SetClip(const UiRect& rect);
	void FillRect(const UiRect& rect, UiColor color);
	void DrawBorder(const UiRect& rect, float width, UiColor color);
	void DrawText(const UiFont& font, const std::string& text, float x, float y, float align, UiColor color);
	void DrawImage(const std::string& path, const UiRect& rect, UiColor tint);

private:
	struct TextTexture {
		SDL_Texture* texture = nullptr;
		uint64_t frame = 0;
	};

	static constexpr float kBuiltinGlyph = (float)SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;

	SDL_Renderer* m_renderer = nullptr;
	SDL_Window* m_window = nullptr;
	std::filesystem::path m_assetDir;
	bool m_ttfReady = false;
	float m_density = 1.0f;
	uint64_t m_frame = 0;
	SDL_Rect m_clip = { 0, 0, 0, 0 };

	std::unordered_map<std::string, TTF_Font*> m_fonts;
	std::unordered_map<std::string, SDL_Texture*> m_images;
	std::unordered_map<std::string, TextTexture> m_texts;

	static float BuiltinScale(const UiFont& font);
	std::string FontKey(const UiFont& font) const;
	TTF_Font* GetFont(const UiFont& font);
	SDL_Texture* GetImage(const std::string& path);
	const TextTexture* GetText(const UiFont& font, const std::string& text, float align);
	SDL_FRect ToPixels(const UiRect& rect) const;
	void ApplyClip(float scale);
};
