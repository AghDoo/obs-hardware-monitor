/*
Plugin Name
Copyright (C) <Year> <Developer> <Email Address>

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
#include <plugin-support.h>

#ifdef ENABLE_STATUS_BAR
#include "status-bar.h"
#include <obs-frontend-api.h>
#endif

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

#ifdef ENABLE_STATUS_BAR
static void frontend_event(enum obs_frontend_event event, void *data);
static bool frontend_callback_registered;

static void stop_status_bar(void)
{
	if (frontend_callback_registered) {
		obs_frontend_remove_event_callback(frontend_event, NULL);
		frontend_callback_registered = false;
	}
	status_bar_detach();
}

static void frontend_event(enum obs_frontend_event event, void *data)
{
	(void)data;
	if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING)
		status_bar_attach(obs_frontend_get_main_window(), obs_module_text("StatusBarRam"),
				  obs_module_text("StatusBarGpu"));
	else if (event == OBS_FRONTEND_EVENT_EXIT)
		stop_status_bar();
}
#endif

bool obs_module_load(void)
{
#ifdef ENABLE_STATUS_BAR
	obs_frontend_add_event_callback(frontend_event, NULL);
	frontend_callback_registered = true;
#endif
	obs_log(LOG_INFO, "plugin loaded successfully (version %s)", PLUGIN_VERSION);
	return true;
}

void obs_module_unload(void)
{
#ifdef ENABLE_STATUS_BAR
	stop_status_bar();
#endif
	obs_log(LOG_INFO, "plugin unloaded");
}
