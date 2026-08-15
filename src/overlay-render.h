#pragma once

#include "overlay-preset.h"

#include <obs.h>

using OverlayTextSourceFactory = obs_source_t *(*)(
	const OverlayTextItem &item, obs_data_t *slideshow_settings);

obs_source_t *overlay_create_slide_source(
	const char *file_path, const char *text, obs_data_t *slideshow_settings,
	OverlayTextSourceFactory text_source_factory, obs_source_t *owner_source);

void overlay_render_banner(const OverlayLayout &layout);
