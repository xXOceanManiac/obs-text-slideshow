#include "overlay-render.h"

#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/platform.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr char OVERLAY_STATE_SOURCE_ID[] =
	"obs-text-slideshow-overlay-state";
constexpr char S_STATE_PRESET[] = "preset";
constexpr char S_STATE_WIDTH[] = "width";
constexpr char S_STATE_HEIGHT[] = "height";
constexpr char S_LEGACY_CHILD_POINTER[] = "legacy_child_pointer";

struct OverlayStateSource {
	obs_source_t *owner;
	obs_source_t *child;
	OverlayLayout layout;
	LegacyBackgroundSettings background;
};

struct OverlayPoint {
	float x;
	float y;
};

uint32_t colorWithOpacity(uint32_t color, float opacity)
{
	const uint32_t alpha = static_cast<uint32_t>(
		std::round(std::clamp(opacity, 0.0f, 1.0f) * 255.0f));
	return (color & 0x00FFFFFFU) | (alpha << 24);
}

constexpr uint32_t bannerColor()
{
	return overlay_style::BANNER_RED |
	       (static_cast<uint32_t>(overlay_style::BANNER_GREEN) << 8) |
	       (static_cast<uint32_t>(overlay_style::BANNER_BLUE) << 16);
}

uint32_t vertexOpacityColor(float opacity)
{
	const uint32_t alpha = static_cast<uint32_t>(
		std::round(std::clamp(opacity, 0.0f, 1.0f) * 255.0f));
	return 0x00FFFFFFU | (alpha << 24);
}

void drawPolygon(const OverlayPoint *points, size_t count, float opacity,
		 uint32_t rgb = bannerColor())
{
	if (!points || count < 3 || opacity <= 0.0f)
		return;

	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	if (!solid)
		return;
	gs_eparam_t *color_parameter =
		gs_effect_get_param_by_name(solid, "color");
	gs_technique_t *technique = gs_effect_get_technique(solid, "Solid");
	if (!color_parameter || !technique)
		return;

	vec4 color;
	vec4_from_rgba_srgb(&color, colorWithOpacity(rgb, opacity));
	gs_effect_set_vec4(color_parameter, &color);

	const bool previous_srgb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);
	gs_technique_begin(technique);
	gs_technique_begin_pass(technique, 0);
	gs_render_start(false);
	for (size_t index = 1; index + 1 < count; ++index) {
		gs_vertex2f(points[0].x, points[0].y);
		gs_vertex2f(points[index].x, points[index].y);
		gs_vertex2f(points[index + 1].x, points[index + 1].y);
	}
	gs_render_stop(GS_TRIS);
	gs_technique_end_pass(technique);
	gs_technique_end(technique);
	gs_enable_framebuffer_srgb(previous_srgb);
}

void drawRectangle(float left, float top, float right, float bottom,
		   float opacity, uint32_t color = bannerColor())
{
	const OverlayPoint points[] = {
		{left, top},
		{right, top},
		{right, bottom},
		{left, bottom},
	};
	drawPolygon(points, 4, opacity, color);
}

void renderHymnBanner(const OverlayLayout &layout)
{
	const float left = layout.banner.x;
	const float right = layout.banner.x + layout.banner.width;
	const float top = layout.banner.y;
	const float bottom = layout.banner.y + layout.banner.height;
	const float fade = std::min(layout.side_fade_width,
				    layout.banner.width * 0.5f);
	const float center_left = left + fade;
	const float center_right = right - fade;

	drawRectangle(center_left, top, center_right, bottom,
		      overlay_style::HYMN_BANNER_OPACITY);

	const float step_width =
		fade / static_cast<float>(overlay_style::HYMN_FADE_STEPS);
	for (size_t step = 0; step < overlay_style::HYMN_FADE_STEPS;
	     ++step) {
		const float left_step = left + step_width * static_cast<float>(step);
		const float opacity =
			overlay_hymn_opacity_at(layout, left_step);
		drawRectangle(left_step, top, left_step + step_width, bottom,
			      opacity);
		const float right_step =
			right - step_width * static_cast<float>(step + 1);
		drawRectangle(right_step, top, right_step + step_width, bottom,
			      opacity);
	}
}

