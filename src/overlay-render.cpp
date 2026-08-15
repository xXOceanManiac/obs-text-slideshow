#include "overlay-render.h"

#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/platform.h>
#include <algorithm>
#include <cmath>

namespace {

struct OverlayPoint {
	float x;
	float y;
};

uint32_t bannerColor(float opacity)
{
	const uint32_t alpha = static_cast<uint32_t>(
		std::round(std::clamp(opacity, 0.0f, 1.0f) * 255.0f));
	return overlay_style::BANNER_RED |
	       (static_cast<uint32_t>(overlay_style::BANNER_GREEN) << 8) |
	       (static_cast<uint32_t>(overlay_style::BANNER_BLUE) << 16) |
	       (alpha << 24);
}

uint32_t vertexOpacityColor(float opacity)
{
	const uint32_t alpha = static_cast<uint32_t>(
		std::round(std::clamp(opacity, 0.0f, 1.0f) * 255.0f));
	return 0x00FFFFFFU | (alpha << 24);
}

void drawPolygon(const OverlayPoint *points, size_t count, float opacity)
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
	vec4_from_rgba_srgb(&color, bannerColor(opacity));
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
		   float opacity)
{
	const OverlayPoint points[] = {
		{left, top},
		{right, top},
		{right, bottom},
		{left, bottom},
	};
	drawPolygon(points, 4, opacity);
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
	vec4_from_rgba_srgb(&color, bannerColor(1.0f));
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

	const vec2 position = {item.bounds.x, item.bounds.y};
	const vec2 bounds = {item.bounds.width, item.bounds.height};
	obs_sceneitem_set_alignment(scene_item, OBS_ALIGN_LEFT | OBS_ALIGN_TOP);
	obs_sceneitem_set_pos(scene_item, &position);
	obs_sceneitem_set_bounds_type(scene_item, OBS_BOUNDS_MAX_ONLY);
	obs_sceneitem_set_bounds_alignment(
		scene_item, item.alignment == OverlayTextAlignment::Center
				    ? OBS_ALIGN_CENTER
				    : OBS_ALIGN_LEFT);
	obs_sceneitem_set_bounds(scene_item, &bounds);
}

} // namespace

obs_source_t *overlay_create_slide_source(
	const char *file_path, const char *text, obs_data_t *slideshow_settings,
	OverlayTextSourceFactory text_source_factory)
{
	if (!slideshow_settings || !text_source_factory)
		return nullptr;

	const OverlayPreset preset =
		overlay_preset_from_settings(slideshow_settings);
	if (!overlay_preset_is_modern(preset))
		return nullptr;

	const OverlayLayout layout =
		overlay_calculate_layout(preset, overlay_current_canvas());
	char *file_text = nullptr;
	const char *resolved_text = text;
	if (!resolved_text && file_path && *file_path) {
		file_text = os_quick_read_utf8_file(file_path);
		resolved_text = file_text;
	}
	const OverlayContent content = overlay_interpret_content(
		preset, resolved_text ? resolved_text : "");
	bfree(file_text);
	const std::vector<OverlayTextItem> items =
		overlay_build_text_items(preset, content, layout);

	/* OBS 32.2 has no public canvas-aware private scene constructor.
	 * obs_canvas_scene_create publishes a scene to the canvas and can
	 * deadlock when called reentrantly while a saved source is loading.
	 * Private creation is startup-safe; libobs supplies the main canvas. */
	obs_scene_t *scene = obs_scene_create_private(nullptr);
	if (!scene)
		return nullptr;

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
