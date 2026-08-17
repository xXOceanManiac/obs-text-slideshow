/*
obs-text-slideshow
Copyright (C) 2021 Joshua Wong jbwong05@gmail.com

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QMainWindow>
#include <QPointer>

#include "plugin-macros.generated.h"
#include "obs-text-slideshow-dock.h"
#include "overlay-render.h"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

static constexpr char TEXT_SLIDESHOW_DOCK_ID[] = "obs-text-slideshow";
static constexpr char TEXT_SLIDESHOW_DOCK_TITLE[] = "OBS Text Slide Show";
static QPointer<TextSlideshowDock> text_slideshow_dock;

extern void load_text_freetype2_slideshow();
#ifdef _WIN32
extern void load_text_gdiplus_slideshow();
extern void unload_text_gdiplus_slideshow();
#endif

bool obs_module_load(void)
{
	const auto main_window =
		static_cast<QMainWindow *>(obs_frontend_get_main_window());
	obs_frontend_push_ui_translation(obs_module_get_string);
	auto *dock = new TextSlideshowDock(main_window);
	const bool dock_added = obs_frontend_add_dock_by_id(
		TEXT_SLIDESHOW_DOCK_ID, TEXT_SLIDESHOW_DOCK_TITLE, dock);
	obs_frontend_pop_ui_translation();

	if (!dock_added) {
		delete dock;
		blog(LOG_ERROR, "failed to register dock");
		return false;
	}

	// OBS owns the content widget after successful registration.
	text_slideshow_dock = dock;
	overlay_register_state_source();
	load_text_freetype2_slideshow();
#ifdef _WIN32
	load_text_gdiplus_slideshow();
#endif

	blog(LOG_INFO, "plugin loaded successfully (version %s)",
	     PLUGIN_VERSION);
	return true;
}

void obs_module_unload()
{
	if (text_slideshow_dock) {
		// Removing OBS's wrapper destroys its content and clears QPointer.
		obs_frontend_remove_dock(TEXT_SLIDESHOW_DOCK_ID);
		text_slideshow_dock = nullptr;
	}

#ifdef _WIN32
	unload_text_gdiplus_slideshow();
#endif

	blog(LOG_INFO, "plugin unloaded");
}
