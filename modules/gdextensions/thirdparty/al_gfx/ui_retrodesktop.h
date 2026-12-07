/*
 * ui_retrodesktop.h - SeeOne's "Pixel Retro Desktop UI Kit" v1.0 (1X sprites
 * in retrodesktop_assets.h, 6x6 fonts in retrodesktop_font*.h).
 *
 * Shared by demo4 and demo3's Teal Desktop panel. Scenes are drawn at 1X on
 * a small canvas and scaled up with ui_blit_scaled().
 *
 * Windows of any size follow the kit's measured structure (1 px frame,
 * 10 px title band, 5 px strip, dark inner line, fill); title buttons,
 * widgets and icons are the kit's own sprites.
 *
 * Kit: https://seeone.itch.io/ (personal/commercial use, no redistribution
 * of the raw assets). Header-only; call rd_init() first and rd_exit() last.
 */

#ifndef UI_RETRODESKTOP_H
#define UI_RETRODESKTOP_H

#include "al_gfx.h"
#include "ui_image.h"
#include "retrodesktop_assets.h"
#include "retrodesktop_font6.h"
#include "retrodesktop_font_title_light.h"
#include "retrodesktop_font_title_shade.h"

/* ── Kit palette ───────────────────────────────────────────────────── */

#define RD_DESK      makecol(0x3A, 0x38, 0x58)
#define RD_CREAM     makecol(0xF2, 0xF0, 0xE5)
#define RD_INK       makecol(0x21, 0x21, 0x23)
#define RD_BLUE      makecol(0x4B, 0x80, 0xCA)
#define RD_FRAME     makecol(0xB8, 0xB5, 0xB9) /* active frame, also the title shade */
#define RD_FRAME_IN  makecol(0x64, 0x63, 0x65) /* inactive frame */
#define RD_TITLE_IN  makecol(0x43, 0x43, 0x6A)
#define RD_FILL_IN   makecol(0x86, 0x81, 0x88)

/* ── Sprites ───────────────────────────────────────────────────────── */

enum {
	RDS_COMPUTER, RDS_FOLDER, RDS_NOTEPAD, RDS_MAIL, RDS_GLOBE, RDS_TRASH, RDS_DOC, RDS_IMAGE, RDS_MUSIC,
	RDS_FLOPPY, RDS_LOCK, RDS_SETTINGS, RDS_CHECK_ON, RDS_CHECK_OFF, RDS_CHECK_X, RDS_RADIO_ON, RDS_RADIO_OFF,
	RDS_INPUT, RDS_STEPPER, RDS_PROGRESS, RDS_BTN_OK, RDS_BTN_CANCEL, RDS_BTN_YES, RDS_BTN_NO_DOWN,
	RDS_SCROLL_UP, RDS_SCROLL_TRACK, RDS_SCROLL_DOWN, RDS_DIALOG_WARNING, RDS_MEDIA, RDS_CURSOR,
	RDS_TITLEBTNS, RDS_TITLEBTNS_IN, RDS_DIALOG_ALERT, RDS_DISC, RDS_WINDOW, RDS_COUNT
};

static const EmbeddedImage *const rd_sprite_src[RDS_COUNT] = {
	&rd_icon_computer, &rd_icon_folder, &rd_icon_notepad, &rd_icon_mail, &rd_icon_globe, &rd_icon_trash,
	&rd_icon_doc, &rd_icon_image, &rd_icon_music, &rd_icon_floppy, &rd_icon_lock, &rd_icon_settings,
	&rd_checkbox_med_check, &rd_checkbox_med_empty, &rd_checkbox_med_cross, &rd_radio_med_toogleon,
	&rd_radio_med_toogleoff, &rd_inputfield_large, &rd_slider_50pct, &rd_loadingbar_50pct,
	&rd_button_rect_ok_idle, &rd_button_rect_cancel_idle, &rd_button_rect_yes_idle, &rd_button_rect_no_pressed,
	&rd_scrollbar1_up, &rd_scrollbar1_track, &rd_scrollbar1_down, &rd_dialog_warning, &rd_mediaplayer_window,
	&rd_cursor_arrow_fill, &rd_titlebtns_active, &rd_titlebtns_inactive, &rd_dialog_alert, &rd_icon_disc,
	&rd_icon_window,
};

