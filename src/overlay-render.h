#pragma once

#include "overlay-preset.h"

#include <obs.h>

using OverlayTextSourceFactory = obs_source_t *(*)(
	const OverlayTextItem &item, obs_data_t *slideshow_settings);

void overlay_register_state_source();
obs_source_t *overlay_create_legacy_background_source(
	obs_source_t *legacy_text_source,
	const LegacyBackgroundSettings &background);
obs_source_t *overlay_create_slide_source(
	const char *text, OverlayPreset preset, OverlayCanvas canvas,
	obs_data_t *slideshow_settings,
	OverlayTextSourceFactory text_source_factory);

void overlay_render_banner(const OverlayLayout &layout);
