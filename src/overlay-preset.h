#pragma once

#include <obs-data.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#define S_OVERLAY_PRESET "overlay_preset"
#define S_LEGACY_BACKGROUND_ENABLED "legacy_background_enabled"
#define S_LEGACY_BACKGROUND_COLOR "legacy_background_color"
#define S_LEGACY_BACKGROUND_OPACITY "legacy_background_opacity"

#define OVERLAY_PRESET_LEGACY "legacy"
#define OVERLAY_PRESET_HYMN_LYRICS "hymn_lyrics"
#define OVERLAY_PRESET_SPEAKER "speaker"
#define OVERLAY_PRESET_QUOTE "quote"

enum class OverlayPreset : uint8_t {
	Legacy,
	HymnLyrics,
	Speaker,
	Quote,
	Clear,
	Invalid,
};

enum class OverlayTextRole : uint8_t {
	Lyrics,
	Primary,
	Secondary,
};

enum class OverlayTextAlignment : uint8_t {
	Left,
	Center,
};

enum class OverlayFontWeight : uint8_t {
	Regular,
	Medium,
	Semibold,
};

struct OverlayCanvas {
	uint32_t width;
	uint32_t height;
};

struct OverlayRect {
	float x;
	float y;
	float width;
	float height;
};

struct OverlayLayout {
	OverlayPreset preset;
	OverlayCanvas canvas;
	OverlayRect banner;
	OverlayRect text_safe;
	OverlayRect primary_text;
	OverlayRect secondary_text;
	float fade_inner_top_x;
	float fade_outer_top_x;
	float fade_inner_bottom_x;
	float fade_outer_bottom_x;
	float side_fade_width;
};

struct OverlayContent {
	std::string primary;
	std::string secondary;
};

struct OverlayTextItem {
	std::string text;
	OverlayTextRole role;
	OverlayTextAlignment alignment;
	OverlayFontWeight weight;
	OverlayRect bounds;
	float font_size;
};

struct LegacyBackgroundSettings {
	bool enabled;
	uint32_t color;
	uint8_t opacity_percent;
};

