#pragma once

#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PLUGIN_NAME
#define PLUGIN_NAME "obs-camera-switcher"
#endif

#ifndef PLUGIN_VERSION
#define PLUGIN_VERSION "1.0.0"
#endif

extern const char *PLUGIN_NAME_STR;
extern const char *PLUGIN_VERSION_STR;

void obs_log(int log_level, const char *format, ...);

#ifdef __cplusplus
}
#endif