void renderLowerThirdBanner(const OverlayLayout &layout)
{
	const float left = layout.banner.x;
	const float top = layout.banner.y;
	const float bottom = layout.banner.y + layout.banner.height;
	const OverlayPoint body[] = {
		{left, top},
		{layout.fade_inner_top_x, top},
		{layout.fade_inner_bottom_x, bottom},
		{left, bottom},
	};
	drawPolygon(body, 4, overlay_style::LOWER_THIRD_BANNER_OPACITY);

	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	if (!solid)
		return;
	gs_eparam_t *color_parameter =
		gs_effect_get_param_by_name(solid, "color");
	gs_technique_t *technique =
		gs_effect_get_technique(solid, "SolidColored");
	if (!color_parameter || !technique)
		return;

	vec4 color;
	vec4_from_rgba_srgb(&color, colorWithOpacity(bannerColor(), 1.0f));
	gs_effect_set_vec4(color_parameter, &color);

	const bool previous_srgb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);
	gs_technique_begin(technique);
	gs_technique_begin_pass(technique, 0);
	gs_render_start(false);
	for (size_t step = 0; step <= overlay_style::LOWER_THIRD_FADE_STEPS;
	     ++step) {
		const float progress = static_cast<float>(step) /
			static_cast<float>(overlay_style::LOWER_THIRD_FADE_STEPS);
		const float smooth_progress =
			progress * progress * (3.0f - 2.0f * progress);
		const float opacity =
			overlay_style::LOWER_THIRD_BANNER_OPACITY *
			(1.0f - smooth_progress);
		const float top_x = layout.fade_inner_top_x +
			(layout.fade_outer_top_x - layout.fade_inner_top_x) *
				progress;
		const float bottom_x = layout.fade_inner_bottom_x +
			(layout.fade_outer_bottom_x -
			 layout.fade_inner_bottom_x) *
				progress;
		const uint32_t vertex_color = vertexOpacityColor(opacity);
		gs_color(vertex_color);
		gs_vertex2f(top_x, top);
		gs_color(vertex_color);
		gs_vertex2f(bottom_x, bottom);
	}
	gs_render_stop(GS_TRISTRIP);
	gs_technique_end_pass(technique);
	gs_technique_end(technique);
	gs_enable_framebuffer_srgb(previous_srgb);
}

void placeTextSource(obs_scene_t *scene, obs_source_t *source,
		     const OverlayTextItem &item)
{
	obs_sceneitem_t *scene_item = obs_scene_add(scene, source);
	if (!scene_item)
		return;

	const bool centered = item.alignment == OverlayTextAlignment::Center;
	const vec2 position = {
		centered ? item.bounds.x + item.bounds.width * 0.5f
			 : item.bounds.x,
		item.bounds.y,
	};
	obs_sceneitem_set_alignment(
		scene_item,
		(centered ? OBS_ALIGN_CENTER : OBS_ALIGN_LEFT) | OBS_ALIGN_TOP);
	obs_sceneitem_set_pos(scene_item, &position);
	obs_sceneitem_set_bounds_type(scene_item, OBS_BOUNDS_NONE);
}

const char *overlayStateName(void *)
{
	return "Text Slideshow Overlay State";
}

void *overlayStateCreate(obs_data_t *settings, obs_source_t *source)
{
	const auto pointer = static_cast<uintptr_t>(
		obs_data_get_int(settings, S_LEGACY_CHILD_POINTER));
	auto *child = reinterpret_cast<obs_source_t *>(pointer);
	if (child) {
		child = obs_source_get_ref(child);
		if (!child)
			return nullptr;
		return new OverlayStateSource{
			source,
			child,
			overlay_calculate_layout(OverlayPreset::Invalid, {0, 0}),
			overlay_legacy_background_from_settings(
				settings, OverlayPreset::Legacy),
		};
	}

	const auto preset = static_cast<OverlayPreset>(
		obs_data_get_int(settings, S_STATE_PRESET));
	const OverlayCanvas canvas = {
		static_cast<uint32_t>(obs_data_get_int(settings, S_STATE_WIDTH)),
		static_cast<uint32_t>(obs_data_get_int(settings, S_STATE_HEIGHT)),
	};
	return new OverlayStateSource{
		source,
		nullptr,
		overlay_calculate_layout(preset, canvas),
		{},
	};
}

void overlayStateDestroy(void *data)
{
	auto *state = static_cast<OverlayStateSource *>(data);
	if (state->child)
		obs_source_release(state->child);
	delete state;
}

uint32_t overlayStateWidth(void *data)
{
	auto *state = static_cast<OverlayStateSource *>(data);
	return state->child ? obs_source_get_width(state->child)
			    : state->layout.canvas.width;
}

uint32_t overlayStateHeight(void *data)
{
	auto *state = static_cast<OverlayStateSource *>(data);
	return state->child ? obs_source_get_height(state->child)
			    : state->layout.canvas.height;
}

void overlayStateRender(void *data, gs_effect_t *)
{
	auto *state = static_cast<OverlayStateSource *>(data);
	if (!state->child) {
		overlay_render_banner(state->layout);
		return;
	}

	const uint32_t width = obs_source_get_width(state->child);
	const uint32_t height = obs_source_get_height(state->child);
	const float opacity =
		overlay_legacy_background_alpha(state->background);
	if (width && height && opacity > 0.0f) {
		drawRectangle(0.0f, 0.0f, static_cast<float>(width),
			      static_cast<float>(height), opacity,
			      state->background.color);
	}
	obs_source_video_render(state->child);
}

obs_source_t *createOverlayStateSource(OverlayPreset preset,
				       OverlayCanvas canvas)
{
	obs_data_t *settings = obs_data_create();
	obs_data_set_int(settings, S_STATE_PRESET,
			 static_cast<long long>(preset));
	obs_data_set_int(settings, S_STATE_WIDTH, canvas.width);
	obs_data_set_int(settings, S_STATE_HEIGHT, canvas.height);
	obs_source_t *source = obs_source_create_private(
		OVERLAY_STATE_SOURCE_ID, nullptr, settings);
	obs_data_release(settings);
	return source;
}

