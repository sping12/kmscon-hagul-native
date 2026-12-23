// SPDX-License-Identifier: MIT
#pragma once
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

static inline bool ko_option(const char *name)
{
	const char *v = getenv(name);
	return v && (!strcmp(v, "1") || !strcmp(v, "true") || !strcmp(v, "yes"));
}
