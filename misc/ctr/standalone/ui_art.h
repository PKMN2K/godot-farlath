/**************************************************************************/
/*  ui_art.h                                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#ifndef UI_ART_H
#define UI_ART_H
#include <string.h>

// Runtime drawing uses RGBA8 sources and the existing RGB565 framebuffer.
static bool ui_blit(Pixel *dst, const uint8_t *src, int w, int h, int x, int y, int width, int height, bool flip) {
	if (!src || width <= 0 || height <= 0) {
		return false;
	}
	int right = min2(x + width, dst == top ? 400 : 320), last = min2(y + height, 240);
	// Scale each visible column once. The ARM11 would otherwise perform
	// a software division per destination pixel on the move selection page.
	int left = max2(x, 0);
	uint16_t columns[400];
	if (width != w) {
		for (int i = left; i < right; ++i) {
			columns[i] = (i - x) * w / width;
		}
	}
	for (int j = max2(y, 0); j < last; j++) {
		int sy = height == h ? j - y : (j - y) * h / height;
		const uint8_t *row = src + 4 * w * sy;
		for (int i = left; i < right; ++i) {
			int sx = width == w ? i - x : columns[i];
			const uint8_t *p = row + 4 * (flip ? w - 1 - sx : sx);
			unsigned a = p[3];
			if (!a) {
				continue;
			}
			Pixel *d = &dst[lcd_index(i, j)];
			unsigned r = p[0] >> 3, g = p[1] >> 2, b = p[2] >> 3;
			// The top HUD uses one-bit coverage over the 3D scene. Do not
			// blend a translucent edge against the transparent black key.
			if (dst == top && !*d) {
				if (a < 128) {
					continue;
				}
			} else if (a != 255) {
				r = (a * r + (255 - a) * (*d >> 11) + 127) / 255;
				g = (a * g + (255 - a) * ((*d >> 5) & 63) + 127) / 255;
				b = (a * b + (255 - a) * (*d & 31) + 127) / 255;
			}
			*d = (r << 11) | (g << 5) | b;
			if (!*d && dst == top) {
				*d = 1; // Zero is the transparent HUD key.
			}
		}
	}
	return true;
}
static bool ui_draw(Pixel *dst, int id, int x, int y, int width, int height, bool flip) {
	return ui_blit(dst, ui_pixels[id], ui_size[id][0], ui_size[id][1], x, y, width, height, flip);
}
static bool ui_put(Pixel *dst, int id, int x, int y) {
	return ui_draw(dst, id, x, y, ui_size[id][0], ui_size[id][1], false);
}

// Each battle plate starts on a separate, clear region of the upper
// HUD. Save only the immutable background, before names, HP or status.
// LCD columns are contiguous and run from the bottom to the top.
static bool ui_plate_background(bool ally, int x, int y) {
	static const uint8_t *sources[2];
	static Pixel columns[2][128][32];
	const int id = ally ? UI_ALLY : UI_FOE;
	if (!ui_pixels[id]) {
		return false;
	}
	if (x < 0 || y < 0 || x > 400 - 128 || y > 240 - 32 || ui_size[id][0] != 128 || ui_size[id][1] != 32) {
		return ui_put(top, id, x, y);
	}
	if (sources[ally] != ui_pixels[id]) {
		ui_put(top, id, x, y);
		for (int i = 0; i < 128; ++i) {
			memcpy(columns[ally][i], top + lcd_index(x + i, y + 31), 32 * sizeof(Pixel));
		}
		sources[ally] = ui_pixels[id];
	} else {
		for (int i = 0; i < 128; ++i) {
			memcpy(top + lcd_index(x + i, y + 31), columns[ally][i], 32 * sizeof(Pixel));
		}
	}
	return true;
}

static void ui_tile(Pixel *dst, int id, int x, int y, int w, int h) {
	if (!ui_pixels[id]) {
		return;
	}
	int sx = ui_size[id][0], sy = ui_size[id][1];
	for (int j = 0; j < h; j += sy) {
		for (int i = 0; i < w; i += sx) {
			ui_draw(dst, id, x + i, y + j, min2(w - i, sx), min2(h - j, sy), false);
		}
	}
}
static Pixel ui_text(int id, Pixel normal) {
	return ui_ink[id] == 1 ? WHITE : ui_ink[id] == 2 ? NIGHT
													 : normal;
}
static int ui_variant(int id, bool selected) {
	return selected && ui_pixels[id + 1] ? id + 1 : id;
}
static void ui_dialogue(void) {
	ui_tile(top, UI_TEXT_0, 19, 178, 362, 46);
	ui_tile(top, UI_TEXT_1, 19, 224, 362, 8);
	ui_put(top, UI_TEXT_2, 11, 224);
	ui_put(top, UI_TEXT_3, 381, 224);
	ui_tile(top, UI_TEXT_4, 11, 178, 8, 46);
	ui_tile(top, UI_TEXT_5, 381, 178, 8, 46);
	ui_tile(top, UI_TEXT_6, 19, 170, 362, 8);
	ui_put(top, UI_TEXT_7, 11, 170);
	ui_put(top, UI_TEXT_8, 381, 170);
	ui_put(top, UI_TALK, 6, 143);
}
// A 128-pixel side command bleeds 22 pixels beyond the touch screen.
// Use the same boundaries when composing the buttons and accepting taps.
enum { UI_BLEED = 22,
	UI_SIDE = 128 - UI_BLEED,
	UI_SIDE_Y = 176,
	UI_FIGHT_Y = 20,
	UI_RUN_Y = 190 };

// Fight is the first layer over a solid background. Mirror the finished
// columns before drawing text or the cursor so the return from a move
// does not have to composite the same 128 x 168 pixels twice.
static void mirror_fight_button(Pixel *lcd) {
	const int last = UI_FIGHT_Y + 168 - 1;
	for (int x = 32; x < 160; ++x) {
		memcpy(lcd + lcd_index(319 - x, last), lcd + lcd_index(x, last), 168 * sizeof(Pixel));
	}
}

// Control indices remain Fight, Bag, Party, Run in both battle engines.
static uint32_t ui_command_input(uint32_t keys, int tx, int ty, int *selected) {
	if (keys & KEY_TOUCH) {
		keys &= ~KEY_TOUCH;
		int hit = -1;
		if (tx >= 0 && tx < 320 && ty >= 0 && ty < 240) {
			if (ty >= UI_SIDE_Y && tx < UI_SIDE) {
				hit = 1;
			} else if (ty >= UI_SIDE_Y && tx >= 320 - UI_SIDE) {
				hit = 2;
			} else if (ty >= UI_RUN_Y && tx >= 110 && tx < 210) {
				hit = 3;
			} else if (ty >= 26 && ty < UI_FIGHT_Y + 168 && tx >= 32 && tx < 288) {
				hit = 0;
			}
		}
		if (hit >= 0) {
			*selected = hit;
			keys |= KEY_A;
		}
	} else if (keys & KEY_UP) {
		*selected = 0;
	} else if (keys & KEY_DOWN) {
		*selected = 3;
	} else if (keys & KEY_LEFT) {
		*selected = *selected == 2 ? 3 : 1;
	} else if (keys & KEY_RIGHT) {
		*selected = *selected == 1 ? 3 : 2;
	}
	return keys & ~(KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT);
}

#endif // UI_ART_H