namespace overlay_style {
constexpr uint32_t FALLBACK_CANVAS_WIDTH = 1920;
constexpr uint32_t FALLBACK_CANVAS_HEIGHT = 1080;

constexpr float HYMN_BANNER_HEIGHT = 0.26f;
constexpr float HYMN_HORIZONTAL_SAFE_MARGIN = 0.12f;
constexpr float HYMN_VERTICAL_SAFE_MARGIN = 0.10f;
constexpr float HYMN_SIDE_FADE_WIDTH = 0.135f;

constexpr float LOWER_THIRD_HEIGHT = 1.0f / 3.0f;
constexpr float LOWER_THIRD_TEXT_LEFT = 0.048f;
constexpr float SPEAKER_TEXT_RIGHT = 0.415f;
constexpr float QUOTE_TEXT_RIGHT = 0.415f;
constexpr float LOWER_THIRD_TEXT_TOP_PADDING = 0.08f;
constexpr float LOWER_THIRD_TEXT_BOTTOM_PADDING = 0.08f;
constexpr float LOWER_THIRD_FADE_INNER_TOP = 0.45f;
constexpr float LOWER_THIRD_FADE_OUTER_TOP = 0.53f;
constexpr float LOWER_THIRD_FADE_INNER_BOTTOM = 0.57f;
constexpr float LOWER_THIRD_FADE_OUTER_BOTTOM = 0.65f;

constexpr const char *LINUX_FONT_FACE = "Noto Sans";
constexpr const char *LINUX_FONT_FALLBACK = "DejaVu Sans";
constexpr const char *WINDOWS_FONT_FACE = "Segoe UI";
constexpr const char *WINDOWS_FONT_FALLBACK = "Arial";
constexpr const char *APPLE_FONT_FACE = "Helvetica Neue";
constexpr const char *APPLE_FONT_FALLBACK = "Helvetica";

constexpr float HYMN_FONT_SCALE = 60.0f / 1080.0f;
constexpr float HYMN_MIN_FONT_SCALE = 36.0f / 1080.0f;
constexpr float SPEAKER_NAME_FONT_SCALE = 76.0f / 1080.0f;
constexpr float SPEAKER_NAME_MIN_FONT_SCALE = 60.0f / 1080.0f;
constexpr float SPEAKER_DETAIL_FONT_SCALE = 43.0f / 1080.0f;
constexpr float SPEAKER_DETAIL_MIN_SINGLE_LINE_SCALE = 37.0f / 1080.0f;
constexpr float QUOTE_TEXT_FONT_SCALE = 44.0f / 1080.0f;
constexpr float QUOTE_TEXT_MIN_FONT_SCALE = 35.0f / 1080.0f;
constexpr float QUOTE_ATTRIBUTION_FONT_SCALE = 30.0f / 1080.0f;
constexpr float HYMN_FONT_WIDTH_ESTIMATE = 0.50f;
constexpr float SPEAKER_NAME_FONT_WIDTH_ESTIMATE = 0.48f;
constexpr float SPEAKER_DETAIL_FONT_WIDTH_ESTIMATE = 0.46f;
constexpr float QUOTE_FONT_WIDTH_ESTIMATE = 0.41f;
constexpr float HYMN_LINE_SPACING = 1.14f;
constexpr float SPEAKER_NAME_LINE_SPACING = 1.14f;
constexpr float LOWER_THIRD_LINE_SPACING = 1.17f;
constexpr float SPEAKER_BLOCK_GAP_SCALE = 16.0f / 1080.0f;
constexpr float QUOTE_ATTRIBUTION_GAP_SCALE = 18.0f / 1080.0f;

constexpr uint8_t BANNER_RED = 0;
constexpr uint8_t BANNER_GREEN = 81;
constexpr uint8_t BANNER_BLUE = 117;
constexpr float HYMN_BANNER_OPACITY = 0.86f;
constexpr float LOWER_THIRD_BANNER_OPACITY = 0.86f;
constexpr size_t HYMN_FADE_STEPS = 20;
constexpr size_t LOWER_THIRD_FADE_STEPS = 32;
} // namespace overlay_style

OverlayPreset overlay_preset_from_name(const char *name);
OverlayPreset overlay_preset_from_settings(obs_data_t *settings);
const char *overlay_preset_name(OverlayPreset preset);
bool overlay_preset_is_modern(OverlayPreset preset);
void overlay_set_default_preset(obs_data_t *settings);
void overlay_set_default_legacy_background(obs_data_t *settings);
LegacyBackgroundSettings
overlay_legacy_background_from_settings(obs_data_t *settings,
					OverlayPreset preset);
float overlay_legacy_background_alpha(
	const LegacyBackgroundSettings &background);

OverlayCanvas overlay_resolve_canvas(uint32_t width, uint32_t height);
OverlayCanvas overlay_current_canvas();
OverlayLayout overlay_calculate_layout(OverlayPreset preset,
				       OverlayCanvas canvas);
bool overlay_rect_inside_canvas(const OverlayRect &rect,
				OverlayCanvas canvas);
float overlay_hymn_opacity_at(const OverlayLayout &layout, float canvas_x);
float overlay_lower_third_fade_inner_x(const OverlayLayout &layout,
				       float normalized_y);
float overlay_lower_third_fade_outer_x(const OverlayLayout &layout,
				       float normalized_y);
float overlay_lower_third_opacity_at(const OverlayLayout &layout,
				     float canvas_x, float normalized_y);

OverlayContent overlay_interpret_content(OverlayPreset preset,
					 const std::string &slide_text);
std::vector<OverlayTextItem>
overlay_build_text_items(OverlayPreset preset, const OverlayContent &content,
			 OverlayLayout layout);
