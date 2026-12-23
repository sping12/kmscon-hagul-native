// SPDX-License-Identifier: MIT
#include <libtsm.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include "ko-options.h"
#include "korean.h"

/* libhangul이 소유한 UTF-32 문자열을 다음 호출 전에 복사한다. */
static void commit(struct korean *ko, const ucschar *s)
{
	char buf[8];
	for (; s && *s; ++s) {
		size_t n = tsm_ucs4_to_utf8(*s, buf);
		if (n)
			ko->send(ko->data, buf, n);
	}
}

void ko_flush(struct korean *ko)
{
	if (ko->active)
		commit(ko, hangul_ic_flush(ko->hic));
}

void ko_reset(struct korean *ko)
{
	hangul_ic_reset(ko->hic);
	ko->active = false;
}

uint32_t ko_preedit(struct korean *ko)
{
	/* 현대 두벌식 음절 모드의 미확정 글자는 한 글자이다. */
	return ko->active ? hangul_ic_get_preedit_string(ko->hic)[0] : 0;
}

/* true이면 키를 소비했다. false이면 원래 libtsm 경로로 전달한다. */
bool ko_key(struct korean *ko, uint32_t sym, unsigned mods)
{
	bool shortcut = mods & (INPUT_CONTROL_MASK | INPUT_ALT_MASK | INPUT_LOGO_MASK);

	if (sym == XKB_KEY_Hangul_End) {
		ko_reset(ko);
		return true;
	}
	if (sym == XKB_KEY_Hangul) {
		ko_flush(ko);
		ko->active = !ko->active;
		return true;
	}
	if (!ko->active)
		return false;

	switch (sym) {
	case XKB_KEY_Shift_L: case XKB_KEY_Shift_R:
	case XKB_KEY_Control_L: case XKB_KEY_Control_R:
	case XKB_KEY_Alt_L: case XKB_KEY_Alt_R:
	case XKB_KEY_Super_L: case XKB_KEY_Super_R:
	case XKB_KEY_Num_Lock: case XKB_KEY_Scroll_Lock:
	case XKB_KEY_Caps_Lock: case XKB_KEY_ISO_Level3_Shift:
		return false;
	case XKB_KEY_BackSpace:
		if (!shortcut && hangul_ic_backspace(ko->hic))
			return true;
		break;
	case XKB_KEY_Return: case XKB_KEY_KP_Enter:
		ko_flush(ko);
		if (ko->reset_enter)
			ko_reset(ko);
		return false;
	case XKB_KEY_Escape:
		/* vi 명령 모드 복귀 시 영문으로 돌아간다. */
		ko_flush(ko);
		ko_reset(ko);
		return false;
	}

	unsigned chord = mods & ~INPUT_LOCK_MASK;
	if (chord == INPUT_CONTROL_MASK && (sym == 'h' || sym == 'H') &&
	    ko_option("KMSCON_CTRL_H") && hangul_ic_backspace(ko->hic))
		return true;
	if (chord == INPUT_CONTROL_MASK && (sym == 'c' || sym == 'C') &&
	    ko_option("KMSCON_CTRL_C_ENGLISH")) {
		ko_reset(ko);
		return false;
	}
	if ((mods & INPUT_CONTROL_MASK) &&
	    (sym == 'c' || sym == 'C' || sym == 'u' || sym == 'U' || sym == '\\')) {
		hangul_ic_reset(ko->hic);
		return false;
	}
	if (!shortcut && ((sym >= 'a' && sym <= 'z') || (sym >= 'A' && sym <= 'Z'))) {
		/* Caps Lock은 무시하고 실제 Shift 상태로 쌍자음을 결정한다. */
		int ascii = (sym | 32) - ((mods & INPUT_SHIFT_MASK) ? 32 : 0);
		bool used = hangul_ic_process(ko->hic, ascii);
		commit(ko, hangul_ic_get_commit_string(ko->hic));
		return used;
	}
	ko_flush(ko);
	return false;
}
