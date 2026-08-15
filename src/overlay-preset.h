#pragma once

#include <obs-data.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#define S_OVERLAY_PRESET "overlay_preset"

#define OVERLAY_PRESET_LEGACY "legacy"
#define OVERLAY_PRESET_HYMN_LYRICS "hymn_lyrics"
#define OVERLAY_PRESET_SPEAKER "speaker"
#define OVERLAY_PRESET_QUOTE "quote"

enum class OverlayPreset : uint8_t {
	Legacy,
	HymnLyrics,
	Speaker,
	Quote,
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
	float transition_top_x;
	float transition_bottom_x;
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
	OverlayRect bounds;
	float font_size;
};

namespace overlay_style {
constexpr uint32_t FALLBACK_CANVAS_WIDTH = 1920;
constexpr uint32_t FALLBACK_CANVAS_HEIGHT = 1080;

constexpr float HYMN_BANNER_HEIGHT = 0.28f;
constexpr float HYMN_HORIZONTAL_SAFE_MARGIN = 0.12f;
constexpr float HYMN_VERTICAL_SAFE_MARGIN = 0.12f;
constexpr float HYMN_SIDE_FADE_WIDTH = 0.16f;

constexpr float LOWER_THIRD_HEIGHT = 1.0f / 3.0f;
constexpr float LOWER_THIRD_TEXT_LEFT = 0.04f;
constexpr float LOWER_THIRD_TEXT_RIGHT = 0.42f;
constexpr float LOWER_THIRD_TEXT_TOP_PADDING = 0.10f;
constexpr float LOWER_THIRD_TEXT_BOTTOM_PADDING = 0.12f;
constexpr float LOWER_THIRD_TRANSITION_TOP = 0.45f;
constexpr float LOWER_THIRD_TRANSITION_BOTTOM = 0.65f;

constexpr float HYMN_FONT_SCALE = 0.050f;
constexpr float SPEAKER_NAME_FONT_SCALE = 0.054f;
constexpr float SPEAKER_DETAIL_FONT_SCALE = 0.031f;
constexpr float QUOTE_TEXT_FONT_SCALE = 0.036f;
constexpr float QUOTE_ATTRIBUTION_FONT_SCALE = 0.026f;
constexpr float FONT_WIDTH_ESTIMATE = 0.56f;
constexpr float FONT_TO_LINE_HEIGHT = 0.72f;
constexpr float MIN_FONT_SIZE = 12.0f;

constexpr uint8_t BANNER_RED = 9;
constexpr uint8_t BANNER_GREEN = 27;
constexpr uint8_t BANNER_BLUE = 55;
constexpr float HYMN_BANNER_OPACITY = 0.74f;
constexpr float LOWER_THIRD_BANNER_OPACITY = 0.78f;
constexpr size_t HYMN_FADE_STEPS = 20;
constexpr size_t LOWER_THIRD_FACET_COUNT = 4;
} // namespace overlay_style

OverlayPreset overlay_preset_from_name(const char *name);
OverlayPreset overlay_preset_from_settings(obs_data_t *settings);
const char *overlay_preset_name(OverlayPreset preset);
bool overlay_preset_is_modern(OverlayPreset preset);
void overlay_set_default_preset(obs_data_t *settings);

OverlayCanvas overlay_resolve_canvas(uint32_t width, uint32_t height);
OverlayCanvas overlay_current_canvas();
OverlayLayout overlay_calculate_layout(OverlayPreset preset,
				       OverlayCanvas canvas);
bool overlay_rect_inside_canvas(const OverlayRect &rect,
				OverlayCanvas canvas);

OverlayContent overlay_interpret_content(OverlayPreset preset,
					 const std::string &slide_text);
std::vector<OverlayTextItem>
overlay_build_text_items(OverlayPreset preset, const OverlayContent &content,
			 OverlayLayout layout);