static BITMAP *rd_spr[RDS_COUNT];

static inline void rd_init(void) {
	for (int i = 0; i < RDS_COUNT; i++)
		rd_spr[i] = ui_image_load(rd_sprite_src[i]);
}

static inline void rd_exit(void) {
	for (int i = 0; i < RDS_COUNT; i++) {
		destroy_bitmap(rd_spr[i]);
		rd_spr[i] = NULL;
	}
}

static inline void rd_put(BITMAP *b, int id, int x, int y) { ui_draw(b, rd_spr[id], x, y); }

/* ── Text ──────────────────────────────────────────────────────────── */

static inline void rd_text(BITMAP *b, const char *s, int x, int y, int c) { textout_ex(b, &rd6_font, s, x, y, c, -1); }
static inline int rd_text_w(const char *s) { return text_length(&rd6_font, s) - 1; /* no trailing gap */ }

/* Title font: light layer over its grey lower shade, as in the kit. */
static inline void rd_title_text(BITMAP *b, const char *s, int x, int y, int light, int shade) {
	textout_ex(b, &rdts_font, s, x, y, shade, -1);
	textout_ex(b, &rdtl_font, s, x, y, light, -1);
}

/* ── Windows ───────────────────────────────────────────────────────── */

typedef struct {
	int x, y, w, h;
} RdRect;

/* Content area inside a window frame. */
static inline RdRect rd_window_inner(int x, int y, int w, int h) {
	RdRect r = {x + 2, y + 17, w - 3, h - 18};
	return r;
}

/* Frame, 10 px title band, 5 px strip, dark line along the top and left of
 * the fill; title buttons at the right of the band (measured off the kit's
 * Windows_Small_Active / _Inactive). Returns the content area. */
static inline RdRect rd_window(BITMAP *b, int x, int y, int w, int h, const char *title, int active) {
	int frame = active ? RD_FRAME : RD_FRAME_IN;
	rectfill(b, x, y, x + w - 1, y + h - 1, frame);
	rectfill(b, x + 1, y + 1, x + w - 2, y + 10, active ? RD_BLUE : RD_TITLE_IN);
	hline(b, x + 1, y + 16, x + w - 2, RD_INK);
	vline(b, x + 1, y + 16, y + h - 2, RD_INK);
	rectfill(b, x + 2, y + 17, x + w - 2, y + h - 2, active ? RD_CREAM : RD_FILL_IN);
	rd_put(b, active ? RDS_TITLEBTNS : RDS_TITLEBTNS_IN, x + w - 28, y + 2);
	rd_title_text(b, title, x + 3, y + 2, active ? RD_CREAM : RD_FILL_IN, active ? RD_FRAME : RD_FRAME_IN);
	return rd_window_inner(x, y, w, h);
}

/* Vertical scrollbar from the kit's 16 px pieces, filling the right edge. */
static inline void rd_scrollbar(BITMAP *b, int x, int y, int h) {
	rd_put(b, RDS_SCROLL_UP, x, y);
	for (int ty = y + 16; ty < y + h - 16; ty += 16)
		ui_draw_part(b, rd_spr[RDS_SCROLL_TRACK], 0, 0, 16, MIN(16, y + h - 16 - ty), x, ty);
	rd_put(b, RDS_SCROLL_DOWN, x, y + h - 16);
}

/* Desktop icon centred on cx, label underneath in `color`. */
static inline void rd_desk_icon(BITMAP *b, int id, int cx, int y, const char *label, int color) {
	rd_put(b, id, cx - 8, y);
	rd_text(b, label, cx - rd_text_w(label) / 2, y + 18, color);
}

/* Icon with its label underneath, for file views (ink on the window fill). */
static inline void rd_file_icon(BITMAP *b, int id, int cx, int y, const char *label) {
	rd_desk_icon(b, id, cx, y, label, RD_INK);
}

#endif /* UI_RETRODESKTOP_H */
