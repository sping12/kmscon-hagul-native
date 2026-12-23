// SPDX-License-Identifier: MIT
#pragma once
#include <hangul.h>
#include "input/input.h"

struct korean {
	HangulInputContext *hic;
	bool active;
	bool reset_enter;
	void (*send)(void *, const char *, size_t);
	void *data;
};

void ko_reset(struct korean *ko);
void ko_flush(struct korean *ko);
uint32_t ko_preedit(struct korean *ko);
bool ko_key(struct korean *ko, uint32_t sym, unsigned mods);