void overlayStateUpdate(void *data, obs_data_t *settings)
{
	auto *state = static_cast<OverlayStateSource *>(data);
	if (!state->child)
		return;
	state->background = overlay_legacy_background_from_settings(
		settings, OverlayPreset::Legacy);
	obs_data_t *child_settings = obs_data_create();
	obs_data_apply(child_settings, settings);
	/* GDI+ has a pre-existing native background setting. The shared wrapper
	 * is the single background authority while enabled, so prevent a second
	 * background pass without changing the disabled legacy path. */
	obs_data_set_int(child_settings, "bk_opacity", 0);
	obs_source_update(state->child, child_settings);
	obs_data_release(child_settings);
}

void overlayStateEnum(void *data, obs_source_enum_proc_t callback, void *param)
{
	auto *state = static_cast<OverlayStateSource *>(data);
	if (state->child)
		callback(state->owner, state->child, param);
}

bool overlayStateAudioRender(void *, uint64_t *, obs_source_audio_mix *,
			     uint32_t, size_t, size_t)
{
	return false;
}

} // namespace

void overlay_register_state_source()
{
	obs_source_info info = {};
	info.id = OVERLAY_STATE_SOURCE_ID;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW |
			    OBS_SOURCE_COMPOSITE | OBS_SOURCE_CAP_DISABLED;
	info.get_name = overlayStateName;
	info.create = overlayStateCreate;
	info.destroy = overlayStateDestroy;
	info.get_width = overlayStateWidth;
	info.get_height = overlayStateHeight;
	info.update = overlayStateUpdate;
	info.video_render = overlayStateRender;
	info.audio_render = overlayStateAudioRender;
	info.enum_active_sources = overlayStateEnum;
	info.enum_all_sources = overlayStateEnum;
	obs_register_source(&info);
}

obs_source_t *overlay_create_legacy_background_source(
	obs_source_t *legacy_text_source,
	const LegacyBackgroundSettings &background)
{
	if (!legacy_text_source || !background.enabled)
		return nullptr;
	obs_data_t *settings = obs_data_create();
	obs_data_set_int(settings, S_LEGACY_CHILD_POINTER,
			 static_cast<long long>(reinterpret_cast<uintptr_t>(
				 legacy_text_source)));
	obs_data_set_bool(settings, S_LEGACY_BACKGROUND_ENABLED, true);
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_COLOR,
			 background.color);
	obs_data_set_int(settings, S_LEGACY_BACKGROUND_OPACITY,
			 background.opacity_percent);
	obs_source_t *source = obs_source_create_private(
		OVERLAY_STATE_SOURCE_ID, nullptr, settings);
	obs_data_release(settings);
	return source;
}

obs_source_t *overlay_create_slide_source(
	const char *text, OverlayPreset preset, OverlayCanvas canvas,
	obs_data_t *slideshow_settings,
	OverlayTextSourceFactory text_source_factory)
{
	if (!slideshow_settings || !text_source_factory)
		return nullptr;

	if (!overlay_preset_is_modern(preset))
		return nullptr;

	const OverlayLayout layout = overlay_calculate_layout(preset, canvas);
	const OverlayContent content = overlay_interpret_content(
		preset, text ? text : "");
	const std::vector<OverlayTextItem> items =
		overlay_build_text_items(preset, content, layout);

	/* OBS 32.2 has no public canvas-aware private scene constructor.
	 * obs_canvas_scene_create publishes a scene to the canvas and can
	 * deadlock when called reentrantly while a saved source is loading.
	 * Private creation is startup-safe; libobs supplies the main canvas. */
	obs_scene_t *scene = obs_scene_create_private(nullptr);
	if (!scene)
		return nullptr;

	/* This transparent full-canvas child owns the complete cue background.
	 * It keeps Clear and invalid cues navigable and ensures transitions act on
	 * the banner and text as one atomic overlay state. */
	obs_source_t *state_source = createOverlayStateSource(preset, layout.canvas);
	if (!state_source) {
		obs_scene_release(scene);
		return nullptr;
	}
	obs_scene_add(scene, state_source);
	obs_source_release(state_source);

	for (const OverlayTextItem &item : items) {
		obs_source_t *text_source =
			text_source_factory(item, slideshow_settings);
		if (!text_source)
			continue;
		placeTextSource(scene, text_source, item);
		obs_source_release(text_source);
	}

	obs_source_t *scene_source =
		obs_source_get_ref(obs_scene_get_source(scene));
	obs_scene_release(scene);
	return scene_source;
}

void overlay_render_banner(const OverlayLayout &layout)
{
	if (layout.preset == OverlayPreset::HymnLyrics)
		renderHymnBanner(layout);
	else if (layout.preset == OverlayPreset::Speaker ||
		layout.preset == OverlayPreset::Quote)
		renderLowerThirdBanner(layout);
}
