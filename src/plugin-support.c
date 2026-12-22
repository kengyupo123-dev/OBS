#include "plugin-support.h"

#include <obs-module.h>
#include <stdio.h>
#include <string.h>

const char *PLUGIN_NAME_STR = PLUGIN_NAME;
const char *PLUGIN_VERSION_STR = PLUGIN_VERSION;

void obs_log(int log_level, const char *format, ...)
{
	size_t length = 4 + strlen(PLUGIN_NAME_STR) + strlen(format);
	char *template_str = (char *)bmalloc(length + 1);
	if (!template_str)
		return;

	snprintf(template_str, length + 1, "[%s] %s", PLUGIN_NAME_STR, format);

	va_list args;
	va_start(args, format);
	blogva(log_level, template_str, args);
	va_end(args);

	bfree(template_str);
}
