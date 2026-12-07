/*
 * al_gui.c - Allegro 4.4.3 GUI engine (src/gui.c + src/guiproc.c, by Shawn
 * Hargreaves and the Allegro contributors) ported to al_gfx.
 *
 * Differences from Allegro:
 *   - hardware independent: no mouse/keyboard/timer/joystick drivers and no
 *     display-switch hooks. The GUI draws into gui_get_screen() and uses its
 *     size wherever Allegro used SCREEN_W/SCREEN_H.
 *   - input comes from an injected event queue (gui_input_*) and/or
 *     gui_poll_hook; each gui_poll() is one 20 ms tick of a virtual clock
 *     (Allegro's dclick timer + gui_timer). The "track the mouse while the
 *     button is held" loops poll it, and end as a release when scripted
 *     input runs out, so update_dialog() always returns.
 *   - drawing goes through the active GUI_THEME; the allegro theme
 *     (al_gui_theme_allegro.c) holds Allegro's original drawing code.
 *   - extended widget set (windows, tabs, popups, progress, ...).
 */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"

/* al_gfx implements these but does not declare them in al_gfx.h */
int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

/* ══ Unicode helpers missing from al_gfx (UTF-8 / ASCII subset) ═══════ */

static char gui_empty_string[] = "";
#define empty_string gui_empty_string

static int uisspace(int c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v' || c == 0x00A0; }
static int utolower(int c) { return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c; }
static int uisok(int c) { return c >= 0 && c <= 0x10FFFF; }

static int ugetat(const char *s, int index) {
	return ugetc(s + uoffset(s, index));
}

/* Insert character c before position index. The buffer must have room. */
static int uinsert(char *s, int index, int c) {
	int w = ucwidth(c);
	s += uoffset(s, index);
	memmove(s + w, s, strlen(s) + 1);
	usetc(s, c);
	return w;
}

/* Remove the character at position index. */
static int uremove(char *s, int index) {
	s += uoffset(s, index);
	int w = uwidth(s);
	memmove(s, s + w, strlen(s + w) + 1);
	return -w;
}


/* ══ Injected input ════════════════════════════════════════════════════ */

enum { EV_MOUSE, EV_WHEEL, EV_KEY, EV_SHIFTS, EV_WAIT };

typedef struct {
	int type, a, b, c;
	int motion; /* EV_MOUSE from gui_input_motion: may be coalesced */
} GUI_EVENT;


/* phases of a GUI_TRACK_FN (see gui_track), sent as MSG_TRACK's c */
enum { GUI_TRACK_STEP, GUI_TRACK_RELEASE, GUI_TRACK_ABORT };

#define KEYBUF_SIZE 256

/* ══ Instance state (GUI_CONTEXT) ══════════════════════════════════════ */

struct al_active_dialog_player { /* list of initialised dialog players */
	DIALOG_PLAYER *player;
	struct al_active_dialog_player *next;
};
struct GUI_MODAL;

struct GUI_CONTEXT {
	GUI_VARS v; /* first: gui_vars points here */
	BITMAP *gui_screen;
	/* injected input */
	GUI_EVENT *ev_queue;
	int ev_head, ev_tail, ev_cap;
	int vmouse_x, vmouse_y, vmouse_z, vmouse_b;
	int wait_ticks;
	/* > 0 while a widget tracks the held mouse: pending keys must not stop
	 * the event pump, or the release behind them is never seen. */
	int tracking_depth;
	/* > 0 inside a blocking loop (do_dialog, do_menu, alert, gui_track's
	 * fallback): only there does a held button let go once the script runs
	 * out, so those loops always end. A host feeding input frame by frame
	 * drains the queue every tick and must keep its button held. */
	int blocking_depth;
	int keybuf[KEYBUF_SIZE][2]; /* ascii, scancode */
	int key_head, key_tail;
	/* clock, double click */
	int gui_timer, dclick_status, dclick_time, gui_install_count;
	/* fonts */
	GUI_FONT font_override;
	const GUI_FONT *cur_font;
	/* players and menus */
	DIALOG_PLAYER *active_dialog_player;
	MENU_PLAYER *active_menu_player;
	int active_menu_player_zombie;
	struct al_active_dialog_player *first_active_dialog_player, *current_active_dialog_player;
	DIALOG_PLAYER *click_player; /* set while update_dialog sends MSG_CLICK */
	DIALOG_PLAYER *track_player;
	int track_handled, track_phase;
	int update_depth; /* > 0 while update_dialog runs (non-blocking popups) */
	/* pressed-part trackers of the drawn state */
	DIALOG *sb_pressed_obj;
	int sb_pressed_part;
	DIALOG *win_pressed_obj;
	int win_pressed_part;
	int popup_was_checked;
	int stepper_pressed;
	DIALOG *stepper_obj;
	int ignore_next_uchar; /* d_edit_proc */
	/* modal stack */
	struct GUI_MODAL *modals;
	int modal_n, modal_cap;
	int modal_busy; /* > 0 while gui_update runs a dialog: pops are deferred */
};

static int default_mouse_x(void);
static int default_mouse_y(void);
static int default_mouse_z(void);
static int default_mouse_b(void);

#define GUI_VARS_DEFAULTS                                                            \
	{NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,                     \
	 TRUE,                 /* mouse_focus: the focus follows the mouse */            \
	 255, 8, 0,            /* fg, mg, bg */                                          \
	 0,                    /* font_baseline */                                       \
	 300,                  /* menu_opening_delay (Allegro's default, ms) */          \
	 default_mouse_x, default_mouse_y, default_mouse_z, default_mouse_b,             \
	 TRUE,                 /* blocking_allowed */                                    \
	 NULL, 0, 0, NULL /* theme: none until gui_set_theme */}

static GUI_CONTEXT default_ctx = {.v = GUI_VARS_DEFAULTS};
GUI_VARS *gui_vars = &default_ctx.v;

#define gui_ctx ((GUI_CONTEXT *)gui_vars)
#define gui_screen                   (gui_ctx->gui_screen)
#define ev_queue                     (gui_ctx->ev_queue)
#define ev_head                      (gui_ctx->ev_head)
#define ev_tail                      (gui_ctx->ev_tail)
#define ev_cap                       (gui_ctx->ev_cap)
#define vmouse_x                     (gui_ctx->vmouse_x)
#define vmouse_y                     (gui_ctx->vmouse_y)
#define vmouse_z                     (gui_ctx->vmouse_z)
#define vmouse_b                     (gui_ctx->vmouse_b)
#define wait_ticks                   (gui_ctx->wait_ticks)
#define tracking_depth               (gui_ctx->tracking_depth)
#define blocking_depth               (gui_ctx->blocking_depth)
#define keybuf                       (gui_ctx->keybuf)
#define key_head                     (gui_ctx->key_head)
#define key_tail                     (gui_ctx->key_tail)
#define gui_timer                    (gui_ctx->gui_timer)
#define dclick_status                (gui_ctx->dclick_status)
#define dclick_time                  (gui_ctx->dclick_time)
#define gui_install_count            (gui_ctx->gui_install_count)
#define font_override                (gui_ctx->font_override)
#define cur_font                     (gui_ctx->cur_font)
#define active_dialog_player         (gui_ctx->active_dialog_player)
#define active_menu_player           (gui_ctx->active_menu_player)
#define active_menu_player_zombie    (gui_ctx->active_menu_player_zombie)
#define first_active_dialog_player   (gui_ctx->first_active_dialog_player)
#define current_active_dialog_player (gui_ctx->current_active_dialog_player)
#define click_player                 (gui_ctx->click_player)
#define track_player                 (gui_ctx->track_player)
#define track_handled                (gui_ctx->track_handled)
#define track_phase                  (gui_ctx->track_phase)
#define update_depth                 (gui_ctx->update_depth)
#define sb_pressed_obj               (gui_ctx->sb_pressed_obj)
#define sb_pressed_part              (gui_ctx->sb_pressed_part)
#define win_pressed_obj              (gui_ctx->win_pressed_obj)
#define win_pressed_part             (gui_ctx->win_pressed_part)
#define popup_was_checked            (gui_ctx->popup_was_checked)
#define stepper_pressed              (gui_ctx->stepper_pressed)
#define stepper_obj                  (gui_ctx->stepper_obj)
#define ignore_next_uchar            (gui_ctx->ignore_next_uchar)
#define modals                       (gui_ctx->modals)
#define modal_n                      (gui_ctx->modal_n)
#define modal_cap                    (gui_ctx->modal_cap)
#define modal_busy                   (gui_ctx->modal_busy)

/* ── target bitmap ── */

void gui_set_screen(BITMAP *bmp) { gui_screen = bmp; }
BITMAP *gui_get_screen(void) { return gui_screen ? gui_screen : screen; }

/* Size of the GUI target: replaces SCREEN_W / SCREEN_H. */
static int gui_w(void) { BITMAP *b = gui_get_screen(); return b ? b->w : 0; }
static int gui_h(void) { BITMAP *b = gui_get_screen(); return b ? b->h : 0; }

static void ev_push(int type, int a, int b, int c) {
	if (ev_tail == ev_cap) {
		if (ev_head > 0) {
			memmove(ev_queue, ev_queue + ev_head, (size_t)(ev_tail - ev_head) * sizeof(GUI_EVENT));
			ev_tail -= ev_head;
			ev_head = 0;
		}
		if (ev_tail == ev_cap) {
			int cap = ev_cap ? ev_cap * 2 : 64;
			GUI_EVENT *q = realloc(ev_queue, (size_t)cap * sizeof(GUI_EVENT));
			if (!q)
				return; /* out of memory: the event is dropped */
			ev_queue = q;
			ev_cap = cap;
		}
	}
	GUI_EVENT e = {type, a, b, c, 0};
	ev_queue[ev_tail++] = e;
}

void gui_input_motion(int x, int y, int b) {
	if (ev_tail > ev_head) {
		GUI_EVENT *last = &ev_queue[ev_tail - 1];
		if (last->type == EV_MOUSE && last->motion && last->c == b) {
			last->a = x;
			last->b = y;
			return;
		}
	}
	ev_push(EV_MOUSE, x, y, b);
	ev_queue[ev_tail - 1].motion = 1;
}

void gui_input_mouse(int x, int y, int b) { ev_push(EV_MOUSE, x, y, b); }
void gui_input_wheel(int dz) { ev_push(EV_WHEEL, dz, 0, 0); }
void gui_input_key(int scancode, int ascii) { ev_push(EV_KEY, scancode, ascii, 0); }
void gui_input_shifts(int kb_flags) { ev_push(EV_SHIFTS, kb_flags, 0, 0); }
void gui_input_wait(int ms) { ev_push(EV_WAIT, (ms + 19) / 20, 0, 0); }

void gui_input_click(int x, int y) {
	gui_input_mouse(x, y, 0);
	gui_input_mouse(x, y, 1);
	gui_input_mouse(x, y, 0);
}

/* scancode for a printable ASCII character (US layout), 0 if none */
static int ascii_to_scancode(int c) {
	if (c >= 'a' && c <= 'z') return KEY_A + (c - 'a');
	if (c >= 'A' && c <= 'Z') return KEY_A + (c - 'A');
	if (c >= '0' && c <= '9') return KEY_0 + (c - '0');
	switch (c) {
		case ' ': return KEY_SPACE;
		case '\r': case '\n': return KEY_ENTER;
		case '\t': return KEY_TAB;
		case 8: return KEY_BACKSPACE;
		case 27: return KEY_ESC;
		case '-': return KEY_MINUS;
		case '=': return KEY_EQUALS;
		case ',': return KEY_COMMA;
		case '.': return KEY_STOP;
		case '/': return KEY_SLASH;
		case ';': return KEY_COLON;
		default: return 0;
	}
}

void gui_input_text(const char *s) {
	int c;
	while ((c = ugetxc(&s)) != 0)
		gui_input_key(ascii_to_scancode(c), c);
}

void gui_input_reset(void) {
	ev_head = ev_tail = 0;
	key_head = key_tail = 0;
	wait_ticks = 0;
	vmouse_b = 0;
}

int gui_input_pending(void) {
	return (ev_tail - ev_head) + ((key_tail - key_head + KEYBUF_SIZE) % KEYBUF_SIZE) + wait_ticks;
}

static int default_mouse_x(void) { return vmouse_x; }
static int default_mouse_y(void) { return vmouse_y; }
static int default_mouse_z(void) { return vmouse_z; }
static int default_mouse_b(void) { return vmouse_b; }


/* ── keyboard buffer (Allegro's keyboard.c API) ── */

static void key_put(int ascii, int scancode) {
	int next = (key_tail + 1) % KEYBUF_SIZE;
	if (next == key_head)
		return; /* full */
	keybuf[key_tail][0] = ascii;
	keybuf[key_tail][1] = scancode;
	key_tail = next;
}

int keypressed(void) { return key_head != key_tail; }

int ureadkey(int *scancode) {
	if (!keypressed()) {
		if (scancode)
			*scancode = 0;
		return 0;
	}
	int a = keybuf[key_head][0], s = keybuf[key_head][1];
	key_head = (key_head + 1) % KEYBUF_SIZE;
	if (scancode)
		*scancode = s;
	return a;
}

int readkey(void) {
	int scan, a = ureadkey(&scan);
	return (scan << 8) | ((a <= 255) ? a : '^');
}

void simulate_ukeypress(int key, int scancode) { key_put(key, scancode); }
void simulate_keypress(int keycode) { key_put(keycode & 0xFF, keycode >> 8); }
void clear_keybuf(void) { key_head = key_tail = 0; }

int scancode_to_ascii(int scancode) {
	if (scancode >= KEY_A && scancode <= KEY_Z) return 'a' + (scancode - KEY_A);
	if (scancode >= KEY_0 && scancode <= KEY_9) return '0' + (scancode - KEY_0);
	if (scancode == KEY_SPACE) return ' ';
	return 0;
}

/* ══ Virtual clock: Allegro's dclick timer + gui_timer ═════════════════ */

static int gui_menu_delay_ticks(void) { return gui_menu_opening_delay >= 0 ? gui_menu_opening_delay / 20 : -1; }


#define DCLICK_START   0
#define DCLICK_RELEASE 1
#define DCLICK_AGAIN   2
#define DCLICK_NOT     3

/* dclick_check: double click checking timer routine (20 ms) */
static void dclick_check(void) {
	gui_timer++;

	if (dclick_status == DCLICK_START) { /* first click... */
		if (!gui_mouse_b()) {
			dclick_status = DCLICK_RELEASE; /* aah! released first */
			dclick_time = 0;
			return;
		}
	} else if (dclick_status == DCLICK_RELEASE) { /* wait for second click */
		if (gui_mouse_b()) {
			dclick_status = DCLICK_AGAIN; /* yes! the second click */
			dclick_time = 0;
			return;
		}
	} else
		return;

	/* timeout? */
	if (dclick_time++ > 10)
		dclick_status = DCLICK_NOT;
}

/* Apply queued events up to the next mouse change / wait; keys stop the
 * scan so they are consumed before later events. */
static void pump_events(void) {
	if (wait_ticks > 0) {
		wait_ticks--;
		return;
	}
	while (ev_head < ev_tail && (tracking_depth > 0 || !keypressed())) {
		GUI_EVENT e = ev_queue[ev_head++];
		switch (e.type) {
			case EV_MOUSE:
				vmouse_x = e.a;
				vmouse_y = e.b;
				vmouse_b = e.c;
				return;
			case EV_WHEEL:
				vmouse_z += e.a;
				return;
			case EV_KEY:
				key_put(e.b, e.a);
				break;
			case EV_SHIFTS:
				key_shifts = e.a;
				break;
			case EV_WAIT:
				wait_ticks = e.a > 0 ? e.a - 1 : 0;
				return;
		}
	}
}

/* Scripted input is used up: nothing queued, no keys, no hook. */
static int input_exhausted(void) {
	return !gui_poll_hook && ev_head >= ev_tail && !keypressed() && wait_ticks == 0;
}

void gui_poll(void) {
	if (gui_poll_hook)
		gui_poll_hook();
	pump_events();
	/* a tracking loop must not wait forever for a release that never comes */
	if (blocking_depth > 0 && input_exhausted())
		vmouse_b = 0;
	gui_time_ms += 20;
	if (gui_install_count > 0)
		dclick_check();
}

/* Number of idle updates do_dialog/do_menu run once input is exhausted, so
 * pending double-click waits and redraws settle. */
#define GUI_SETTLE_POLLS 16

/* ══ Fonts / text (gui_textout_ex) ═════════════════════════════════════ */

#define TM (gui_theme->m)

/* d_text_proc & co. may override the font with a FONT * in dp2 */

const GUI_FONT *gui_current_font(void) { return cur_font ? cur_font : &gui_theme->fonts[GUI_FONT_CONTROL]; }
static int cur_text_h(void) { return gui_font_height(gui_current_font()); }

static const GUI_FONT *push_font(FONT *f) {
	const GUI_FONT *old = cur_font;
	if (f) {
		font_override.font = f;
		font_override.aa = NULL;
		font_override.y_offset = 0;
		cur_font = &font_override;
	}
	return old;
}
static void pop_font(const GUI_FONT *old) { cur_font = old; }

const GUI_FONT *gui_set_current_font(const GUI_FONT *f) {
	const GUI_FONT *old = cur_font;
	cur_font = f;
	return old;
}

/* gui_textout_ex:
 *  Wrapper function for drawing text to the screen, which interprets the
 *  & character as an underbar for displaying keyboard shortcuts. Returns
 *  the width of the output string in pixels.
 */
int gui_textout_ex(BITMAP *bmp, const char *s, int x, int y, int color, int bg, int centre) {
	char tmp[1024];
	int hline_pos = -1;
	int len = 0;
	int in_pos = 0;
	int out_pos = 0;
	int pix_len, c;
	const GUI_FONT *f = gui_current_font();
	ASSERT(s);

	while (((c = ugetc(s + in_pos)) != 0) && (out_pos + ucwidth(c) <= (int)sizeof(tmp) - ucwidth(0))) {
		if (c == '&') {
			in_pos += uwidth(s + in_pos);
			c = ugetc(s + in_pos);
			if (c == '&') {
				out_pos += usetc(tmp + out_pos, '&');
				in_pos += uwidth(s + in_pos);
				len++;
			} else
				hline_pos = len;
		} else {
			out_pos += usetc(tmp + out_pos, c);
			in_pos += uwidth(s + in_pos);
			len++;
		}
	}
	usetc(tmp + out_pos, 0);
	pix_len = gui_font_width(f, tmp);

	if (centre)
		x -= pix_len / 2;

	if (bmp) {
		gui_font_text_ex(bmp, f, tmp, x, y, color, bg);
		if (hline_pos >= 0) {
			c = ugetat(tmp, hline_pos);
			usetat(tmp, hline_pos, 0);
			hline_pos = gui_font_width(f, tmp);
			c = usetc(tmp, c);
			usetc(tmp + c, 0);
			c = gui_font_width(f, tmp);
			hline(bmp, x + hline_pos, y + f->y_offset + gui_font_height(f) - gui_font_baseline,
			      x + hline_pos + c - 1, color);
		}
	}
	return pix_len;
}

/* gui_strlen: length of a string in pixels, ignoring '&' characters. */
int gui_strlen(const char *s) {
	ASSERT(s);
	return gui_textout_ex(NULL, s, 0, 0, 0, 0, 0);
}

/* text width / height in the menu font */
static int menu_strlen(const char *s) {
	const GUI_FONT *old = cur_font;
	cur_font = &gui_theme->fonts[GUI_FONT_MENU];
	int w = gui_strlen(s);
	cur_font = old;
	return w;
}

/* ══ Dialog engine (gui.c) ═════════════════════════════════════════════ */



static int shutdown_single_menu(MENU_PLAYER *, int *);

/* position_dialog: moves all the objects in a dialog to the specified position. */
void position_dialog(DIALOG *dialog, int x, int y) {
	int min_x = INT_MAX;
	int min_y = INT_MAX;
	int xc, yc;
	int c;
	ASSERT(dialog);

	for (c = 0; dialog[c].proc; c++) {
		if (dialog[c].x < min_x)
			min_x = dialog[c].x;
		if (dialog[c].y < min_y)
			min_y = dialog[c].y;
	}

	xc = min_x - x;
	yc = min_y - y;

	for (c = 0; dialog[c].proc; c++) {
		dialog[c].x -= xc;
		dialog[c].y -= yc;
	}
}

/* centre_dialog: centres the dialog in the GUI target bitmap. */
void centre_dialog(DIALOG *dialog) {
	int min_x = INT_MAX;
	int min_y = INT_MAX;
	int max_x = INT_MIN;
	int max_y = INT_MIN;
	int xc, yc;
	int c;
	ASSERT(dialog);

	for (c = 0; dialog[c].proc; c++) {
		if (dialog[c].x < min_x) min_x = dialog[c].x;
		if (dialog[c].y < min_y) min_y = dialog[c].y;
		if (dialog[c].x + dialog[c].w > max_x) max_x = dialog[c].x + dialog[c].w;
		if (dialog[c].y + dialog[c].h > max_y) max_y = dialog[c].y + dialog[c].h;
	}

	xc = (gui_w() - (max_x - min_x)) / 2 - min_x;
	yc = (gui_h() - (max_y - min_y)) / 2 - min_y;

	for (c = 0; dialog[c].proc; c++) {
		dialog[c].x += xc;
		dialog[c].y += yc;
	}
}

/* set_dialog_color: sets the fg and bg colours of all the objects in a dialog. */
void set_dialog_color(DIALOG *dialog, int fg, int bg) {
	ASSERT(dialog);
	for (int c = 0; dialog[c].proc; c++) {
		dialog[c].fg = fg;
		dialog[c].bg = bg;
	}
}

/* find_dialog_focus: index of the object with the input focus, or -1. */
int find_dialog_focus(DIALOG *dialog) {
	ASSERT(dialog);
	for (int c = 0; dialog[c].proc; c++)
		if (dialog[c].flags & D_GOTFOCUS)
			return c;
	return -1;
}

/* object_message: sends a message to a widget. */
int object_message(DIALOG *dialog, int msg, int c) {
	int ret;
	ASSERT(dialog);

	if (msg == MSG_DRAW && ((dialog->flags & D_HIDDEN) || !gui_theme))
		return D_O_K; /* hidden, or no theme to draw with */

	ret = dialog->proc(msg, dialog, c);

	if (ret & D_REDRAWME) {
		dialog->flags |= D_DIRTY;
		ret &= ~D_REDRAWME;
	}
	return ret;
}

/* dialog_message: sends a message to all the objects in a dialog. */
int dialog_message(DIALOG *dialog, int msg, int c, int *obj) {
	int count, res, r, force, try;
	DIALOG *menu_dialog = NULL;
	ASSERT(dialog);

	force = ((msg == MSG_START) || (msg == MSG_END) || (msg >= MSG_USER));
	res = D_O_K;

	/* If a menu spawned by a d_menu_proc object is active, send the message
	 * to the d_menu_proc object first (see gui.c). */
	if (active_menu_player) {
		try = 2;
		menu_dialog = active_menu_player->dialog;
	} else
		try = 1;

	for (; try > 0; try--) {
		for (count = 0; dialog[count].proc; count++) {
			if ((try == 2) && (&dialog[count] != menu_dialog))
				continue;

			if ((force) || (!(dialog[count].flags & D_HIDDEN))) {
				r = object_message(&dialog[count], msg, c);

				if (r != D_O_K) {
					res |= r;
					if (obj)
						*obj = count;
				}

				if ((msg == MSG_IDLE) && (dialog[count].flags & (D_DIRTY | D_HIDDEN)) == D_DIRTY) {
					dialog[count].flags &= ~D_DIRTY;
					object_message(dialog + count, MSG_DRAW, 0);
				}
			}
		}
		if (active_menu_player)
			break;
	}
	return res;
}

/* broadcast_dialog_message: broadcasts a message to the active dialog. */
int broadcast_dialog_message(int msg, int c) {
	int nowhere;
	if (active_dialog)
		return dialog_message(active_dialog, msg, c, &nowhere);
	return D_O_K;
}

/* find_mouse_object: finds which object the mouse is on top of. */
static int find_mouse_object(DIALOG *d) {
	int mouse_object = -1;
	int res;
	ASSERT(d);

	for (int c = 0; d[c].proc; c++) {
		if ((gui_mouse_x() >= d[c].x) && (gui_mouse_y() >= d[c].y) && (gui_mouse_x() < d[c].x + d[c].w) &&
		    (gui_mouse_y() < d[c].y + d[c].h) && (!(d[c].flags & (D_HIDDEN | D_DISABLED)))) {
			/* check if this object wants the mouse */
			res = object_message(d + c, MSG_WANTMOUSE, 0);
			if (!(res & D_DONTWANTMOUSE))
				mouse_object = c;
		}
	}
	return mouse_object;
}

/* offer_focus: offers the input focus to a particular object. */
/* Margin around an object that its drawing may spill into (focus rings,
 * default-button rings, shadows: documented as +-3 px, a little more here). */
#define GUI_SPILL 4

/* redraw_around:
 *  Repaints the area of dialog[obj] grown by GUI_SPILL: every visible object
 *  that overlaps it is drawn again, in dialog order, so a focus ring drawn
 *  outside the object is erased. Themes may reset the clip rectangle, so the
 *  objects draw into a scratch copy and only the area is copied back.
 */
static int redraw_around(DIALOG *dialog, int obj) {
	BITMAP *scr = gui_get_screen();
	DIALOG *o = dialog + obj;
	int res = D_O_K;
	int x0 = MAX(0, o->x - GUI_SPILL), y0 = MAX(0, o->y - GUI_SPILL);
	if (!scr)
		return object_message(o, MSG_DRAW, 0);
	int x1 = MIN(scr->w - 1, o->x + o->w - 1 + GUI_SPILL), y1 = MIN(scr->h - 1, o->y + o->h - 1 + GUI_SPILL);
	if (x1 < x0 || y1 < y0)
		return D_O_K;
	BITMAP *tmp = create_bitmap_ex(bitmap_color_depth(scr), scr->w, scr->h);
	if (!tmp)
		return object_message(o, MSG_DRAW, 0);
	blit(scr, tmp, x0, y0, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
	BITMAP *saved = gui_screen;
	gui_screen = tmp;
	for (int i = 0; dialog[i].proc; i++) {
		DIALOG *d = dialog + i;
		if (d->flags & D_HIDDEN)
			continue;
		/* zero-sized objects (clear, desktop at 0x0, menus before MSG_START) cover everything */
		int whole = (d->w <= 0 || d->h <= 0);
		if (whole || (d->x <= x1 && d->x + d->w - 1 >= x0 && d->y <= y1 && d->y + d->h - 1 >= y0))
			res |= object_message(d, MSG_DRAW, 0);
	}
	gui_screen = saved;
	blit(tmp, scr, x0, y0, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
	destroy_bitmap(tmp);
	return res;
}

int offer_focus(DIALOG *dialog, int obj, int *focus_obj, int force) {
	int res = D_O_K;
	ASSERT(dialog);
	ASSERT(focus_obj);

	if ((obj == *focus_obj) || ((obj >= 0) && (dialog[obj].flags & (D_HIDDEN | D_DISABLED))))
		return D_O_K;

	/* check if object wants the focus */
	if (obj >= 0) {
		res = object_message(dialog + obj, MSG_WANTFOCUS, 0);
		if (res & D_WANTFOCUS)
			res ^= D_WANTFOCUS;
		else
			obj = -1;
	}

	if ((obj >= 0) || (force)) {
		/* take focus away from old object */
		if (*focus_obj >= 0) {
			res |= object_message(dialog + *focus_obj, MSG_LOSTFOCUS, 0);
			if (res & D_WANTFOCUS) {
				if (obj < 0)
					return D_O_K;
				else
					res &= ~D_WANTFOCUS;
			}
			dialog[*focus_obj].flags &= ~D_GOTFOCUS;
			res |= redraw_around(dialog, *focus_obj);
		}

		*focus_obj = obj;

		/* give focus to new object */
		if (obj >= 0) {
			dialog[obj].flags |= D_GOTFOCUS;
			res |= object_message(dialog + obj, MSG_GOTFOCUS, 0);
			res |= object_message(dialog + obj, MSG_DRAW, 0);
		}
	}
	return res;
}

#define MAX_OBJECTS 512

typedef struct OBJ_LIST {
	int index;
	int diff;
} OBJ_LIST;

/* Weight ratio between the orthogonal direction and the main direction
   when calculating the distance for the focus algorithm. */
#define DISTANCE_RATIO 8

/* Maximum size (in objects) of a dialog array, for tab wrap-around. */
#define MAX_SIZE 0x10000

enum axis { X_AXIS, Y_AXIS };

static int obj_list_cmp(const void *e1, const void *e2) {
	return (((const OBJ_LIST *)e1)->diff - ((const OBJ_LIST *)e2)->diff);
}

/* cmp_tab: comparison function for tab key movement (array order). */
static int cmp_tab(const DIALOG *d1, const DIALOG *d2) {
	int ret = (int)(d2 - d1);
	/* Wrap around if d2 is before d1 in the dialog array. */
	if (ret < 0)
		ret += MAX_SIZE;
	return ret;
}

/* cmp_shift_tab: comparison function for shift+tab key movement. */
static int cmp_shift_tab(const DIALOG *d1, const DIALOG *d2) {
	int ret = (int)(d1 - d2);
	if (ret < 0)
		ret += MAX_SIZE;
	return ret;
}

/* min_dist: minimum weighted distance between dialogs d1 and d2. */
static int min_dist(const DIALOG *d1, const DIALOG *d2, enum axis main_axis, int bias) {
	int x_left = d1->x - d2->x - d2->w + 1;
	int x_right = d2->x - d1->x - d1->w + 1;
	int y_top = d1->y - d2->y - d2->h + 1;
	int y_bottom = d2->y - d1->y - d1->h + 1;

	if (main_axis == X_AXIS) {
		x_left -= bias;
		x_right += bias;
		y_top *= DISTANCE_RATIO;
		y_bottom *= DISTANCE_RATIO;
	} else {
		x_left *= DISTANCE_RATIO;
		x_right *= DISTANCE_RATIO;
		y_top -= bias;
		y_bottom += bias;
	}

	if (x_left > 0) { /* d2 is left of d1 */
		if (y_top > 0) return x_left + y_top;
		else if (y_bottom > 0) return x_left + y_bottom;
		else return x_left;
	} else if (x_right > 0) { /* d2 is right of d1 */
		if (y_top > 0) return x_right + y_top;
		else if (y_bottom > 0) return x_right + y_bottom;
		else return x_right;
	} else if (y_top > 0) /* horizontally overlapping, d2 above */
		return y_top;
	else if (y_bottom > 0)
		return y_bottom;
	else
		return 0;
}

static int cmp_right(const DIALOG *d1, const DIALOG *d2) {
	int bias = (d2->x < d1->x + d1->w) ? +gui_w() : 0;
	return min_dist(d1, d2, X_AXIS, bias);
}

static int cmp_left(const DIALOG *d1, const DIALOG *d2) {
	int bias = (d2->x + d2->w > d1->x) ? -gui_w() : 0;
	return min_dist(d1, d2, X_AXIS, bias);
}

static int cmp_down(const DIALOG *d1, const DIALOG *d2) {
	int bias = (d2->y < d1->y + d1->h) ? +gui_h() : 0;
	return min_dist(d1, d2, Y_AXIS, bias);
}

static int cmp_up(const DIALOG *d1, const DIALOG *d2) {
	int bias = (d2->y + d2->h > d1->y) ? -gui_h() : 0;
	return min_dist(d1, d2, Y_AXIS, bias);
}

/* move_focus: handles arrow key and tab movement through a dialog. */
static int move_focus(DIALOG *d, int ascii, int scan, int *focus_obj) {
	int (*cmp)(const DIALOG *d1, const DIALOG *d2);
	OBJ_LIST obj[MAX_OBJECTS];
	int obj_count = 0;
	int fobj, c;
	int res = D_O_K;

	switch (scan) {
		case KEY_TAB: cmp = (ascii == '\t') ? cmp_tab : cmp_shift_tab; break;
		case KEY_RIGHT: cmp = cmp_right; break;
		case KEY_LEFT: cmp = cmp_left; break;
		case KEY_DOWN: cmp = cmp_down; break;
		case KEY_UP: cmp = cmp_up; break;
		default: return D_O_K;
	}

	for (c = 0; d[c].proc; c++) {
		if (((*focus_obj < 0) || (c != *focus_obj)) && !(d[c].flags & (D_DISABLED | D_HIDDEN))) {
			obj[obj_count].index = c;
			if (*focus_obj >= 0)
				obj[obj_count].diff = cmp(d + *focus_obj, d + c);
			else
				obj[obj_count].diff = c;
			obj_count++;
			if (obj_count >= MAX_OBJECTS)
				break;
		}
	}

	qsort(obj, (size_t)obj_count, sizeof(OBJ_LIST), obj_list_cmp);

	fobj = *focus_obj;
	for (c = 0; c < obj_count; c++) {
		res |= offer_focus(d, obj[c].index, focus_obj, FALSE);
		if (fobj != *focus_obj)
			break;
	}
	return res;
}

#define MESSAGE(i, msg, c)                              \
	{                                                   \
		r = object_message(player->dialog + i, msg, c); \
		if (r != D_O_K) {                               \
			player->res |= r;                           \
			player->obj = i;                            \
		}                                               \
	}

/* ── mouse tracking without blocking ──
 * Allegro's widgets ran `while (mouse held) { step; poll; } finish;` inside
 * MSG_CLICK. gui_track runs the first step and hands the rest to the dialog
 * player (one step per update_dialog, finish on release), so update_dialog
 * always returns after one tick. Outside update_dialog's MSG_CLICK (a proc
 * sending MSG_CLICK itself, direct object_message calls) it falls back to
 * the original loop. */
typedef int (*GUI_TRACK_FN)(DIALOG *d, int *s, void *ptr, int phase);

static int gui_track(DIALOG *d, GUI_TRACK_FN fn, int *s, void *ptr) {
	DIALOG_PLAYER *p = click_player;
	click_player = NULL; /* one capture per click */
	if (p && !p->capture_obj && gui_mouse_b()) {
		fn(d, s, ptr, GUI_TRACK_STEP);
		memcpy(p->capture_state, s, sizeof(p->capture_state));
		p->capture_fn = fn;
		p->capture_ptr = ptr;
		p->capture_obj = d;
		return D_O_K;
	}
	/* a click sent outside the player (object_message from a proc): the
	 * old blocking loop, unless blocking is off, then one step only */
	if (!gui_blocking_allowed) {
		if (gui_mouse_b())
			fn(d, s, ptr, GUI_TRACK_STEP);
		return fn(d, s, ptr, GUI_TRACK_RELEASE);
	}
	tracking_depth++;
	blocking_depth++;
	while (gui_mouse_b()) {
		fn(d, s, ptr, GUI_TRACK_STEP);
		gui_poll();
	}
	tracking_depth--;
	blocking_depth--;
	return fn(d, s, ptr, GUI_TRACK_RELEASE);
}

/* MSG_TRACK: the captured object's proc forwards it here (through any
 * wrapper procs, which so see the release result as they saw MSG_CLICK's). */

int gui_track_message(DIALOG *d, int phase) {
	DIALOG_PLAYER *p = track_player;
	if (!p || p->capture_obj != d || track_handled)
		return D_O_K;
	/* the phase track_deliver sent: a wrapper may have passed another c */
	phase = track_phase;
	track_handled = TRUE;
	if (phase != GUI_TRACK_STEP)
		p->capture_obj = NULL;
	return p->capture_fn(d, p->capture_state, p->capture_ptr, phase);
}

/* Send one tracking step / the release / an abort to the captured object;
 * a proc that doesn't pass MSG_TRACK on gets its track function called
 * directly. */
static int track_deliver(DIALOG_PLAYER *player, int phase) {
	DIALOG *d = player->capture_obj;
	DIALOG_PLAYER *old_p = track_player;
	int old_h = track_handled, old_ph = track_phase, r;
	track_player = player;
	track_handled = FALSE;
	track_phase = phase;
	r = object_message(d, MSG_TRACK, phase);
	if (!track_handled) {
		if (phase != GUI_TRACK_STEP)
			player->capture_obj = NULL;
		r = player->capture_fn(d, player->capture_state, player->capture_ptr, phase);
	}
	track_player = old_p;
	track_handled = old_h;
	track_phase = old_ph;
	return phase == GUI_TRACK_STEP ? D_O_K : r;
}

/* do_dialog:
 *  The basic dialog manager. Returns the index of the object which caused
 *  it to exit, or -1 when it was closed with ESC or the injected input ran
 *  out (with no gui_poll_hook installed).
 */
static int do_dialog_run(DIALOG *dialog, int focus_obj) {
	DIALOG_PLAYER *player;
	int idle = 0, gave_up = FALSE;
	ASSERT(dialog);
	if (!gui_blocking_allowed)
		return -1; /* a host steps dialogs with gui_push_dialog / gui_update */

	player = init_dialog(dialog, focus_obj);
	if (!player)
		return -1;

	while (update_dialog(player)) {
		if (input_exhausted() && !active_menu_player_zombie) {
			if (++idle > GUI_SETTLE_POLLS) {
				gave_up = TRUE;
				break;
			}
		} else
			idle = 0;
	}

	int ret = shutdown_dialog(player);
	return gave_up ? -1 : ret;
}

int do_dialog(DIALOG *dialog, int focus_obj) {
	int ret;
	blocking_depth++;
	ret = do_dialog_run(dialog, focus_obj);
	blocking_depth--;
	return ret;
}

/* popup_dialog: like do_dialog(), but restores what was under the dialog. */
int popup_dialog(DIALOG *dialog, int focus_obj) {
	BITMAP *bmp;
	BITMAP *gui_bmp;
	int ret;
	ASSERT(dialog);
	if (!gui_blocking_allowed)
		return -1;

	gui_bmp = gui_get_screen();
	bmp = gui_bmp ? create_bitmap_ex(bitmap_color_depth(gui_bmp), dialog->w, dialog->h) : NULL;
	if (bmp)
		blit(gui_bmp, bmp, dialog->x, dialog->y, 0, 0, dialog->w, dialog->h);

	ret = do_dialog(dialog, focus_obj);

	if (bmp) {
		blit(bmp, gui_bmp, 0, 0, dialog->x, dialog->y, dialog->w, dialog->h);
		destroy_bitmap(bmp);
	}
	return ret;
}

static int refresh_theme(void);

/* init_dialog: sets up a dialog, returning a player for update_dialog(). */
DIALOG_PLAYER *init_dialog(DIALOG *dialog, int focus_obj) {
	DIALOG_PLAYER *player;
	BITMAP *gui_bmp = gui_get_screen();
	struct al_active_dialog_player *n;
	int c;
	ASSERT(dialog);

	if (!refresh_theme())
		return NULL; /* no theme selected: nothing to draw with */

	/* close any menu opened by a d_menu_proc */
	if (active_menu_player)
		object_message(active_menu_player->dialog, MSG_LOSTMOUSE, 0);

	player = malloc(sizeof(DIALOG_PLAYER));
	if (!player)
		return NULL;

	/* append player to the list */
	n = malloc(sizeof(struct al_active_dialog_player));
	if (!n) {
		free(player);
		return NULL;
	}

	n->next = NULL;
	n->player = player;

	if (!current_active_dialog_player) {
		current_active_dialog_player = first_active_dialog_player = n;
	} else {
		current_active_dialog_player->next = n;
		current_active_dialog_player = n;
	}

	player->res = D_REDRAW;
	player->joy_on = FALSE;
	player->click_wait = FALSE;
	player->dialog = dialog;
	player->capture_obj = NULL;
	player->capture_fn = NULL;
	player->capture_ptr = NULL;
	player->obj = -1;
	player->mouse_obj = -1;
	player->mouse_oz = gui_mouse_z();
	player->mouse_b = gui_mouse_b();

	/* set up the global dialog pointer */
	active_dialog_player = player;
	active_dialog = dialog;

	/* set up dclick checking (driven by gui_poll) */
	if (gui_install_count <= 0)
		gui_install_count = 1;
	else
		gui_install_count++;

	/* initialise the dialog */
	if (gui_bmp) {
		set_clip_rect(gui_bmp, 0, 0, gui_bmp->w - 1, gui_bmp->h - 1);
		set_clip_state(gui_bmp, TRUE);
	}
	player->res |= dialog_message(dialog, MSG_START, 0, &player->obj);

	player->mouse_obj = find_mouse_object(dialog);
	if (player->mouse_obj >= 0)
		dialog[player->mouse_obj].flags |= D_GOTMOUSE;

	for (c = 0; dialog[c].proc; c++)
		dialog[c].flags &= ~D_GOTFOCUS;

	if (focus_obj >= 0)
		c = focus_obj;
	else
		c = player->mouse_obj;

	if ((c >= 0) && ((object_message(dialog + c, MSG_WANTFOCUS, 0)) & D_WANTFOCUS)) {
		dialog[c].flags |= D_GOTFOCUS;
		player->focus_obj = c;
	} else
		player->focus_obj = -1;

	return player;
}

/* check_for_redraw: checks whether any parts of the dialog need redrawing. */
static void check_for_redraw(DIALOG_PLAYER *player) {
	struct al_active_dialog_player *iter;
	int c, r;
	ASSERT(player);

	if (player->res & D_REDRAW_ALL) {
		for (iter = first_active_dialog_player; iter != current_active_dialog_player; iter = iter->next)
			dialog_message(iter->player->dialog, MSG_DRAW, 0, NULL);

		player->res &= ~D_REDRAW_ALL;
		player->res |= D_REDRAW;
	}

	if (player->res & D_REDRAW) {
		player->res ^= D_REDRAW;
		player->res |= dialog_message(player->dialog, MSG_DRAW, 0, &player->obj);
	}

	for (c = 0; player->dialog[c].proc; c++) {
		if ((player->dialog[c].flags & (D_DIRTY | D_HIDDEN)) == D_DIRTY) {
			player->dialog[c].flags &= ~D_DIRTY;
			MESSAGE(c, MSG_DRAW, 0);
		}
	}
}

/* update_dialog:
 *  Updates the status of a dialog object returned by init_dialog(),
 *  returning TRUE if it is still active or FALSE if it has finished.
 *  Each call is one poll (20 ms tick) of the injected input.
 */
static int update_dialog_tick(DIALOG_PLAYER *player);

int update_dialog(DIALOG_PLAYER *player) {
	int ret;
	if (!player)
		return FALSE; /* init_dialog failed (no theme) */

	if (player->capture_obj)
		tracking_depth++;
	gui_poll();
	if (player->capture_obj)
		tracking_depth--;

	update_depth++;
	ret = update_dialog_tick(player);
	update_depth--;
	return ret;
}

/* The body of update_dialog after the poll. */
static int update_dialog_tick(DIALOG_PLAYER *player) {
	int c, cascii, cscan, ccombo, r, ret, nowhere, z;
	int new_mouse_b;

	/* redirect to update_menu() whenever a menu is activated */
	if (active_menu_player) {
		if (!active_menu_player_zombie) {
			if (update_menu(active_menu_player))
				return TRUE;
		}

		/* make sure all buttons are released before folding the menu */
		if (gui_mouse_b()) {
			active_menu_player_zombie = TRUE;
			return TRUE;
		} else {
			active_menu_player_zombie = FALSE;

			for (c = 0; player->dialog[c].proc; c++)
				if (&player->dialog[c] == active_menu_player->dialog)
					break;
			ASSERT(player->dialog[c].proc);

			MESSAGE(c, MSG_LOSTMOUSE, 0);
			goto getout;
		}
	}

	if (player->res & D_CLOSE)
		return FALSE;

	/* a widget tracking the held button: one step per update, as one
	 * iteration of the Allegro loop; on release its finish code runs and
	 * the update continues where the loop used to return to */
	if (player->capture_obj) {
		DIALOG *d = player->capture_obj;
		if (gui_mouse_b()) {
			track_deliver(player, GUI_TRACK_STEP);
			return TRUE;
		}
		r = track_deliver(player, GUI_TRACK_RELEASE);
		if (r != D_O_K) {
			player->res |= r;
			player->obj = (int)(d - player->dialog);
		}
		if (player->res == D_O_K)
			player->click_wait = TRUE;
		goto after_click;
	}

	/* deal with mouse buttons presses and releases */
	new_mouse_b = gui_mouse_b();
	if (new_mouse_b != player->mouse_b) {
		player->res |= offer_focus(player->dialog, player->mouse_obj, &player->focus_obj, FALSE);

		if (player->mouse_obj >= 0) {
			/* send press and release messages */
			if ((new_mouse_b & 1) && !(player->mouse_b & 1))
				MESSAGE(player->mouse_obj, MSG_LPRESS, new_mouse_b);
			if (!(new_mouse_b & 1) && (player->mouse_b & 1))
				MESSAGE(player->mouse_obj, MSG_LRELEASE, new_mouse_b);

			if ((new_mouse_b & 4) && !(player->mouse_b & 4))
				MESSAGE(player->mouse_obj, MSG_MPRESS, new_mouse_b);
			if (!(new_mouse_b & 4) && (player->mouse_b & 4))
				MESSAGE(player->mouse_obj, MSG_MRELEASE, new_mouse_b);

			if ((new_mouse_b & 2) && !(player->mouse_b & 2))
				MESSAGE(player->mouse_obj, MSG_RPRESS, new_mouse_b);
			if (!(new_mouse_b & 2) && (player->mouse_b & 2))
				MESSAGE(player->mouse_obj, MSG_RRELEASE, new_mouse_b);

			player->mouse_b = new_mouse_b;
		} else
			player->res |= dialog_message(player->dialog, MSG_IDLE, 0, &nowhere);
	}

	/* are we dealing with a mouse click? */
	if (player->click_wait) {
		if ((ABS(player->mouse_ox - gui_mouse_x()) > 8) || (ABS(player->mouse_oy - gui_mouse_y()) > 8))
			dclick_status = DCLICK_NOT;

		/* waiting... */
		if ((dclick_status != DCLICK_AGAIN) && (dclick_status != DCLICK_NOT)) {
			player->res |= dialog_message(player->dialog, MSG_IDLE, 0, &nowhere);
			check_for_redraw(player);
			return TRUE;
		}

		player->click_wait = FALSE;

		/* double click! */
		if ((dclick_status == DCLICK_AGAIN) && (player->mouse_obj >= 0) &&
		    (gui_mouse_x() >= player->dialog[player->mouse_obj].x) &&
		    (gui_mouse_y() >= player->dialog[player->mouse_obj].y) &&
		    (gui_mouse_x() <= player->dialog[player->mouse_obj].x + player->dialog[player->mouse_obj].w) &&
		    (gui_mouse_y() <= player->dialog[player->mouse_obj].y + player->dialog[player->mouse_obj].h)) {
			MESSAGE(player->mouse_obj, MSG_DCLICK, 0);
		}

		goto getout;
	}

	player->res &= ~D_USED_CHAR;

	/* need to give the input focus to someone? */
	if (player->res & D_WANTFOCUS) {
		player->res ^= D_WANTFOCUS;
		player->res |= offer_focus(player->dialog, player->obj, &player->focus_obj, FALSE);
	}

	/* has mouse object changed? */
	c = find_mouse_object(player->dialog);
	if (c != player->mouse_obj) {
		if (player->mouse_obj >= 0) {
			player->dialog[player->mouse_obj].flags &= ~D_GOTMOUSE;
			MESSAGE(player->mouse_obj, MSG_LOSTMOUSE, 0);
		}
		if (c >= 0) {
			player->dialog[c].flags |= D_GOTMOUSE;
			MESSAGE(c, MSG_GOTMOUSE, 0);
		}
		player->mouse_obj = c;

		/* move the input focus as well? */
		if ((gui_mouse_focus) && (player->mouse_obj != player->focus_obj))
			player->res |= offer_focus(player->dialog, player->mouse_obj, &player->focus_obj, TRUE);
	}

	/* deal with mouse button clicks */
	if (new_mouse_b) {
		player->res |= offer_focus(player->dialog, player->mouse_obj, &player->focus_obj, FALSE);

		if (player->mouse_obj >= 0) {
			dclick_time = 0;
			dclick_status = DCLICK_START;
			player->mouse_ox = gui_mouse_x();
			player->mouse_oy = gui_mouse_y();

			/* send click message (a widget may start tracking: gui_track) */
			click_player = player;
			MESSAGE(player->mouse_obj, MSG_CLICK, new_mouse_b);
			click_player = NULL;
			if (player->capture_obj)
				return TRUE;

			if (player->res == D_O_K)
				player->click_wait = TRUE;
		} else
			player->res |= dialog_message(player->dialog, MSG_IDLE, 0, &nowhere);
	}

after_click:

	/* deal with mouse wheel clicks */
	z = gui_mouse_z();

	if (z != player->mouse_oz) {
		player->res |= offer_focus(player->dialog, player->mouse_obj, &player->focus_obj, FALSE);

		if (player->mouse_obj >= 0) {
			MESSAGE(player->mouse_obj, MSG_WHEEL, z - player->mouse_oz);
		} else
			player->res |= dialog_message(player->dialog, MSG_IDLE, 0, &nowhere);

		player->mouse_oz = z;
	}

	cascii = cscan = 0;

	/* deal with keyboard input */
	if (keypressed()) {
		cascii = ureadkey(&cscan);

		ccombo = (cscan << 8) | ((cascii <= 255) ? cascii : '^');

		/* let object deal with the key */
		if (player->focus_obj >= 0) {
			MESSAGE(player->focus_obj, MSG_CHAR, ccombo);
			if (player->res & (D_USED_CHAR | D_CLOSE))
				goto getout;

			MESSAGE(player->focus_obj, MSG_UCHAR, cascii);
			if (player->res & (D_USED_CHAR | D_CLOSE))
				goto getout;
		}

		/* keyboard shortcut? */
		for (c = 0; player->dialog[c].proc; c++) {
			if ((((cascii > 0) && (cascii <= 255) && (utolower(player->dialog[c].key) == utolower((cascii)))) ||
			     ((!cascii) && (player->dialog[c].key == (cscan << 8)))) &&
			    (!(player->dialog[c].flags & (D_HIDDEN | D_DISABLED)))) {
				MESSAGE(c, MSG_KEY, ccombo);
				goto getout;
			}
		}

		/* broadcast in case any other objects want it */
		for (c = 0; player->dialog[c].proc; c++) {
			if (!(player->dialog[c].flags & (D_HIDDEN | D_DISABLED))) {
				MESSAGE(c, MSG_XCHAR, ccombo);
				if (player->res & D_USED_CHAR)
					goto getout;
			}
		}

		/* pass <CR> or <SPACE> to selected object. An edit box without D_EXIT
		 * has no use for <CR>: it goes on to the default button (al_gui). */
		if (((cascii == '\r') || (cascii == '\n') || (cascii == ' ')) && (player->focus_obj >= 0) &&
		    !(cascii != ' ' && player->dialog[player->focus_obj].proc == d_edit_proc &&
		      !(player->dialog[player->focus_obj].flags & D_EXIT))) {
			MESSAGE(player->focus_obj, MSG_KEY, ccombo);
			goto getout;
		}

		/* <CR> activates the default button (al_gui extension) */
		if ((cascii == '\r') || (cascii == '\n')) {
			for (c = 0; player->dialog[c].proc; c++) {
				if ((player->dialog[c].flags & (D_DEFAULT | D_HIDDEN | D_DISABLED)) == D_DEFAULT) {
					MESSAGE(c, MSG_KEY, ccombo);
					goto getout;
				}
			}
		}

		/* ESC closes dialog */
		if (cascii == 27) {
			player->res |= D_CLOSE;
			player->obj = -1;
			goto getout;
		}

		/* move focus around the dialog */
		player->res |= move_focus(player->dialog, cascii, cscan, &player->focus_obj);
	}

	/* redraw? */
	check_for_redraw(player);

	/* send idle messages */
	player->res |= dialog_message(player->dialog, MSG_IDLE, 0, &player->obj);

getout:
	ret = (!(player->res & D_CLOSE));
	player->res &= ~D_CLOSE;
	return ret;
}

/* shutdown_dialog: destroys a player, returning the object that closed it. */
static int shutdown_tree_menu(MENU_PLAYER *player, int *dret);

int shutdown_dialog(DIALOG_PLAYER *player) {
	struct al_active_dialog_player *iter, *prev;
	int obj;
	ASSERT(player);

	/* a drag still in progress is abandoned (no callbacks) */
	if (player->capture_obj)
		track_deliver(player, GUI_TRACK_ABORT);

	/* send the finish messages */
	dialog_message(player->dialog, MSG_END, 0, &player->obj);

	/* a menu opened by one of its objects must not outlive the dialog */
	if (active_menu_player) {
		int k;
		for (k = 0; player->dialog[k].proc; k++)
			if (&player->dialog[k] == active_menu_player->dialog)
				break;
		if (player->dialog[k].proc) {
			MENU_PLAYER *mp = active_menu_player;
			int dret;
			active_menu_player = NULL;
			active_menu_player_zombie = FALSE;
			shutdown_tree_menu(mp, &dret);
		}
	}

	gui_install_count--;

	if (player->mouse_obj >= 0)
		player->dialog[player->mouse_obj].flags &= ~D_GOTMOUSE;

	/* remove dialog player from the list of active players */
	for (iter = first_active_dialog_player, prev = 0; iter != 0; prev = iter, iter = iter->next) {
		if (iter->player == player) {
			if (prev)
				prev->next = iter->next;
			else
				first_active_dialog_player = iter->next;

			if (iter == current_active_dialog_player)
				current_active_dialog_player = prev;

			free(iter);
			break;
		}
	}

	if (current_active_dialog_player)
		active_dialog_player = current_active_dialog_player->player;
	else
		active_dialog_player = NULL;

	if (active_dialog_player)
		active_dialog = active_dialog_player->dialog;
	else
		active_dialog = NULL;

	obj = player->obj;
	free(player);
	return obj;
}

/* gui_render_dialog: draw a dialog once, as a still image. */
void gui_render_dialog(BITMAP *bmp, DIALOG *dialog, int focus_obj) {
	BITMAP *old = gui_screen;
	int nowhere;
	if (!refresh_theme())
		return;
	gui_set_screen(bmp);
	set_clip_rect(bmp, 0, 0, bmp->w - 1, bmp->h - 1);
	set_clip_state(bmp, TRUE);
	dialog_message(dialog, MSG_START, 0, &nowhere);
	if (focus_obj >= 0 && (object_message(dialog + focus_obj, MSG_WANTFOCUS, 0) & D_WANTFOCUS))
		dialog[focus_obj].flags |= D_GOTFOCUS;
	dialog_message(dialog, MSG_DRAW, 0, &nowhere);
	dialog_message(dialog, MSG_END, 0, &nowhere);
	gui_set_screen(old);
}

/* ══ Menus (gui.c) ═════════════════════════════════════════════════════ */


/* split_around_tab: splits a string into two tokens around the first TAB. */
static char *split_around_tab(const char *s, char **tok1, char **tok2) {
	char *buf, *last;
	buf = _al_ustrdup(s);
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, empty_string, &last);
	return buf;
}

/* bar_entry_length: length of a menu bar entry. */
static int bar_entry_length(const char *text) {
	char *buf, *tok1, *tok2;
	int len;

	buf = split_around_tab(text, &tok1, &tok2);
	len = (tok1 ? menu_strlen(tok1) : 0) + TM.menu_bar_pad;
	if (tok2)
		len += menu_strlen(tok2) + TM.menu_bar_pad;
	free(buf);
	return len;
}

int gui_menu_item_height(const MENU *m) {
	return ugetc(m->text) ? TM.menu_item_h : TM.menu_sep_h;
}

/* get_menu_pos: coordinates of an item within a menu (bar or popup). */
static void get_menu_pos(MENU_PLAYER *m, int c, int *x, int *y, int *w, int *h) {
	int c2;

	if (m->bar) {
		*x = m->x + TM.menu_bar_x0;
		for (c2 = 0; c2 < c; c2++)
			*x += bar_entry_length(m->menu[c2].text);
		*y = m->y + TM.menu_frame;
		*w = bar_entry_length(m->menu[c].text);
		*h = TM.menu_bar_h - 2 * TM.menu_frame - TM.menu_frame_extra;
	} else {
		*x = m->x + TM.menu_frame;
		*y = m->y + TM.menu_frame;
		for (c2 = 0; c2 < c; c2++)
			*y += gui_menu_item_height(&m->menu[c2]);
		*w = m->w - 2 * TM.menu_frame - TM.menu_frame_extra;
		*h = gui_menu_item_height(&m->menu[c]);
	}
}

/* draw_menu_item: draws an item of a menu. */
static void draw_menu_item(MENU_PLAYER *m, int c) {
	int x, y, w, h;
	get_menu_pos(m, c, &x, &y, &w, &h);

	if (gui_menu_draw_menu_item) {
		gui_menu_draw_menu_item(&m->menu[c], x, y, w, h, m->bar, (c == m->sel) ? TRUE : FALSE);
		return;
	}
	const GUI_FONT *old = cur_font;
	cur_font = &gui_theme->fonts[GUI_FONT_MENU];
	gui_theme->menu_item(gui_get_screen(), &m->menu[c], x, y, w, h, m->bar, (c == m->sel) ? TRUE : FALSE);
	cur_font = old;
}

/* redraw_menu_item: redraws one item over the menu's own background (the bar
 * or the pop-up drawn again, clipped to the item), so the result is what
 * draw_menu gave, whatever the theme's menu_item hook leaves unpainted (an
 * unselected item may draw only its text over the panel). */
static void redraw_menu_item(MENU_PLAYER *m, int c) {
	BITMAP *b = gui_get_screen();
	int x, y, w, h, cx1, cy1, cx2, cy2, clip;
	if (!gui_menu_draw_menu_item && !gui_menu_draw_menu) {
		get_menu_pos(m, c, &x, &y, &w, &h);
		get_clip_rect(b, &cx1, &cy1, &cx2, &cy2);
		clip = get_clip_state(b);
		add_clip_rect(b, x, y, x + w - 1, y + h - 1);
		if (m->bar)
			gui_theme->menu_bar(b, m->x, m->y, m->w, m->h);
		else
			gui_theme->menu_popup(b, m->x, m->y, m->w, m->h);
		set_clip_rect(b, cx1, cy1, cx2, cy2);
		set_clip_state(b, clip);
	}
	draw_menu_item(m, c);
}

/* draw_menu: draws a menu (bar or popup). */
static void draw_menu(MENU_PLAYER *m) {
	if (gui_menu_draw_menu)
		gui_menu_draw_menu(m->x, m->y, m->w, m->h);
	else if (m->bar)
		gui_theme->menu_bar(gui_get_screen(), m->x, m->y, m->w, m->h);
	else
		gui_theme->menu_popup(gui_get_screen(), m->x, m->y, m->w, m->h);

	for (int c = 0; m->menu[c].text; c++)
		draw_menu_item(m, c);
}

/* menu_mouse_object: index of the item the mouse is on, -1 if none. */
static int menu_mouse_object(MENU_PLAYER *m) {
	int x, y, w, h;
	for (int c = 0; c < m->size; c++) {
		get_menu_pos(m, c, &x, &y, &w, &h);
		if ((gui_mouse_x() >= x) && (gui_mouse_x() < x + w) && (gui_mouse_y() >= y) && (gui_mouse_y() < y + h))
			return (ugetc(m->menu[c].text)) ? c : -1;
	}
	return -1;
}

static int mouse_in_single_menu(MENU_PLAYER *m) {
	return (gui_mouse_x() >= m->x) && (gui_mouse_x() < m->x + m->w) && (gui_mouse_y() >= m->y) &&
	       (gui_mouse_y() < m->y + m->h);
}

/* mouse_in_parent_menu: mouse inside a parent menu, not on its selected item. */
static int mouse_in_parent_menu(MENU_PLAYER *m) {
	int c;
	if (!m)
		return FALSE;
	c = menu_mouse_object(m);
	if ((c >= 0) && (c != m->sel))
		return TRUE;
	return mouse_in_parent_menu(m->parent);
}

/* layout_menu: calculates the layout of the menu. */
static void layout_menu(MENU_PLAYER *m, MENU *menu, int bar, int x, int y, int minw, int minh) {
	char *buf, *tok1, *tok2;
	int extra = 0;
	int c;
	int child = FALSE;
	int frame = 2 * TM.menu_frame + TM.menu_frame_extra;

	m->menu = menu;
	m->bar = bar;
	m->x = x;
	m->y = y;
	/* a bar's first title starts at menu_bar_x0, not at the frame */
	m->w = frame + (bar ? TM.menu_bar_x0 - TM.menu_frame : 0);
	m->h = (m->bar) ? TM.menu_bar_h : frame;
	m->proc = NULL;
	m->sel = -1;

	/* calculate size of the menu */
	for (m->size = 0; m->menu[m->size].text; m->size++) {
		if (m->bar) {
			m->w += bar_entry_length(m->menu[m->size].text);
		} else {
			if (m->menu[m->size].child)
				child = TRUE;

			if (ugetc(m->menu[m->size].text)) {
				buf = split_around_tab(m->menu[m->size].text, &tok1, &tok2);
				c = tok1 ? menu_strlen(tok1) : 0;
			} else {
				buf = NULL;
				c = 0;
			}

			m->h += gui_menu_item_height(&m->menu[m->size]);
			m->w = MAX(m->w, c + TM.menu_pad);

			if (buf) {
				if (tok2) {
					c = menu_strlen(tok2);
					extra = MAX(extra, c);
				}
				free(buf);
			}
		}
	}

	if (extra)
		m->w += extra + TM.menu_pad;

	if (child)
		m->w += TM.menu_child_w;

	m->w = MAX(m->w, minw);
	m->h = MAX(m->h, minh);
}

void gui_menu_size(MENU *menu, int bar, int *w, int *h) {
	MENU_PLAYER m;
	if (!refresh_theme()) {
		*w = *h = 0;
		return;
	}
	layout_menu(&m, menu, bar, 0, 0, 0, 0);
	*w = m.w;
	*h = m.h;
}

void gui_render_menu(BITMAP *bmp, MENU *menu, int x, int y, int bar, int sel) {
	MENU_PLAYER m;
	BITMAP *old = gui_screen;
	if (!refresh_theme())
		return;
	gui_set_screen(bmp);
	layout_menu(&m, menu, bar, x, y, 0, 0);
	m.sel = sel;
	draw_menu(&m);
	gui_set_screen(old);
}

/* menu_key_shortcut: c is marked as a shortcut by '&' in s. */
static int menu_key_shortcut(int c, const char *s) {
	int d;
	while ((d = ugetxc(&s)) != 0) {
		if (d == '&') {
			d = ugetc(s);
			if ((d != '&') && (utolower(d) == utolower(c & 0xFF)))
				return TRUE;
		}
	}
	return FALSE;
}

/* menu_alt_key: searches a menu for the alt+letter shortcut. */
static int menu_alt_key(int k, MENU *m) {
	static const unsigned char alt_table[] = {KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
	                                          KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
	                                          KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z};
	const char *s;
	int c, d;

	if (k & 0xFF)
		return 0;

	k >>= 8;

	c = scancode_to_ascii(k);
	if (c) {
		k = c;
	} else {
		for (c = 0; c < (int)sizeof(alt_table); c++) {
			if (k == alt_table[c]) {
				k = c + 'a';
				break;
			}
		}
		if (c >= (int)sizeof(alt_table))
			return 0;
	}

	for (c = 0; m[c].text; c++) {
		s = m[c].text;
		while ((d = ugetxc(&s)) != 0) {
			if (d == '&') {
				d = ugetc(s);
				if ((d != '&') && (utolower(d) == utolower(k)))
					return k;
			}
		}
	}
	return 0;
}

/* do_menu:
 *  Displays and animates a popup menu at the specified position, returning
 *  the index of the item that was selected, or -1 if it was dismissed (or
 *  the injected input ran out).
 */
static int do_menu_run(MENU *menu, int x, int y) {
	MENU_PLAYER *player;
	int ret, idle = 0;
	ASSERT(menu);
	if (!gui_blocking_allowed)
		return -1;

	player = init_menu(menu, x, y);
	if (!player)
		return -1;

	for (;;) {
		gui_poll();
		if (!update_menu(player))
			break;
		if (input_exhausted() && ++idle > GUI_SETTLE_POLLS) {
			player->ret = -1;
			while (player->child)
				player = player->child;
			while (player->parent) {
				player = player->parent;
				shutdown_single_menu(player->child, NULL);
				player->child = NULL;
			}
			player->ret = -1;
			break;
		}
	}

	ret = shutdown_menu(player);

	while (gui_mouse_b())
		gui_poll();

	/* upstream leaks the internal -2 "dismissed" code; the API says -1 */
	return (ret < 0) ? -1 : ret;
}

int do_menu(MENU *menu, int x, int y) {
	int ret;
	blocking_depth++;
	ret = do_menu_run(menu, x, y);
	blocking_depth--;
	return ret;
}

/* init_single_menu: worker function for initialising a menu. */
static MENU_PLAYER *init_single_menu(MENU *menu, MENU_PLAYER *parent, DIALOG *dialog, int bar, int x, int y,
                                     int repos, int minw, int minh) {
	BITMAP *gui_bmp = gui_get_screen();
	MENU_PLAYER *player;
	ASSERT(menu);

	player = malloc(sizeof(MENU_PLAYER));
	if (!player)
		return NULL;

	layout_menu(player, menu, bar, x, y, minw, minh);

	if (repos) {
		if (parent && !parent->bar) {
			if (player->x + player->w >= gui_w())
				player->x = parent->x - player->w + 1;
		}
		player->x = CLAMP(0, player->x, gui_w() - player->w - 1);
		player->y = CLAMP(0, player->y, gui_h() - player->h - 1);
	}

	/* save screen under the menu */
	player->saved = create_bitmap_ex(bitmap_color_depth(gui_bmp), player->w, player->h);
	if (player->saved)
		blit(gui_bmp, player->saved, player->x, player->y, 0, 0, player->w, player->h);

	/* setup state variables */
	player->sel = menu_mouse_object(player);
	player->mouse_button_was_pressed = gui_mouse_b();
	player->back_from_child = FALSE;
	player->timestamp = gui_timer;
	player->mouse_sel = player->sel;
	player->redraw = TRUE;
	player->auto_open = TRUE;
	player->ret = -1;

	player->dialog = dialog;
	player->parent = parent;
	player->child = NULL;

	return player;
}

MENU_PLAYER *init_menu(MENU *menu, int x, int y) {
	if (!refresh_theme())
		return NULL;
	if (gui_install_count <= 0)
		gui_install_count = 1;
	else
		gui_install_count++;
	return init_single_menu(menu, NULL, NULL, FALSE, x, y, TRUE, 0, 0);
}

/* update_menu:
 *  Updates the status of a menu player object returned by init_menu(),
 *  returning TRUE if it is still active or FALSE if it has finished.
 *  (The caller polls the input; see do_menu / update_dialog.)
 */
int update_menu(MENU_PLAYER *player) {
	MENU_PLAYER *i;
	int c, c2;
	int old_sel, child_ret;
	int child_x, child_y, cw, ch;
	ASSERT(player);

	/* find activated menu */
	while (player->child)
		player = player->child;

	old_sel = player->sel;

	c = menu_mouse_object(player);

	if ((gui_mouse_b()) || (c != player->mouse_sel)) {
		player->sel = player->mouse_sel = c;
		player->auto_open = TRUE;
	}

	if (gui_mouse_b()) { /* button pressed? */
		/* Dismiss menu if the mouse is outside the menu and inside the parent
		 * menu, or outside the menu and the button has just been pressed. */
		if (!mouse_in_single_menu(player)) {
			if (mouse_in_parent_menu(player->parent) || (!player->mouse_button_was_pressed)) {
				player->ret = -2;
				goto End;
			}
		}

		if ((player->sel >= 0) && (player->menu[player->sel].child)) /* bring up child menu? */
			player->ret = player->sel;

		/* don't trigger the 'select' event on button press for non menu item */
		player->mouse_button_was_pressed = TRUE;

		clear_keybuf();
	} else { /* button not pressed */
		/* trigger the 'select' event only on button release for non menu item */
		if (player->mouse_button_was_pressed) {
			player->ret = player->sel;
			player->mouse_button_was_pressed = FALSE;
		}

		if (keypressed()) { /* keyboard input */
			player->timestamp = gui_timer;
			player->auto_open = FALSE;

			c = readkey();

			if ((c & 0xFF) == 27) {
				player->ret = -2;
				goto End;
			}

			switch (c >> 8) {
				case KEY_LEFT:
					if (player->parent) {
						if (player->parent->bar) {
							simulate_keypress(KEY_LEFT << 8);
							simulate_keypress(KEY_DOWN << 8);
						}
						player->ret = -2;
						goto End;
					}
					/* fall through */

				case KEY_UP:
					if ((((c >> 8) == KEY_LEFT) && (player->bar)) || (((c >> 8) == KEY_UP) && (!player->bar))) {
						c = player->sel;
						do {
							c--;
							if (c < 0)
								c = player->size - 1;
						} while ((!ugetc(player->menu[c].text)) && (c != player->sel));
						player->sel = c;
					}
					break;

				case KEY_RIGHT:
					if (((player->sel < 0) || (!player->menu[player->sel].child)) && (player->parent) &&
					    (player->parent->bar)) {
						simulate_keypress(KEY_RIGHT << 8);
						simulate_keypress(KEY_DOWN << 8);
						player->ret = -2;
						goto End;
					}
					/* fall through */

				case KEY_DOWN:
					if ((player->sel >= 0) && (player->menu[player->sel].child) &&
					    ((((c >> 8) == KEY_RIGHT) && (!player->bar)) || (((c >> 8) == KEY_DOWN) && (player->bar)))) {
						player->ret = player->sel;
					} else if ((((c >> 8) == KEY_RIGHT) && (player->bar)) ||
					           (((c >> 8) == KEY_DOWN) && (!player->bar))) {
						c = player->sel;
						do {
							c++;
							if (c >= player->size)
								c = 0;
						} while ((!ugetc(player->menu[c].text)) && (c != player->sel));
						player->sel = c;
					}
					break;

				case KEY_SPACE:
				case KEY_ENTER:
					if (player->sel >= 0)
						player->ret = player->sel;
					break;

				default:
					if ((!player->parent) && ((c & 0xFF) == 0))
						c = menu_alt_key(c, player->menu);
					for (c2 = 0; player->menu[c2].text; c2++) {
						if (menu_key_shortcut(c, player->menu[c2].text)) {
							player->ret = player->sel = c2;
							break;
						}
					}
					if (player->parent) {
						i = player->parent;
						for (c2 = 0; i->parent; c2++)
							i = i->parent;
						c = menu_alt_key(c, i->menu);
						if (c) {
							while (c2-- > 0)
								simulate_keypress(27);
							simulate_keypress(c);
							player->ret = -2;
							goto End;
						}
					}
					break;
			}
		}
	} /* end of input processing */

	if ((player->redraw) || (player->sel != old_sel)) { /* selection changed? */
		player->timestamp = gui_timer;

		if (player->redraw) {
			draw_menu(player);
			player->redraw = FALSE;
		} else {
			if (old_sel >= 0)
				redraw_menu_item(player, old_sel);

			if (player->sel >= 0)
				redraw_menu_item(player, player->sel);
		}
	}

	if (player->auto_open && (gui_menu_delay_ticks() >= 0)) { /* menu auto-opening on? */
		if (!mouse_in_single_menu(player)) {
			if (mouse_in_parent_menu(player->parent)) {
				/* automatically goes back to parent */
				player->ret = -3;
				goto End;
			}
		}

		if ((player->mouse_sel >= 0) && (player->menu[player->mouse_sel].child)) {
			if (player->bar) {
				/* top level menu auto-opening if back from child */
				if (player->back_from_child) {
					player->timestamp = gui_timer;
					player->ret = player->mouse_sel;
				}
			} else {
				/* sub menu auto-opening if enough time has passed */
				if ((gui_timer - player->timestamp) > gui_menu_delay_ticks())
					player->ret = player->mouse_sel;
			}
		}

		player->back_from_child = FALSE;
	}

End:
	if (player->ret >= 0) { /* item selected? */
		if (player->menu[player->ret].flags & D_DISABLED) {
			return TRUE; /* continue */
		} else if (player->menu[player->ret].child) { /* child menu? */
			get_menu_pos(player, player->ret, &child_x, &child_y, &cw, &ch);
			if (player->bar) {
				child_x += TM.menu_drop_dx;
				child_y = player->y + TM.menu_bar_h + TM.menu_drop_dy;
			} else {
				child_x = player->x + player->w - TM.menu_sub_dx;
				child_y += TM.menu_sub_dy;
			}

			/* recursively call child menu */
			player->child = init_single_menu(player->menu[player->ret].child, player, NULL, FALSE, child_x, child_y,
			                                 TRUE, 0, 0);
			return TRUE; /* continue */
		}

		while (player->parent) { /* parent menu? */
			player = player->parent;
			shutdown_single_menu(player->child, NULL);
			player->child = NULL;
		}

		return FALSE; /* item selected */
	}

	if (player->ret < -1) { /* dismiss menu ? */
		if (player->parent) {
			child_ret = player->ret; /* needed below */
			player = player->parent;
			shutdown_single_menu(player->child, NULL);
			player->child = NULL;
			player->ret = -1;
			player->mouse_button_was_pressed = FALSE;
			player->mouse_sel = menu_mouse_object(player);

			if (child_ret == -3) { /* return caused by mouse movement? */
				player->sel = player->mouse_sel;
				player->redraw = TRUE;
				player->timestamp = gui_timer;
				player->back_from_child = TRUE;
			}

			return TRUE; /* return to parent */
		}

		return FALSE; /* menu dismissed */
	}

	/* special kludge for menu bar */
	if ((player->bar) && (!gui_mouse_b()) && (!keypressed()) && (!mouse_in_single_menu(player)))
		return FALSE;

	return TRUE;
}

/* shutdown_single_menu: worker function for shutting down a menu. */
static int shutdown_single_menu(MENU_PLAYER *player, int *dret) {
	int ret;
	ASSERT(player);

	if (dret)
		*dret = 0;

	if ((!player->proc) && (player->ret >= 0)) { /* callback function? */
		active_menu = &player->menu[player->ret];
		player->proc = active_menu->proc;
	}

	if (player->ret >= 0) {
		if (player->parent)
			player->parent->proc = player->proc;
		else {
			if (player->proc) {
				ret = player->proc();
				if (dret)
					*dret = ret;
			}
		}
	}

	/* restore screen */
	if (player->saved) {
		blit(player->saved, gui_get_screen(), 0, 0, player->x, player->y, player->w, player->h);
		destroy_bitmap(player->saved);
	}

	ret = player->ret;
	free(player);
	return ret;
}

/* shutdown_tree_menu: closes all sub-menus, then the menu itself. */
static int shutdown_tree_menu(MENU_PLAYER *player, int *dret) {
	ASSERT(player);
	if (player->child) {
		shutdown_tree_menu(player->child, dret);
		player->child = NULL;
	}
	return shutdown_single_menu(player, dret);
}

int shutdown_menu(MENU_PLAYER *player) {
	int ret = shutdown_tree_menu(player, NULL);
	gui_install_count--;
	return ret;
}


/* After a menu opened by object d folded: give the mouse to whatever is
 * under it now. Only when the menu lost the mouse, never on MSG_END: a
 * MSG_GOTMOUSE then could open another menu (a menu bar under the cursor)
 * in a dialog that is shutting down. */
static void menu_return_mouse(DIALOG *d, int msg) {
	int i;
	if (msg != MSG_LOSTMOUSE || !active_dialog)
		return;
	i = find_mouse_object(active_dialog);
	if ((i >= 0) && (&active_dialog[i] != d)) {
		active_dialog[i].flags |= D_GOTMOUSE;
		object_message(active_dialog + i, MSG_GOTMOUSE, 0);
	}
}

/* d_menu_proc:
 *  Drop down menus in a dialog: draws the top level items as a bar and pops
 *  up child menus when they are clicked. Menu callbacks' return values are
 *  passed back to the dialog manager.
 */
int d_menu_proc(int msg, DIALOG *d, int c) {
	MENU_PLAYER m, *mp;
	int ret = D_O_K;
	int x, i;
	ASSERT(d);

	switch (msg) {
		case MSG_START:
			layout_menu(&m, d->dp, TRUE, d->x, d->y, d->w, d->h);
			d->w = m.w;
			d->h = m.h;
			break;

		case MSG_DRAW:
			layout_menu(&m, d->dp, TRUE, d->x, d->y, d->w, d->h);
			draw_menu(&m);
			break;

		case MSG_XCHAR:
			x = menu_alt_key(c, d->dp);
			if (!x)
				break;

			ret |= D_USED_CHAR;
			simulate_keypress(x);
			/* fall through */

		case MSG_GOTMOUSE:
		case MSG_CLICK:
			/* steal the mouse */
			for (i = 0; active_dialog[i].proc; i++)
				if (active_dialog[i].flags & D_GOTMOUSE) {
					active_dialog[i].flags &= ~D_GOTMOUSE;
					object_message(active_dialog + i, MSG_LOSTMOUSE, 0);
					break;
				}

			/* initialize the menu */
			active_menu_player = init_single_menu(d->dp, NULL, d, TRUE, d->x, d->y, FALSE, d->w, d->h);
			break;

		case MSG_LOSTMOUSE:
		case MSG_END:
			if (active_menu_player) {
				/* shutdown_tree_menu may call nested dialogs */
				mp = active_menu_player;
				active_menu_player = NULL;
				shutdown_tree_menu(mp, &x);
				ret |= x;
				menu_return_mouse(d, msg);
			}
			break;
	}
	return ret;
}

/* ══ Theme plumbing ════════════════════════════════════════════════════ */

/* refresh_theme: loads the theme if needed; 0 when the context has none
 * (there is no default theme: every GUI call that draws or measures then
 * does nothing, returning -1 / NULL / 0). */
static int refresh_theme(void) {
	if (!gui_theme)
		return 0;
	if (!gui_theme->loaded || gui_theme_follows_globals(gui_theme)) {
		/* the allegro theme follows the global `font`, so re-measure */
		gui_theme->load(gui_theme);
		gui_theme->loaded = TRUE;
	}
	return 1;
}

int gui_has_theme(void) { return gui_theme != NULL; }

int gui_metric(int which) {
	if (!refresh_theme())
		return 0;
	switch (which) {
		case GUI_M_PIXEL_SCALE: return TM.pixel_scale;
		case GUI_M_TEXT_H: return gui_font_height(&gui_theme->fonts[GUI_FONT_CONTROL]);
		case GUI_M_BUTTON_H: return TM.button_h;
		case GUI_M_EDIT_H: return TM.edit_h;
		case GUI_M_CHECK_H: return TM.check_h;
		case GUI_M_ROW_H: return TM.row_h;
		case GUI_M_SCROLL_W: return TM.scroll_w;
		case GUI_M_MENU_BAR_H: return TM.menu_bar_h;
		case GUI_M_MENU_ITEM_H: return TM.menu_item_h;
		case GUI_M_TITLE_H: return TM.title_h;
		case GUI_M_TAB_H: return TM.tab_h;
		case GUI_M_SLIDER_H: return TM.slider_h;
		case GUI_M_PROGRESS_H: return TM.progress_h;
		case GUI_M_POPUP_H: return TM.popup_h;
		case GUI_M_SPACING: return TM.spacing;
		case GUI_M_MARGIN: return TM.margin;
		default: return 0;
	}
}

int gui_button_width(const char *label) {
	if (!refresh_theme())
		return 0;
	return gui_strlen(label) + 2 * TM.button_pad;
}

void gui_draw_cursor(BITMAP *bmp, int kind, int x, int y) {
	if (!refresh_theme())
		return;
	gui_theme->cursor(bmp, kind, x, y);
}

void gui_window_client(const DIALOG *w, int *x, int *y, int *cw, int *ch) {
	if (!refresh_theme() || !gui_theme->window_part(w, GUI_PART_CLIENT, x, y, cw, ch)) {
		*x = w->x;
		*y = w->y;
		*cw = w->w;
		*ch = w->h;
		return;
	}
	/* the info line (dp2) belongs to the frame: keep the client below it */
	int ix, iy, iw, ih;
	if (w->dp2 && gui_theme->window_part(w, GUI_PART_INFO, &ix, &iy, &iw, &ih) && *y < iy + ih && *y + *ch > iy &&
	    iy <= *y + 1) {
		int bottom = *y + *ch;
		*y = iy + ih;
		*ch = MAX(0, bottom - *y);
	}
}

static int point_in(int px, int py, int x, int y, int w, int h) {
	return px >= x && py >= y && px < x + w && py < y + h;
}

static int mouse_in(const DIALOG *d) { return point_in(gui_mouse_x(), gui_mouse_y(), d->x, d->y, d->w, d->h); }

/* ══ Dialog procedures (guiproc.c) ═════════════════════════════════════ */

typedef char *(*getfuncptr)(int, int *);
typedef GUI_ITEM *(*itemfuncptr)(int, int *);

/* d_yield_proc: Allegro yields the timeslice; al_gui has no threads. */
int d_yield_proc(int msg, DIALOG *d, int c) { return D_O_K; }

/* d_clear_proc: clears the target bitmap. Useful as the first object. */
int d_clear_proc(int msg, DIALOG *d, int c) {
	ASSERT(d);
	if (msg == MSG_DRAW) {
		BITMAP *gui_bmp = gui_get_screen();
		set_clip_rect(gui_bmp, 0, 0, gui_bmp->w - 1, gui_bmp->h - 1);
		set_clip_state(gui_bmp, TRUE);
		gui_theme->clear(gui_bmp, d);
	}
	return D_O_K;
}

int d_box_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->box(gui_get_screen(), d);
	return D_O_K;
}

int d_shadow_box_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->shadow_box(gui_get_screen(), d);
	return D_O_K;
}

/* d_bitmap_proc: draws the bitmap which is pointed to by dp (content, not
 * chrome, so it is the same in every theme). */
int d_bitmap_proc(int msg, DIALOG *d, int c) {
	ASSERT(d);
	if (msg == MSG_DRAW && d->dp)
		blit((BITMAP *)d->dp, gui_get_screen(), 0, 0, d->x, d->y, d->w, d->h);
	return D_O_K;
}

static void draw_text_proc(DIALOG *d, int align, int role, FONT *override) {
	const GUI_FONT *old = cur_font;
	if (override)
		push_font(override);
	else
		cur_font = &gui_theme->fonts[role];
	gui_theme->text(gui_get_screen(), d, align, role);
	pop_font(old);
}

int d_text_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		draw_text_proc(d, 0, GUI_FONT_CONTROL, d->dp2);
	return D_O_K;
}

int d_ctext_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		draw_text_proc(d, 1, GUI_FONT_CONTROL, d->dp2);
	return D_O_K;
}

int d_rtext_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		draw_text_proc(d, 2, GUI_FONT_CONTROL, d->dp2);
	return D_O_K;
}

int d_label_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		draw_text_proc(d, d->d2, CLAMP(0, d->d1, GUI_FONT_COUNT - 1), NULL);
	return D_O_K;
}

/* Button behaviour shared by every push-style widget: draw is the theme
 * hook. If D_EXIT is set, selecting it closes the dialog, otherwise it
 * toggles on and off. */
/* Pressed push button: follows the pointer in and out until release. */
static int button_track(DIALOG *d, int *s, void *ptr, int phase) {
	int state2;
	(void)ptr;
	if (phase == GUI_TRACK_STEP) {
		state2 = mouse_in(d);
		if (s[1])
			state2 = !state2;

		/* redraw? */
		if (((s[0]) && (!state2)) || ((state2) && (!s[0]))) {
			d->flags ^= D_SELECTED;
			s[0] = d->flags & D_SELECTED;
			object_message(d, MSG_DRAW, 0);
		}

		/* let other objects continue to animate */
		broadcast_dialog_message(MSG_IDLE, 0);
		return D_O_K;
	}
	d->flags &= ~D_PRESSED;

	/* should we close the dialog? */
	if ((d->flags & D_SELECTED) && (d->flags & D_EXIT)) {
		d->flags ^= D_SELECTED;
		object_message(d, MSG_DRAW, 0);
		return phase == GUI_TRACK_ABORT ? D_O_K : D_CLOSE;
	}
	object_message(d, MSG_DRAW, 0);
	return D_O_K;
}

/* Start tracking a pressed button with fn (button_track or a wrapper). */
static int button_click(DIALOG *d, GUI_TRACK_FN fn) {
	/* what state was the button originally in? s = {state1, swap} */
	int s[12] = {0};
	s[0] = d->flags & D_SELECTED;
	s[1] = (d->flags & D_EXIT) ? FALSE : s[0];
	d->flags |= D_PRESSED;
	return gui_track(d, fn, s, NULL);
}

static int button_behaviour(int msg, DIALOG *d, int c, void (*draw)(BITMAP *, DIALOG *)) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	ASSERT(d);

	switch (msg) {
		case MSG_DRAW:
			draw(gui_get_screen(), d);
			break;

		case MSG_WANTFOCUS:
			return D_WANTFOCUS;

		case MSG_KEY:
			/* close dialog? */
			if (d->flags & D_EXIT)
				return D_CLOSE;

			/* or just toggle */
			d->flags ^= D_SELECTED;
			object_message(d, MSG_DRAW, 0);
			break;

		case MSG_CLICK:
			return button_click(d, button_track);
	}
	return D_O_K;
}

static void draw_button(BITMAP *b, DIALOG *d) { gui_theme->button(b, d); }
static void draw_toggle(BITMAP *b, DIALOG *d) { gui_theme->toggle(b, d); }
static void draw_icon_button(BITMAP *b, DIALOG *d) { gui_theme->icon_button(b, d); }
static void draw_bevel_button(BITMAP *b, DIALOG *d) { gui_theme->bevel_button(b, d); }
static void draw_switch(BITMAP *b, DIALOG *d) { gui_theme->switch_(b, d); }
static void draw_check(BITMAP *b, DIALOG *d) { gui_theme->check(b, d); }
static void draw_radio(BITMAP *b, DIALOG *d) { gui_theme->radio(b, d); }
static void draw_icon(BITMAP *b, DIALOG *d) { gui_theme->icon(b, d); }

int d_button_proc(int msg, DIALOG *d, int c) { return button_behaviour(msg, d, c, draw_button); }
int d_toggle_proc(int msg, DIALOG *d, int c) {
	d->flags &= ~D_EXIT;
	return button_behaviour(msg, d, c, draw_toggle);
}
int d_icon_button_proc(int msg, DIALOG *d, int c) { return button_behaviour(msg, d, c, draw_icon_button); }
int d_bevel_button_proc(int msg, DIALOG *d, int c) { return button_behaviour(msg, d, c, draw_bevel_button); }
int d_switch_proc(int msg, DIALOG *d, int c) {
	d->flags &= ~D_EXIT;
	return button_behaviour(msg, d, c, draw_switch);
}

/* d_check_proc: derived from d_button_proc, drawn as a check box. Clicking
 * a mixed box makes it checked. */
int d_check_proc(int msg, DIALOG *d, int c) {
	if ((msg == MSG_CLICK || msg == MSG_KEY) && (d->flags & D_MIXED)) {
		d->flags &= ~(D_MIXED | D_SELECTED);
	}
	return button_behaviour(msg, d, 0, draw_check);
}

/* The other radio buttons of d's group go off. */
static void radio_unselect_group(DIALOG *d) {
	d->flags &= ~D_SELECTED;
	broadcast_dialog_message(MSG_RADIO, d->d1);
	d->flags |= D_SELECTED;
}

/* A pressed radio button: a button, then the group update on release. */
static int radio_track(DIALOG *d, int *s, void *ptr, int phase) {
	int ret = button_track(d, s, ptr, phase);
	if (phase == GUI_TRACK_RELEASE && (d->flags & D_SELECTED) && (!(d->flags & D_EXIT)))
		radio_unselect_group(d);
	return ret;
}

/* d_radio_proc: d1 button group number; d2 style (0 circle, 1 square). */
int d_radio_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int ret;
	ASSERT(d);

	switch (msg) {
		case MSG_KEY:
		case MSG_CLICK:
			if (d->flags & D_SELECTED)
				return D_O_K;
			break;

		case MSG_RADIO:
			if ((c == d->d1) && (d->flags & D_SELECTED)) {
				d->flags &= ~D_SELECTED;
				object_message(d, MSG_DRAW, 0);
			}
			break;
	}

	if (msg == MSG_CLICK)
		return button_click(d, radio_track);

	ret = button_behaviour(msg, d, 0, draw_radio);

	if ((msg == MSG_KEY) && (d->flags & D_SELECTED) && (!(d->flags & D_EXIT)))
		radio_unselect_group(d);
	return ret;
}

/* d_icon_proc: graphic icons used as buttons (see Allegro's docs for fields). */
int d_icon_proc(int msg, DIALOG *d, int c) { return button_behaviour(msg, d, c, draw_icon); }

/* d_keyboard_proc: invisible object calling dp when its key is pressed. */
int d_keyboard_proc(int msg, DIALOG *d, int c) {
	int (*proc)(void);
	int ret = D_O_K;
	ASSERT(d);

	switch (msg) {
		case MSG_START:
			d->w = d->h = 0;
			break;

		case MSG_XCHAR:
			if (((c >> 8) != d->d1) && ((c >> 8) != d->d2))
				break;

			ret |= D_USED_CHAR;
			/* fall through */

		case MSG_KEY:
			proc = (int (*)(void))d->dp;
			ret |= (*proc)();
			break;
	}
	return ret;
}

/* ── d_edit_proc ── */

/* Text an edit box shows (bullets for D_PASSWORD). */
const char *gui_edit_text(const DIALOG *d, char *buf, int size) {
	if (!(d->flags & D_PASSWORD))
		return d->dp;
	int n = MIN(ustrlen(d->dp), size - 1);
	memset(buf, '*', (size_t)n);
	buf[n] = 0;
	return buf;
}

/* Scroll window of an edit box: first visible character and whether it
 * scrolls (Allegro's calculation, on the theme's inner width). */
static void edit_scroll(DIALOG *d, const char *s, int *first, int *last, int *scroll) {
	char buf[16];
	int l = ustrlen(s), x, b = 0, p;
	int w = d->w - 2 * TM.edit_pad;
	const GUI_FONT *f = gui_current_font();

	if (d->d2 == l) {
		usetc(buf + usetc(buf, ' '), 0);
		x = gui_font_width(f, buf);
	} else
		x = 0;

	for (p = d->d2; p >= 0; p--) {
		usetc(buf + usetc(buf, ugetat(s, p)), 0);
		x += gui_font_width(f, buf);
		b++;
		if (x > w)
			break;
	}

	if (x <= w) {
		b = l;
		*scroll = FALSE;
	} else {
		b--;
		*scroll = TRUE;
	}
	if (*scroll) {
		*first = d->d2 - b + 1;
		*last = d->d2;
	} else {
		*first = 0;
		*last = b;
	}
}

/* d_edit_proc:
 *  An editable text object (dp points to the string). d1 is the maximum
 *  number of characters, d2 the cursor position. dp2: placeholder shown when
 *  empty. D_PASSWORD shows bullets.
 */
int d_edit_proc(int msg, DIALOG *d, int c) {
	int last_was_space, new_pos, i, k;
	int l, p, x, first, last, scroll;
	char buf[16], pw[512];
	char *s, *t;
	const char *shown;
	ASSERT(d);

	s = d->dp;
	l = ustrlen(s);
	if (d->d2 > l)
		d->d2 = l;
	shown = gui_edit_text(d, pw, sizeof(pw));

	switch (msg) {
		case MSG_START:
			d->d2 = l;
			break;

		case MSG_DRAW:
			edit_scroll(d, shown, &first, &last, &scroll);
			gui_theme->edit(gui_get_screen(), d, first, d->d2);
			break;

		case MSG_CLICK:
			edit_scroll(d, shown, &first, &last, &scroll);
			x = d->x + TM.edit_pad;
			p = first;
			for (; p < last; p++) {
				usetc(buf + usetc(buf, ugetat(shown, p)), 0);
				x += gui_font_width(gui_current_font(), buf);
				if (x > gui_mouse_x())
					break;
			}
			d->d2 = CLAMP(0, p, l);
			object_message(d, MSG_DRAW, 0);
			break;

		case MSG_WANTFOCUS:
		case MSG_LOSTFOCUS:
		case MSG_KEY:
			return D_WANTFOCUS;

		case MSG_CHAR:
			ignore_next_uchar = FALSE;

			if ((c >> 8) == KEY_LEFT) {
				if (d->d2 > 0) {
					if (key_shifts & KB_CTRL_FLAG) {
						last_was_space = TRUE;
						new_pos = 0;
						t = s;
						for (i = 0; i < d->d2; i++) {
							k = ugetx(&t);
							if (uisspace(k))
								last_was_space = TRUE;
							else if (last_was_space) {
								last_was_space = FALSE;
								new_pos = i;
							}
						}
						d->d2 = new_pos;
					} else
						d->d2--;
				}
			} else if ((c >> 8) == KEY_RIGHT) {
				if (d->d2 < l) {
					if (key_shifts & KB_CTRL_FLAG) {
						t = s + uoffset(s, d->d2);
						for (k = ugetx(&t); uisspace(k); k = ugetx(&t))
							d->d2++;
						for (; k && !uisspace(k); k = ugetx(&t))
							d->d2++;
					} else
						d->d2++;
				}
			} else if ((c >> 8) == KEY_HOME) {
				d->d2 = 0;
			} else if ((c >> 8) == KEY_END) {
				d->d2 = l;
			} else if ((c >> 8) == KEY_DEL) {
				if (d->d2 < l)
					uremove(s, d->d2);
			} else if ((c >> 8) == KEY_BACKSPACE) {
				if (d->d2 > 0) {
					d->d2--;
					uremove(s, d->d2);
				}
			} else if ((c >> 8) == KEY_ENTER) {
				if (d->flags & D_EXIT) {
					object_message(d, MSG_DRAW, 0);
					return D_CLOSE;
				} else
					return D_O_K;
			} else if ((c >> 8) == KEY_TAB) {
				ignore_next_uchar = TRUE;
				return D_O_K;
			} else {
				/* don't process regular keys here: MSG_UCHAR will do that */
				break;
			}
			object_message(d, MSG_DRAW, 0);
			return D_USED_CHAR;

		case MSG_UCHAR:
			if ((c >= ' ') && (uisok(c)) && (!ignore_next_uchar)) {
				if (l < d->d1) {
					uinsert(s, d->d2, c);
					d->d2++;
					object_message(d, MSG_DRAW, 0);
				}
				return D_USED_CHAR;
			}
			break;
	}
	return D_O_K;
}

/* ── scroll bars (shared by lists, text boxes and d_scrollbar_proc) ── */


/* Pressed part of the scroll bar of d (for drawing). */
static int sb_pressed(const DIALOG *d) { return d == sb_pressed_obj ? sb_pressed_part : GUI_SB_NONE; }

/* Track geometry of a scroll bar rectangle. */
static void sb_track(int vert, int x, int y, int w, int h, int *t0, int *tlen) {
	int len = vert ? h : w;
	int start = vert ? y : x;
	*t0 = start + TM.scroll_inset + TM.scroll_arrow;
	*tlen = len - 2 * (TM.scroll_inset + TM.scroll_arrow) - 1;
	if (*tlen < 1)
		*tlen = 1;
}

void gui_scrollbar_thumb(int len, int total, int visible, int offset, int *pos, int *size) {
	if (total <= 0) {
		*pos = 0;
		*size = len;
		return;
	}
	*size = (len * visible + total / 2) / total;
	*pos = (len * offset + total / 2) / total;
	if (*size < TM.scroll_min_thumb) {
		/* keep the thumb usable: shrink the travel instead */
		int travel = len - TM.scroll_min_thumb;
		int max_off = MAX(1, total - visible);
		*size = MIN(TM.scroll_min_thumb, len);
		*pos = travel > 0 ? (travel * MIN(offset, max_off) + max_off / 2) / max_off : 0;
	}
	if (*pos + *size > len)
		*pos = MAX(0, len - *size);
}

/* Scroll bar tracking state (in the capture's int array). */
enum { SB_VERT, SB_X, SB_Y, SB_W, SB_H, SB_TOTAL, SB_VISIBLE, SB_REPEAT, SB_GRAB, SB_THUMB, SB_KIND, SB_OLD };
enum { SB_KIND_PLAIN, SB_KIND_SCROLLBAR };

/* One tick of a pressed scroll bar: arrows step by 1 (then every 4 ticks),
 * the track pages, the thumb drags. */
static int scroll_track(DIALOG *obj, int *s, void *ptr, int phase) {
	int *offset = ptr;
	int vert = s[SB_VERT], x = s[SB_X], y = s[SB_Y], w = s[SB_W], h = s[SB_H];
	int total = s[SB_TOTAL], visible = s[SB_VISIBLE];
	int t0, tlen, pos, size, ret = D_O_K;
	int max_off = MAX(0, total - visible);
	sb_track(vert, x, y, w, h, &t0, &tlen);

	if (phase != GUI_TRACK_STEP) {
		sb_pressed_obj = NULL;
		sb_pressed_part = GUI_SB_NONE;
		object_message(obj, MSG_DRAW, 0);
		/* d_scrollbar_proc reports the new offset once, after the release */
		if (phase == GUI_TRACK_RELEASE && s[SB_KIND] == SB_KIND_SCROLLBAR && *offset != s[SB_OLD] && obj->dp3)
			ret = ((int (*)(DIALOG *, int))obj->dp3)(obj, *offset);
		return ret;
	}

	if (!s[SB_THUMB]) {
		int m = vert ? gui_mouse_y() : gui_mouse_x();
		int start = vert ? y : x, len = vert ? h : w;
		int yy = *offset;
		gui_scrollbar_thumb(tlen, total, visible, *offset, &pos, &size);

		if (TM.scroll_arrow > 0 && m < start + TM.scroll_inset + TM.scroll_arrow) {
			sb_pressed_part = GUI_SB_ARROW1;
			if (s[SB_REPEAT]++ % 4 == 0)
				yy = *offset - 1;
		} else if (TM.scroll_arrow > 0 && m >= start + len - TM.scroll_inset - TM.scroll_arrow) {
			sb_pressed_part = GUI_SB_ARROW2;
			if (s[SB_REPEAT]++ % 4 == 0)
				yy = *offset + 1;
		} else if ((m >= t0 + pos) && (m <= t0 + pos + size)) {
			/* grab the thumb; the drag starts in this same tick */
			s[SB_GRAB] = m - pos;
			s[SB_THUMB] = TRUE;
			sb_pressed_part = GUI_SB_THUMB;
			object_message(obj, MSG_DRAW, 0);
		} else {
			sb_pressed_part = (m <= t0 + pos) ? GUI_SB_TRACK1 : GUI_SB_TRACK2;
			if (s[SB_REPEAT]++ % 4 == 0)
				yy = (m <= t0 + pos) ? *offset - visible : *offset + visible;
		}

		if (!s[SB_THUMB]) {
			yy = CLAMP(0, yy, max_off);
			if (yy != *offset) {
				*offset = yy;
			}
			object_message(obj, MSG_DRAW, 0);

			/* let other objects continue to animate */
			broadcast_dialog_message(MSG_IDLE, 0);
			return D_O_K;
		}
	}

	/* drag the thumb */
	{
		int mm = vert ? gui_mouse_y() : gui_mouse_x(), yy;
		gui_scrollbar_thumb(tlen, total, visible, *offset, &pos, &size);
		int travel = MAX(1, tlen - size);
		yy = (max_off * (mm - s[SB_GRAB]) + travel / 2) / travel;
		if (TM.scroll_min_thumb <= 0) /* Allegro's exact formula */
			yy = (total * (mm - s[SB_GRAB]) + tlen / 2) / tlen;
		yy = CLAMP(0, yy, max_off);
		if (yy != *offset) {
			*offset = yy;
			object_message(obj, MSG_DRAW, 0);
		}
		broadcast_dialog_message(MSG_IDLE, 0);
	}
	return D_O_K;
}

/* Handle a click on a scroll bar at (x,y,w,h): arrows step by 1, the track
 * pages, the thumb drags (Allegro's _handle_scrollable_scroll_click
 * generalised to themes with arrows). Redraws obj while tracking. */
static int scroll_click(DIALOG *obj, int vert, int x, int y, int w, int h, int total, int *offset, int visible,
                        int kind) {
	int s[12] = {0};
	s[SB_VERT] = vert, s[SB_X] = x, s[SB_Y] = y, s[SB_W] = w, s[SB_H] = h;
	s[SB_TOTAL] = total, s[SB_VISIBLE] = visible, s[SB_KIND] = kind, s[SB_OLD] = *offset;
	sb_pressed_obj = obj;
	return gui_track(obj, scroll_track, s, offset);
}

/* ── lists ── */

static int list_rows(const DIALOG *d) { return MAX(1, (d->h - 2 * TM.list_pad) / MAX(1, TM.row_h)); }

/* _handle_scrollable_scroll: keep the selection visible. */
static void handle_scrollable_scroll(int height, int listsize, int *index, int *offset) {
	if (listsize <= 0) {
		*index = *offset = 0;
		return;
	}

	/* check selected item */
	if (*index < 0)
		*index = 0;
	else if (*index >= listsize)
		*index = listsize - 1;

	/* check scroll position */
	while ((*offset > 0) && (*offset + height > listsize))
		(*offset)--;

	if (*offset >= *index) {
		if (*index < 0)
			*offset = 0;
		else
			*offset = *index;
	} else {
		while ((*offset + height - 1) < *index)
			(*offset)++;
	}
}

/* _handle_listbox_click: hit-testing and moving the selection. */
static void handle_listbox_click(DIALOG *d, int listsize) {
	char *sel = d->dp2;
	int height, i, j;

	if (!listsize)
		return;

	height = list_rows(d);

	i = CLAMP(0, ((gui_mouse_y() - d->y - TM.list_pad) / TM.row_h), (height - 1));
	i += d->d2;
	if (i < d->d2)
		i = d->d2;
	else {
		if (i > d->d2 + height - 1)
			i = d->d2 + height - 1;
		if (i >= listsize)
			i = listsize - 1;
	}

	if (gui_mouse_y() <= d->y)
		i = MAX(i - 1, 0);
	else if (gui_mouse_y() >= d->y + d->h - 1)
		i = MIN(i + 1, listsize - 1);

	if (i != d->d1) {
		if (sel) {
			if (key_shifts & (KB_SHIFT_FLAG | KB_CTRL_FLAG)) {
				if ((key_shifts & KB_SHIFT_FLAG) || (d->flags & D_INTERNAL)) {
					for (j = MIN(i, d->d1); j <= MAX(i, d->d1); j++)
						sel[j] = TRUE;
				} else
					sel[i] = !sel[i];
			} else
				sel[i] = TRUE;
		}

		d->d1 = i;
		handle_scrollable_scroll(height, listsize, &d->d1, &d->d2);
		d->flags |= D_DIRTY;
	} else {
		if (!(d->flags & D_INTERNAL)) {
			if (sel) {
				if ((key_shifts & KB_CTRL_FLAG))
					sel[i] = !sel[i];
				else
					sel[i] = TRUE;
				d->flags |= D_DIRTY;
			}
		}
	}
}

static int text_list_size(DIALOG *d) {
	int n = 0;
	(*(getfuncptr)d->dp)(-1, &n);
	return n;
}

static int item_list_size(DIALOG *d) {
	int n = 0;
	(*(itemfuncptr)d->dp)(-1, &n);
	return n;
}

static void fill_list(GUI_LIST *l, DIALOG *d, int size, int rows) {
	memset(l, 0, sizeof(*l));
	l->size = size;
	l->offset = d->d2;
	l->rows = rows;
	l->current = d->d1;
	l->sel = d->dp2;
	l->bar = size > rows;
}

/* A held click in a list: drag-select, auto-scroll past the edges. */
static int list_track(DIALOG *d, int *s, void *ptr, int phase) {
	(void)ptr;
	if (phase == GUI_TRACK_STEP) {
		broadcast_dialog_message(MSG_IDLE, 0);
		d->flags |= D_INTERNAL;
		handle_listbox_click(d, s[0]);
		d->flags &= ~D_INTERNAL;
		if (d->flags & D_DIRTY) {
			d->flags &= ~D_DIRTY;
			object_message(d, MSG_DRAW, 0);
		}
	}
	return D_O_K;
}

/* Waits for the release and does nothing else (the click was handled). */
static int wait_track(DIALOG *d, int *s, void *ptr, int phase) {
	(void)d;
	(void)ptr;
	return phase == GUI_TRACK_RELEASE ? s[0] : D_O_K;
}

static int wait_release(DIALOG *d, int ret) {
	int s[12] = {0};
	s[0] = ret;
	return gui_track(d, wait_track, s, NULL);
}

/* Generic list behaviour (Allegro's d_list_proc); size via sizefn, draw
 * via draw. */
static int list_behaviour(int msg, DIALOG *d, int c, int listsize, void (*draw)(DIALOG *)) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int i, bottom, height, bar, orig;
	char *sel = d->dp2;
	int redraw = FALSE;

	switch (msg) {
		case MSG_START:
			handle_scrollable_scroll(list_rows(d), listsize, &d->d1, &d->d2);
			break;

		case MSG_DRAW:
			draw(d);
			break;

		case MSG_CLICK:
			height = list_rows(d);
			bar = (listsize > height);
			if ((!bar) || (gui_mouse_x() < d->x + d->w - TM.scroll_w)) {
				if ((sel) && (!(key_shifts & KB_CTRL_FLAG))) {
					for (i = 0; i < listsize; i++) {
						if (sel[i]) {
							redraw = TRUE;
							sel[i] = FALSE;
						}
					}
					if (redraw)
						object_message(d, MSG_DRAW, 0);
				}
				handle_listbox_click(d, listsize);
				{
					int s[12] = {0};
					s[0] = listsize;
					return gui_track(d, list_track, s, NULL);
				}
			} else {
				return scroll_click(d, TRUE, d->x + d->w - TM.scroll_w, d->y, TM.scroll_w, d->h, listsize, &d->d2, height,
				                    SB_KIND_PLAIN);
			}
			break;

		case MSG_DCLICK:
			height = list_rows(d);
			bar = (listsize > height);
			if ((!bar) || (gui_mouse_x() < d->x + d->w - TM.scroll_w)) {
				if (d->flags & D_EXIT) {
					if (listsize) {
						/* re-hit-test only: a MSG_CLICK here would track the
						 * held second press outside the player */
						i = d->d1;
						handle_listbox_click(d, listsize);
						if (i == d->d1)
							return D_CLOSE;
					}
				}
			}
			break;

		case MSG_WHEEL:
			height = list_rows(d);
			if (height < listsize) {
				int delta = (height > 3) ? 3 : 1;
				if (c > 0)
					i = MAX(0, d->d2 - delta);
				else
					i = MIN(listsize - height, d->d2 + delta);
				if (i != d->d2) {
					d->d2 = i;
					object_message(d, MSG_DRAW, 0);
				}
			}
			break;

		case MSG_KEY:
			if ((listsize) && (d->flags & D_EXIT))
				return D_CLOSE;
			break;

		case MSG_WANTFOCUS:
			return D_WANTFOCUS;

		case MSG_CHAR:
			if (listsize) {
				c >>= 8;

				bottom = d->d2 + list_rows(d) - 1;
				if (bottom >= listsize - 1)
					bottom = listsize - 1;

				orig = d->d1;

				if (c == KEY_UP)
					d->d1--;
				else if (c == KEY_DOWN)
					d->d1++;
				else if (c == KEY_HOME)
					d->d1 = 0;
				else if (c == KEY_END)
					d->d1 = listsize - 1;
				else if (c == KEY_PGUP) {
					if (d->d1 > d->d2)
						d->d1 = d->d2;
					else
						d->d1 -= (bottom - d->d2) ? bottom - d->d2 : 1;
				} else if (c == KEY_PGDN) {
					if (d->d1 < bottom)
						d->d1 = bottom;
					else
						d->d1 += (bottom - d->d2) ? bottom - d->d2 : 1;
				} else
					return D_O_K;

				if (sel) {
					if (!(key_shifts & (KB_SHIFT_FLAG | KB_CTRL_FLAG))) {
						for (i = 0; i < listsize; i++)
							sel[i] = FALSE;
					} else if (key_shifts & KB_SHIFT_FLAG) {
						for (i = MIN(orig, d->d1); i <= MAX(orig, d->d1); i++) {
							if (key_shifts & KB_CTRL_FLAG)
								sel[i] = (i != d->d1);
							else
								sel[i] = TRUE;
						}
					}
				}

				/* if we changed something, better redraw... */
				handle_scrollable_scroll(list_rows(d), listsize, &d->d1, &d->d2);
				d->flags |= D_DIRTY;
				return D_USED_CHAR;
			}
			break;
	}
	return D_O_K;
}

static void draw_text_list(DIALOG *d) {
	GUI_LIST l;
	int n = text_list_size(d);
	fill_list(&l, d, n, list_rows(d));
	l.text = (const char *(*)(int, int *))d->dp;
	gui_theme->list(gui_get_screen(), d, &l);
}

/* d_list_proc: Allegro's list box (dp: const char *fn(int index, int *size)). */
int d_list_proc(int msg, DIALOG *d, int c) {
	ASSERT(d);
	return list_behaviour(msg, d, c, text_list_size(d), draw_text_list);
}

/* d_text_list_proc: like d_list_proc, but typing selects by prefix (uses dp3). */
int d_text_list_proc(int msg, DIALOG *d, int c) {
	int listsize, i, a, failure;
	char *selected, *thisitem;
	char *sel = d->dp2;
	ASSERT(d);

	switch (msg) {
		case MSG_START:
		case MSG_CLICK:
		case MSG_DCLICK:
		case MSG_WANTFOCUS:
		case MSG_LOSTFOCUS:
			d->dp3 = 0;
			break;

		case MSG_CHAR:
			if ((c & 0xFF) < ' ')
				d->dp3 = 0;
			break;

		case MSG_UCHAR:
			(*(getfuncptr)d->dp)(-1, &listsize);
			if (listsize) {
				if (c >= ' ') {
					selected = (*(getfuncptr)d->dp)(d->d1, NULL);
					i = d->d1;

					do {
						thisitem = (*(getfuncptr)d->dp)(i, NULL);
						failure = FALSE;
						if ((int)((uintptr_t)d->dp3) < ustrlen(thisitem)) {
							for (a = 0; a < (int)((uintptr_t)d->dp3); a++) {
								if (utolower(ugetat(thisitem, a)) != utolower(ugetat(selected, a))) {
									failure = TRUE;
									break;
								}
							}
							if ((!failure) &&
							    (utolower(ugetat(thisitem, (int)(uintptr_t)d->dp3)) == utolower(c))) {
								d->d1 = i;
								d->dp3 = (void *)((uintptr_t)d->dp3 + 1);

								if (sel) {
									for (i = 0; i < listsize; i++)
										sel[i] = FALSE;
								}

								handle_scrollable_scroll(list_rows(d), listsize, &d->d1, &d->d2);
								object_message(d, MSG_DRAW, 0);
								return D_USED_CHAR;
							}
						}
						i++;
						if (i >= listsize)
							i = 0;
					} while (i != d->d1);

					if (d->dp3) {
						d->dp3 = 0;
						return d_text_list_proc(msg, d, c);
					}
				}
			}
			break;
	}

	return d_list_proc(msg, d, c);
}

/* d_tree_proc: a list of GUI_ITEMs with indent and disclosure triangles.
 * The getter returns the visible rows; clicking a triangle (or Left/Right)
 * toggles GUI_ITEM_EXPANDED and redraws, so the getter can show/hide the
 * children. */
static void draw_tree(DIALOG *d) {
	GUI_LIST l;
	int n = item_list_size(d);
	fill_list(&l, d, n, list_rows(d));
	l.item = (itemfuncptr)d->dp;
	gui_theme->tree(gui_get_screen(), d, &l);
}

int d_tree_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int n = item_list_size(d);
	ASSERT(d);

	if (msg == MSG_CLICK && n > 0 && (n <= list_rows(d) || gui_mouse_x() < d->x + d->w - TM.scroll_w)) {
		int row = d->d2 + (gui_mouse_y() - d->y - TM.list_pad) / TM.row_h;
		if (row >= 0 && row < n) {
			GUI_ITEM *it = (*(itemfuncptr)d->dp)(row, NULL);
			int tx = d->x + TM.list_pad + it->depth * TM.tree_indent;
			if ((it->flags & GUI_ITEM_PARENT) && gui_mouse_x() >= tx && gui_mouse_x() < tx + TM.tree_indent) {
				it->flags ^= GUI_ITEM_EXPANDED;
				d->d1 = row;
				n = item_list_size(d);
				handle_scrollable_scroll(list_rows(d), n, &d->d1, &d->d2);
				object_message(d, MSG_DRAW, 0);
				return wait_release(d, D_O_K);
			}
		}
	}
	if (msg == MSG_CHAR && n > 0 && ((c >> 8) == KEY_LEFT || (c >> 8) == KEY_RIGHT)) {
		GUI_ITEM *it = (*(itemfuncptr)d->dp)(d->d1, NULL);
		if (it->flags & GUI_ITEM_PARENT) {
			if ((c >> 8) == KEY_RIGHT)
				it->flags |= GUI_ITEM_EXPANDED;
			else
				it->flags &= ~GUI_ITEM_EXPANDED;
			n = item_list_size(d);
			handle_scrollable_scroll(list_rows(d), n, &d->d1, &d->d2);
			d->flags |= D_DIRTY;
			return D_USED_CHAR;
		}
	}
	return list_behaviour(msg, d, c, n, draw_tree);
}

/* d_icon_list_proc: Finder-style icon view; d1 current item, d2 first
 * visible row of cells, dp2 optional selection array. */
static void icon_grid(const DIALOG *d, int *cols, int *rows) {
	int w = d->w - 2 * TM.list_pad - TM.scroll_w;
	*cols = MAX(1, w / MAX(1, TM.icon_cell_w));
	*rows = MAX(1, (d->h - 2 * TM.list_pad) / MAX(1, TM.icon_cell_h));
}

static void draw_icon_list(DIALOG *d) {
	GUI_LIST l;
	int cols, rows, n = item_list_size(d);
	icon_grid(d, &cols, &rows);
	fill_list(&l, d, n, rows);
	l.bar = (n + cols - 1) / cols > rows;
	l.item = (itemfuncptr)d->dp;
	gui_theme->icon_list(gui_get_screen(), d, &l);
}

int d_icon_list_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int cols, rows, n = item_list_size(d), total_rows, i;
	char *sel = d->dp2;
	ASSERT(d);
	icon_grid(d, &cols, &rows);
	total_rows = (n + cols - 1) / cols;

	switch (msg) {
		case MSG_DRAW:
			draw_icon_list(d);
			break;
		case MSG_WANTFOCUS:
			return D_WANTFOCUS;
		case MSG_CLICK:
			if (total_rows > rows && gui_mouse_x() >= d->x + d->w - TM.scroll_w) {
				return scroll_click(d, TRUE, d->x + d->w - TM.scroll_w, d->y, TM.scroll_w, d->h, total_rows, &d->d2, rows,
				                    SB_KIND_PLAIN);
				break;
			}
			{
				int cx = (gui_mouse_x() - d->x - TM.list_pad) / TM.icon_cell_w;
				int cy = (gui_mouse_y() - d->y - TM.list_pad) / TM.icon_cell_h;
				i = (d->d2 + cy) * cols + cx;
				if (cx >= 0 && cx < cols && cy >= 0 && cy < rows && i < n) {
					if (sel && !(key_shifts & (KB_SHIFT_FLAG | KB_CTRL_FLAG)))
						memset(sel, 0, (size_t)n);
					if (sel)
						sel[i] = (key_shifts & KB_CTRL_FLAG) ? !sel[i] : TRUE;
					d->d1 = i;
				} else if (sel && !(key_shifts & (KB_SHIFT_FLAG | KB_CTRL_FLAG)))
					memset(sel, 0, (size_t)n);
				object_message(d, MSG_DRAW, 0);
				return wait_release(d, D_O_K);
			}
			break;
		case MSG_DCLICK:
			if ((d->flags & D_EXIT) && n > 0)
				return D_CLOSE;
			break;
		case MSG_KEY:
			if (n && (d->flags & D_EXIT))
				return D_CLOSE;
			break;
		case MSG_WHEEL:
			i = CLAMP(0, d->d2 - c, MAX(0, total_rows - rows));
			if (i != d->d2) {
				d->d2 = i;
				object_message(d, MSG_DRAW, 0);
			}
			break;
		case MSG_CHAR:
			if (n) {
				int k = c >> 8, old = d->d1;
				if (k == KEY_LEFT) d->d1--;
				else if (k == KEY_RIGHT) d->d1++;
				else if (k == KEY_UP) d->d1 -= cols;
				else if (k == KEY_DOWN) d->d1 += cols;
				else if (k == KEY_HOME) d->d1 = 0;
				else if (k == KEY_END) d->d1 = n - 1;
				else return D_O_K;
				d->d1 = CLAMP(0, d->d1, n - 1);
				if (sel && d->d1 != old) {
					memset(sel, 0, (size_t)n);
					sel[d->d1] = TRUE;
				}
				int row = d->d1 / cols;
				if (row < d->d2) d->d2 = row;
				if (row >= d->d2 + rows) d->d2 = row - rows + 1;
				d->flags |= D_DIRTY;
				return D_USED_CHAR;
			}
			break;
	}
	return D_O_K;
}

/* ── d_textbox_proc ── */

static int textbox_rows(const DIALOG *d) { return MAX(1, (d->h - 2 * TM.textbox_pad) / MAX(1, TM.row_h)); }

/* Lines of a textbox at its current width (with or without scroll bar). */
static int textbox_lines(DIALOG *d, int bar) {
	return gui_wrap_text(NULL, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - bar, d->h, 0, 0,
	                     !(d->flags & D_SELECTED), FALSE);
}

static int textbox_bar(DIALOG *d) { return textbox_lines(d, 0) > textbox_rows(d) ? TM.scroll_w - 1 : 0; }

/* d_textbox_proc:
 *  A text box object. dp points to the text. Long text gets a vertical
 *  scroll bar. Word wrapping unless D_SELECTED (character wrapping). d1 is
 *  the number of lines, d2 the scroll offset.
 */
int d_textbox_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int height, bar, ret = D_O_K;
	int start, top, bottom, l;
	int used, delta;
	ASSERT(d);

	height = textbox_rows(d);

	switch (msg) {
		case MSG_START:
			d->d1 = textbox_lines(d, 0);
			break;

		case MSG_DRAW:
			bar = textbox_bar(d);
			if (!bar)
				d->d2 = 0;
			d->d1 = textbox_lines(d, bar);
			gui_theme->textbox(gui_get_screen(), d, d->d1, d->d2, height);
			break;

		case MSG_CLICK:
			bar = (d->d1 > height);
			if ((!bar) || (gui_mouse_x() < d->x + d->w - TM.scroll_w))
				ret = D_O_K;
			else
				ret = scroll_click(d, TRUE, d->x + d->w - TM.scroll_w, d->y, TM.scroll_w, d->h, d->d1, &d->d2, height,
				                   SB_KIND_PLAIN);
			break;

		case MSG_CHAR:
			start = d->d2;
			used = D_USED_CHAR;

			if (d->d1 > 0) {
				if (d->d2 > 0)
					top = d->d2 + 1;
				else
					top = 0;

				l = height;

				bottom = d->d2 + l - 1;
				if (bottom >= d->d1 - 1)
					bottom = d->d1 - 1;
				else
					bottom--;

				if ((c >> 8) == KEY_UP)
					d->d2--;
				else if ((c >> 8) == KEY_DOWN)
					d->d2++;
				else if ((c >> 8) == KEY_HOME)
					d->d2 = 0;
				else if ((c >> 8) == KEY_END)
					d->d2 = d->d1 - l;
				else if ((c >> 8) == KEY_PGUP)
					d->d2 -= (bottom - top) ? bottom - top : 1;
				else if ((c >> 8) == KEY_PGDN)
					d->d2 += (bottom - top) ? bottom - top : 1;
				else
					used = D_O_K;

				/* make sure that the list stays in bounds */
				if (d->d2 > d->d1 - l)
					d->d2 = d->d1 - l;
				if (d->d2 < 0)
					d->d2 = 0;
			} else
				used = D_O_K;

			if (d->d2 != start)
				d->flags |= D_DIRTY;

			ret = used;
			break;

		case MSG_WHEEL:
			l = height;
			delta = (l > 3) ? 3 : 1;

			start = d->d2;
			d->d2 = (c > 0) ? MAX(0, d->d2 - delta) : MIN(d->d1 - l, d->d2 + delta);
			if (d->d2 < 0)
				d->d2 = 0;

			if (d->d2 != start)
				d->flags |= D_DIRTY;

			ret = D_O_K;
			break;

		case MSG_WANTFOCUS:
			/* if we don't have a scrollbar we can't do anything with the focus */
			if (d->d1 > height)
				ret = D_WANTFOCUS;
			break;

		default:
			ret = D_O_K;
	}
	return ret;
}

/* ── d_slider_proc ── */

/* A dragged slider handle: s = {vert, hh, hmar, irange, slratio, retval};
 * the callbacks' results are collected and returned on release. */
static int slider_track(DIALOG *d, int *s, void *ptr, int phase) {
	int vert = s[0], hh = s[1], hmar = s[2], irange = s[3], mp;
	fixed slratio = s[4];
	(void)ptr;
	if (phase != GUI_TRACK_STEP) {
		d->flags &= ~D_PRESSED;
		object_message(d, MSG_DRAW, 0);
		return phase == GUI_TRACK_RELEASE ? s[5] : D_O_K;
	}
	int oldval = d->d2;
	if (vert)
		mp = (d->y + d->h - hmar) - gui_mouse_y();
	else
		mp = gui_mouse_x() - (d->x + hmar);
	if (mp < 0)
		mp = 0;
	if (mp > irange - hh)
		mp = irange - hh;
	int newpos = fixtoi(fixdiv(itofix(mp), slratio));
	if (newpos != oldval) {
		d->d2 = newpos;
		if (d->dp2 != NULL)
			s[5] |= ((int (*)(void *, int))d->dp2)(d->dp3, d->d2);
	}
	object_message(d, MSG_DRAW, 0);

	/* let other objects continue to animate */
	broadcast_dialog_message(MSG_IDLE, 0);
	return D_O_K;
}

/* d_slider_proc:
 *  A slider returning a value in d2, range 0 to d1. Vertical if h >= w.
 *  dp: optional handle bitmap; dp2: optional callback int fn(void *dp3, int d2).
 */
int d_slider_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	BITMAP *slhan = NULL;
	int oldpos;
	int vert = TRUE;
	int hh = TM.slider_handle;
	int hmar;
	int slp;
	int irange;
	int retval = D_O_K;
	int upkey, downkey;
	int pgupkey, pgdnkey;
	int homekey, endkey;
	int delta;
	fixed slratio, slmax, slpos;
	int (*proc)(void *cbpointer, int d2value);
	int oldval;
	ASSERT(d);

	/* check for slider direction */
	if (d->h < d->w)
		vert = FALSE;

	/* set up the metrics for the control */
	if (d->dp != NULL) {
		slhan = (BITMAP *)d->dp;
		hh = vert ? slhan->h : slhan->w;
	}

	hmar = hh / 2;
	irange = (vert) ? d->h : d->w;
	slmax = itofix(irange - hh);
	slratio = slmax / MAX(1, d->d1);
	slpos = slratio * d->d2;
	slp = fixtoi(slpos);

	switch (msg) {
		case MSG_DRAW:
			gui_theme->slider(gui_get_screen(), d, slp, hh, vert);
			break;

		case MSG_WANTFOCUS:
		case MSG_LOSTFOCUS:
			return D_WANTFOCUS;

		case MSG_KEY:
			if (!(d->flags & D_GOTFOCUS))
				return D_WANTFOCUS;
			else
				return D_O_K;

		case MSG_CHAR:
			/* handle movement keys to move slider */
			c >>= 8;

			if (vert) {
				upkey = KEY_UP;
				downkey = KEY_DOWN;
				pgupkey = KEY_PGUP;
				pgdnkey = KEY_PGDN;
				homekey = KEY_END;
				endkey = KEY_HOME;
			} else {
				upkey = KEY_RIGHT;
				downkey = KEY_LEFT;
				pgupkey = KEY_PGDN;
				pgdnkey = KEY_PGUP;
				homekey = KEY_HOME;
				endkey = KEY_END;
			}

			if (c == upkey)
				delta = 1;
			else if (c == downkey)
				delta = -1;
			else if (c == pgdnkey)
				delta = -d->d1 / 16;
			else if (c == pgupkey)
				delta = d->d1 / 16;
			else if (c == homekey)
				delta = -d->d2;
			else if (c == endkey)
				delta = d->d1 - d->d2;
			else
				delta = 0;

			if (delta) {
				oldpos = slp;
				oldval = d->d2;

				while (1) {
					d->d2 = d->d2 + delta;
					slpos = slratio * d->d2;
					slp = fixtoi(slpos);
					if ((slp != oldpos) || (d->d2 <= 0) || (d->d2 >= d->d1))
						break;
				}

				if (d->d2 < 0)
					d->d2 = 0;
				if (d->d2 > d->d1)
					d->d2 = d->d1;

				retval = D_USED_CHAR;

				if (d->d2 != oldval) {
					if (d->dp2) {
						proc = (int (*)(void *, int))d->dp2;
						retval |= (*proc)(d->dp3, d->d2);
					}
					object_message(d, MSG_DRAW, 0);
				}
			}
			break;

		case MSG_WHEEL:
			oldval = d->d2;
			d->d2 = CLAMP(0, d->d2 + c, d->d1);
			if (d->d2 != oldval) {
				if (d->dp2) {
					proc = (int (*)(void *, int))d->dp2;
					retval |= (*proc)(d->dp3, d->d2);
				}
				object_message(d, MSG_DRAW, 0);
			}
			break;

		case MSG_CLICK: {
			/* track the mouse until it is released */
			int s[12] = {0};
			s[0] = vert, s[1] = hh, s[2] = hmar, s[3] = irange, s[4] = slratio, s[5] = retval;
			d->flags |= D_PRESSED;
			return gui_track(d, slider_track, s, NULL);
		}
	}
	return retval;
}

/* ══ Extended widgets ══════════════════════════════════════════════════ */

int d_desktop_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->desktop(gui_get_screen(), d);
	return D_O_K;
}

int d_panel_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->panel(gui_get_screen(), d);
	return D_O_K;
}

int d_groupbox_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->groupbox(gui_get_screen(), d);
	return D_O_K;
}

int d_separator_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->separator(gui_get_screen(), d);
	return D_O_K;
}

int d_dialog_frame_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->dialog_frame(gui_get_screen(), d);
	return D_O_K;
}

int d_statusbar_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->statusbar(gui_get_screen(), d);
	return D_O_K;
}

int d_tooltip_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->tooltip(gui_get_screen(), d);
	if (msg == MSG_WANTMOUSE)
		return D_DONTWANTMOUSE;
	return D_O_K;
}

int d_image_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW && d->dp)
		gui_draw_alpha(gui_get_screen(), (BITMAP *)d->dp, d->x, d->y);
	return D_O_K;
}

/* ── d_window_proc ── */


static int window_hit(const DIALOG *d, int mx, int my) {
	static const int order[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_COLLAPSE, GUI_PART_MINIMIZE,
	                            GUI_PART_MAXIMIZE, GUI_PART_HELP, GUI_PART_GROW, GUI_PART_TITLE, GUI_PART_CLIENT};
	int x, y, w, h;
	for (int i = 0; i < (int)(sizeof(order) / sizeof(order[0])); i++)
		if (gui_theme->window_part(d, order[i], &x, &y, &w, &h) && point_in(mx, my, x, y, w, h))
			return order[i];
	return GUI_PART_NONE;
}

/* Objects after the window that lie inside it move/resize with it. */
static void window_move(DIALOG *d, int dx, int dy) {
	int x0 = d->x, y0 = d->y, w0 = d->w, h0 = d->h;
	for (DIALOG *o = d + 1; o->proc && o->proc != d_window_proc; o++)
		if (o->x >= x0 && o->y >= y0 && o->x + o->w <= x0 + w0 && o->y + o->h <= y0 + h0) {
			o->x += dx;
			o->y += dy;
		}
	d->x += dx;
	d->y += dy;
}

/* Dragging the title bar (moves the window and its objects) or the grow
 * box (resizes); s = {part, last x, last y}. The dialog redraws when the
 * drag ends; window_move marks it for a redraw meanwhile. */
static int window_drag_track(DIALOG *d, int *s, void *ptr, int phase) {
	(void)ptr;
	if (phase != GUI_TRACK_STEP)
		return D_REDRAW;
	int dx = gui_mouse_x() - s[1], dy = gui_mouse_y() - s[2];
	if (dx || dy) {
		if (s[0] == GUI_PART_TITLE)
			window_move(d, dx, dy);
		else {
			d->w = MAX(4 * TM.title_h, d->w + dx);
			d->h = MAX(2 * TM.title_h, d->h + dy);
		}
		s[1] += dx;
		s[2] += dy;
		if (active_dialog_player)
			active_dialog_player->res |= D_REDRAW;
	}
	return D_O_K;
}

/* A pressed title-bar box: lit while the pointer is on it; acts on release
 * over it. s = {part, inside}. */
static int window_box_track(DIALOG *d, int *s, void *ptr, int phase) {
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp3;
	int part = s[0], x, y, w, h;
	(void)ptr;
	if (phase == GUI_TRACK_STEP) {
		gui_theme->window_part(d, part, &x, &y, &w, &h);
		int now = point_in(gui_mouse_x(), gui_mouse_y(), x, y, w, h);
		if (now != s[1] || win_pressed_part == GUI_PART_NONE) {
			s[1] = now;
			win_pressed_part = now ? part : GUI_PART_NONE;
			object_message(d, MSG_DRAW, 0);
		}
		return D_O_K;
	}
	win_pressed_obj = NULL;
	win_pressed_part = GUI_PART_NONE;
	object_message(d, MSG_DRAW, 0);
	if (!s[1] || phase == GUI_TRACK_ABORT)
		return D_O_K;
	if (cb)
		return cb(d, part);
	if (part == GUI_PART_CLOSE)
		return D_CLOSE;
	if (part == GUI_PART_COLLAPSE || part == GUI_PART_ZOOM) {
		if (part == GUI_PART_COLLAPSE) {
			if (d->d2 > 0) {
				d->h = d->d2;
				d->d2 = 0;
			} else {
				d->d2 = d->h;
				d->h = TM.title_h + 1;
			}
		}
		return D_REDRAW;
	}
	return D_O_K;
}

/* d_window_proc:
 *  A window frame: dp title, dp2 info line, d1 GUI_WIN_* boxes, D_INACTIVE
 *  for the inactive look. Boxes track like buttons; a release on a box
 *  calls dp3 (int fn(DIALOG *, int part)) and returns its result. Without a
 *  callback the close box returns D_CLOSE and collapse toggles the window
 *  shade (d2 keeps the full height). The title bar drags the window and
 *  the objects inside it; the grow box resizes.
 */
int d_window_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int part;

	switch (msg) {
		case MSG_DRAW:
			gui_theme->window(gui_get_screen(), d, d == win_pressed_obj ? win_pressed_part : GUI_PART_NONE);
			break;

		case MSG_WANTMOUSE:
			/* only the frame is ours: the client area belongs to the objects */
			part = window_hit(d, gui_mouse_x(), gui_mouse_y());
			return (part == GUI_PART_CLIENT || part == GUI_PART_NONE) ? D_DONTWANTMOUSE : D_O_K;

		case MSG_CLICK:
			part = window_hit(d, gui_mouse_x(), gui_mouse_y());
			if (part == GUI_PART_TITLE || part == GUI_PART_GROW) {
				int s[12] = {0};
				s[0] = part, s[1] = gui_mouse_x(), s[2] = gui_mouse_y();
				return gui_track(d, window_drag_track, s, NULL);
			}
			if (part >= GUI_PART_CLOSE && part <= GUI_PART_HELP) {
				int s[12] = {0};
				s[0] = part, s[1] = TRUE;
				win_pressed_obj = d;
				return gui_track(d, window_box_track, s, NULL);
			}
			break;
	}
	return D_O_K;
}

/* ── d_popup_proc ── */

static int menu_count(const MENU *m) {
	int n = 0;
	while (m && m[n].text)
		n++;
	return n;
}


/* The popup menu of d closed with sel (< 0: dismissed). */
static int popup_chosen(DIALOG *d, MENU *m, int was_checked, int sel) {
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp2;
	int ret = D_O_K;
	if (!was_checked)
		m[d->d1].flags &= ~D_SELECTED;
	d->flags &= ~D_SELECTED;
	if (sel >= 0 && sel != d->d1) {
		d->d1 = sel;
		if (cb)
			ret |= cb(d, sel);
	}
	object_message(d, MSG_DRAW, 0);
	return ret;
}

/* d_popup_proc: pop-up menu button. dp MENU *, d1 selected item; clicking
 * opens the menu with the current item checked, Up/Down step through it. */
int d_popup_proc(int msg, DIALOG *d, int c) {
	MENU *m = d->dp;
	int n = menu_count(m);
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp2;
	int ret = D_O_K, sel = -1;

	if (n > 0)
		d->d1 = CLAMP(0, d->d1, n - 1);

	switch (msg) {
		case MSG_DRAW:
			gui_theme->popup(gui_get_screen(), d, n > 0 ? m[d->d1].text : "");
			break;
		case MSG_WANTFOCUS:
			return D_WANTFOCUS;
		case MSG_KEY:
		case MSG_CLICK: {
			int old = n > 0 ? (m[d->d1].flags & D_SELECTED) : 0;
			if (n == 0)
				break;
			m[d->d1].flags |= D_SELECTED;
			d->flags |= D_SELECTED;
			object_message(d, MSG_DRAW, 0);
			if (update_depth > 0 && !active_menu_player) {
				/* inside update_dialog: open the menu like d_menu_proc does, the
				 * dialog player runs it and MSG_LOSTMOUSE brings the choice */
				popup_was_checked = old;
				active_menu_player = init_single_menu(m, NULL, d, FALSE, d->x, d->y + d->h, TRUE, 0, 0);
				if (active_menu_player)
					break;
			}
			sel = do_menu(m, d->x, d->y + d->h);
			ret |= popup_chosen(d, m, old, sel);
			break;
		}
		case MSG_LOSTMOUSE:
		case MSG_END:
			if (active_menu_player && active_menu_player->dialog == d) {
				MENU_PLAYER *mp = active_menu_player;
				int x;
				active_menu_player = NULL;
				sel = shutdown_tree_menu(mp, &x);
				ret |= x | popup_chosen(d, m, popup_was_checked, sel);
				menu_return_mouse(d, msg);
			}
			break;
		case MSG_CHAR:
			if (n > 0 && ((c >> 8) == KEY_UP || (c >> 8) == KEY_DOWN)) {
				int i = d->d1;
				do
					i = (i + ((c >> 8) == KEY_UP ? n - 1 : 1)) % n;
				while ((!ugetc(m[i].text) || (m[i].flags & D_DISABLED)) && i != d->d1);
				if (i != d->d1) {
					d->d1 = i;
					if (cb)
						ret |= cb(d, i);
					object_message(d, MSG_DRAW, 0);
				}
				return ret | D_USED_CHAR;
			}
			break;
	}
	return ret;
}

/* ── d_stepper_proc ── */


/* A held stepper half: steps now, then every 6 ticks while the pointer
 * stays on it. s = {part (1 up, 2 down), ticks, callback results}. */
static int stepper_track(DIALOG *d, int *s, void *ptr, int phase) {
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp2;
	int part = s[0];
	(void)ptr;
	if (phase != GUI_TRACK_STEP) {
		stepper_obj = NULL;
		stepper_pressed = 0;
		object_message(d, MSG_DRAW, 0);
		return phase == GUI_TRACK_RELEASE ? s[2] : D_O_K;
	}
	int inside = mouse_in(d) && ((gui_mouse_y() < d->y + d->h / 2) == (part == 1));
	stepper_pressed = inside ? part : 0;
	if (inside && s[1]++ % 6 == 0) {
		int v = CLAMP(0, d->d2 + (part == 1 ? 1 : -1), d->d1);
		if (v != d->d2) {
			d->d2 = v;
			if (cb)
				s[2] |= cb(d, v);
		}
	}
	object_message(d, MSG_DRAW, 0);
	return D_O_K;
}

/* d_stepper_proc: little arrows; d1 max, d2 value (0..d1). The upper half
 * of the right-most stepper_w pixels increments, the lower decrements. */
int d_stepper_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp2;
	int ret = D_O_K;

	switch (msg) {
		case MSG_DRAW:
			gui_theme->stepper(gui_get_screen(), d, d == stepper_obj ? stepper_pressed : 0);
			break;
		case MSG_WANTFOCUS:
			return D_WANTFOCUS;
		case MSG_CLICK: {
			int s[12] = {0};
			s[0] = gui_mouse_y() < d->y + d->h / 2 ? 1 : 2;
			stepper_obj = d;
			return gui_track(d, stepper_track, s, NULL);
		}
		case MSG_CHAR:
			if ((c >> 8) == KEY_UP || (c >> 8) == KEY_DOWN) {
				int v = CLAMP(0, d->d2 + ((c >> 8) == KEY_UP ? 1 : -1), d->d1);
				if (v != d->d2) {
					d->d2 = v;
					if (cb)
						ret |= cb(d, v);
					object_message(d, MSG_DRAW, 0);
				}
				return ret | D_USED_CHAR;
			}
			break;
	}
	return ret;
}

/* ── d_scrollbar_proc ── */

int d_scrollbar_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int vert = d->h >= d->w;
	int page = d->dp2 ? (int)(intptr_t)d->dp2 : MAX(1, d->d1 / 10);
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp3;
	int old = d->d2, ret = D_O_K;

	switch (msg) {
		case MSG_DRAW:
			gui_theme->scrollbar(gui_get_screen(), d->x, d->y, d->w, d->h, vert, d->d1, page, d->d2, d->flags,
			                     sb_pressed(d));
			break;
		case MSG_CLICK:
			/* the callback runs on release (scroll_track) */
			ret = scroll_click(d, vert, d->x, d->y, d->w, d->h, d->d1, &d->d2, page, SB_KIND_SCROLLBAR);
			old = d->d2;
			break;
		case MSG_WHEEL:
			d->d2 = CLAMP(0, d->d2 - c, MAX(0, d->d1 - page));
			object_message(d, MSG_DRAW, 0);
			break;
		case MSG_WANTFOCUS:
			return D_WANTFOCUS;
		case MSG_CHAR: {
			int k = c >> 8, v = d->d2;
			if (k == (vert ? KEY_UP : KEY_LEFT)) v--;
			else if (k == (vert ? KEY_DOWN : KEY_RIGHT)) v++;
			else if (k == KEY_PGUP) v -= page;
			else if (k == KEY_PGDN) v += page;
			else if (k == KEY_HOME) v = 0;
			else if (k == KEY_END) v = d->d1;
			else return D_O_K;
			d->d2 = CLAMP(0, v, MAX(0, d->d1 - page));
			object_message(d, MSG_DRAW, 0);
			ret = D_USED_CHAR;
			break;
		}
	}
	if (d->d2 != old && cb)
		ret |= cb(d, d->d2);
	return ret;
}

/* ── d_progress_proc ── */

int d_progress_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW)
		gui_theme->progress(gui_get_screen(), d);
	else if (msg == MSG_IDLE && d->d2 < 0 && (gui_timer % 5) == 0)
		return D_REDRAWME; /* animate the barber pole */
	return D_O_K;
}

/* ── d_tabs_proc ── */

int gui_tab_rect(const DIALOG *d, int i, int *x, int *y, int *w, int *h) {
	const char *const *names = d->dp;
	int tx = d->x + TM.tab_overlap;
	if (!names)
		return 0;
	for (int k = 0; names[k]; k++) {
		int tw = gui_theme_text_width(GUI_FONT_CONTROL, names[k]) + 2 * TM.tab_pad;
		if (k == i) {
			*x = tx;
			*y = d->y;
			*w = tw;
			*h = TM.tab_h;
			return 1;
		}
		tx += tw - TM.tab_overlap;
	}
	return 0;
}

int d_tabs_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_TRACK)
		return gui_track_message(d, c);
	int (*cb)(DIALOG *, int) = (int (*)(DIALOG *, int))d->dp2;
	const char *const *names = d->dp;
	int n = 0, x, y, w, h, ret = D_O_K;
	while (names && names[n])
		n++;

	switch (msg) {
		case MSG_DRAW:
			gui_theme->tabs(gui_get_screen(), d);
			break;
		case MSG_WANTFOCUS:
			return D_WANTFOCUS;
		case MSG_WANTMOUSE:
			return gui_mouse_y() < d->y + TM.tab_h ? D_O_K : D_DONTWANTMOUSE;
		case MSG_CLICK:
			for (int i = 0; i < n; i++)
				if (gui_tab_rect(d, i, &x, &y, &w, &h) && point_in(gui_mouse_x(), gui_mouse_y(), x, y, w, h) &&
				    !(i < 32 && ((unsigned)d->d2 & (1u << i))) && i != d->d1) {
					d->d1 = i;
					if (cb)
						ret |= cb(d, i);
					ret |= D_REDRAW;
				}
			/* the result is delivered on release, as when Allegro waited here */
			return wait_release(d, ret);
		case MSG_CHAR:
			if (((c >> 8) == KEY_LEFT || (c >> 8) == KEY_RIGHT) && n > 0) {
				int i = d->d1;
				do
					i = (i + ((c >> 8) == KEY_LEFT ? n - 1 : 1)) % n;
				while ((i < 32 && ((unsigned)d->d2 & (1u << i))) && i != d->d1);
				if (i != d->d1) {
					d->d1 = i;
					if (cb)
						ret |= cb(d, i);
					ret |= D_REDRAW;
				}
				return ret | D_USED_CHAR;
			}
			break;
	}
	return ret;
}

/* ── d_desktop_icon_proc ── */

int d_desktop_icon_proc(int msg, DIALOG *d, int c) {
	switch (msg) {
		case MSG_DRAW:
			gui_theme->desktop_icon(gui_get_screen(), d);
			break;
		case MSG_CLICK:
			/* select this icon, deselect the other desktop icons */
			if (active_dialog)
				for (DIALOG *o = active_dialog; o->proc; o++)
					if (o != d && o->proc == d_desktop_icon_proc && (o->flags & D_SELECTED)) {
						o->flags &= ~D_SELECTED;
						o->flags |= D_DIRTY;
					}
			d->flags |= D_SELECTED;
			object_message(d, MSG_DRAW, 0);
			break;
		case MSG_DCLICK:
		case MSG_KEY:
			if (d->flags & D_EXIT)
				return D_CLOSE;
			break;
	}
	return D_O_K;
}

/* ══ Overridable procedures used by the standard dialogs ═══════════════ */

#define MAKE_PROC(proc, default)                                \
	int _##proc(int msg, DIALOG *d, int c) {                     \
		return proc ? proc(msg, d, c) : default(msg, d, c);     \
	}

MAKE_PROC(gui_shadow_box_proc, d_shadow_box_proc)
MAKE_PROC(gui_ctext_proc, d_ctext_proc)
MAKE_PROC(gui_button_proc, d_button_proc)
MAKE_PROC(gui_edit_proc, d_edit_proc)
MAKE_PROC(gui_list_proc, d_text_list_proc)
MAKE_PROC(gui_text_list_proc, d_text_list_proc)

/* ══ Alerts ════════════════════════════════════════════════════════════ */

/* the icon of an icon-style alert */
static int alert_icon_proc(int msg, DIALOG *d, int c) {
	if (msg == MSG_DRAW && d->d1 != GUI_ALERT_NONE)
		gui_theme->alert_icon(gui_get_screen(), d->d1, d->x, d->y);
	return D_O_K;
}

static DIALOG alert_dialog[] = {
	/* (dialog proc)        (x) (y) (w) (h) (fg) (bg) (key) (flags) (d1) (d2) (dp) (dp2) (dp3) */
	{_gui_shadow_box_proc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL},
	{_gui_ctext_proc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL},
	{_gui_ctext_proc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL},
	{_gui_ctext_proc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL},
	{_gui_button_proc, 0, 0, 0, 0, 0, 0, 0, D_EXIT, 0, 0, NULL, NULL, NULL},
	{_gui_button_proc, 0, 0, 0, 0, 0, 0, 0, D_EXIT, 0, 0, NULL, NULL, NULL},
	{_gui_button_proc, 0, 0, 0, 0, 0, 0, 0, D_EXIT, 0, 0, NULL, NULL, NULL},
	{alert_icon_proc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL},
	{d_yield_proc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL},
	{NULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, NULL, NULL, NULL}};

#define A_S1 1
#define A_S2 2
#define A_S3 3
#define A_B1 4
#define A_B2 5
#define A_B3 6
#define A_ICON 7

/* Allegro's alert3 layout: centred text and evenly sized buttons. */
static void alert_layout_allegro(const char *s1, const char *s2, const char *s3, const char *b1,
                                 const char *b2, const char *b3, int c1, int c2, int c3) {
	char tmp[16];
	int avg_w, avg_h;
	int len1 = 0, len2, len3;
	int maxlen = 0;
	int buttons = 0;
	int b[3];
	int c;

#define SORT_OUT_BUTTON(x)                              \
	{                                                   \
		if (b##x) {                                     \
			alert_dialog[A_B##x].flags &= ~D_HIDDEN;    \
			alert_dialog[A_B##x].key = c##x;            \
			alert_dialog[A_B##x].dp = (char *)b##x;     \
			len##x = gui_strlen(b##x);                  \
			b[buttons++] = A_B##x;                      \
		} else {                                        \
			alert_dialog[A_B##x].flags |= D_HIDDEN;     \
			len##x = 0;                                 \
		}                                               \
	}

	usetc(tmp + usetc(tmp, ' '), 0);
	avg_w = gui_font_width(gui_current_font(), tmp);
	avg_h = cur_text_h();

	alert_dialog[0].proc = _gui_shadow_box_proc;
	for (c = A_S1; c <= A_S3; c++) {
		alert_dialog[c].proc = _gui_ctext_proc;
		alert_dialog[c].d1 = alert_dialog[c].d2 = 0;
	}
	alert_dialog[A_ICON].flags |= D_HIDDEN;

	alert_dialog[A_S1].dp = alert_dialog[A_S2].dp = alert_dialog[A_S3].dp = alert_dialog[A_B1].dp =
	    alert_dialog[A_B2].dp = empty_string;

	if (s1) {
		alert_dialog[A_S1].dp = (char *)s1;
		maxlen = gui_font_width(gui_current_font(), s1);
	}
	if (s2) {
		alert_dialog[A_S2].dp = (char *)s2;
		len1 = gui_font_width(gui_current_font(), s2);
		if (len1 > maxlen)
			maxlen = len1;
	}
	if (s3) {
		alert_dialog[A_S3].dp = (char *)s3;
		len1 = gui_font_width(gui_current_font(), s3);
		if (len1 > maxlen)
			maxlen = len1;
	}

	SORT_OUT_BUTTON(1);
	SORT_OUT_BUTTON(2);
	SORT_OUT_BUTTON(3);

	len1 = MAX(len1, MAX(len2, len3)) + avg_w * 3;
	if (len1 * buttons > maxlen)
		maxlen = len1 * buttons;

	maxlen += avg_w * 4;
	alert_dialog[0].w = maxlen;
	alert_dialog[A_S1].w = alert_dialog[A_S2].w = alert_dialog[A_S3].w = maxlen - avg_w * 2;
	alert_dialog[A_S1].x = alert_dialog[A_S2].x = alert_dialog[A_S3].x = alert_dialog[0].x + avg_w;

	alert_dialog[A_B1].w = alert_dialog[A_B2].w = alert_dialog[A_B3].w = len1;

	alert_dialog[A_B1].x = alert_dialog[A_B2].x = alert_dialog[A_B3].x = alert_dialog[0].x + maxlen / 2 - len1 / 2;

	if (buttons == 3) {
		alert_dialog[b[0]].x = alert_dialog[0].x + maxlen / 2 - len1 * 3 / 2 - avg_w;
		alert_dialog[b[2]].x = alert_dialog[0].x + maxlen / 2 + len1 / 2 + avg_w;
	} else if (buttons == 2) {
		alert_dialog[b[0]].x = alert_dialog[0].x + maxlen / 2 - len1 - avg_w;
		alert_dialog[b[1]].x = alert_dialog[0].x + maxlen / 2 + avg_w;
	}

	alert_dialog[0].h = avg_h * 8;
	alert_dialog[A_S1].y = alert_dialog[0].y + avg_h;
	alert_dialog[A_S2].y = alert_dialog[0].y + avg_h * 2;
	alert_dialog[A_S3].y = alert_dialog[0].y + avg_h * 3;
	alert_dialog[A_S1].h = alert_dialog[A_S2].h = alert_dialog[A_S3].h = avg_h;
	alert_dialog[A_B1].y = alert_dialog[A_B2].y = alert_dialog[A_B3].y = alert_dialog[0].y + avg_h * 5;
	alert_dialog[A_B1].h = alert_dialog[A_B2].h = alert_dialog[A_B3].h = avg_h * 2;
#undef SORT_OUT_BUTTON
}

/* Icon-style layout (Mac / Windows / GEM): icon at the top left, text to
 * its right, buttons along the bottom right, first button the default. */
static void alert_layout_icon(int icon, const char *s1, const char *s2, const char *s3, const char *b1,
                              const char *b2, const char *b3, int c1, int c2, int c3) {
	const char *s[3] = {s1, s2, s3};
	const char *bt[3] = {b1, b2, b3};
	int keys[3] = {c1, c2, c3};
	int pad = TM.alert_pad, isz = icon != GUI_ALERT_NONE ? TM.alert_icon : 0;
	int th = gui_theme_text_height(GUI_FONT_CONTROL), line_h = th + 2;
	int text_w = 0, lines = 0, bw = TM.alert_button_w, bh = TM.alert_button_h, nb = 0;
	int x0, y0, w, h, tx;

	for (int i = 0; i < 3; i++)
		if (s[i] && ugetc(s[i])) {
			text_w = MAX(text_w, gui_theme_text_width(GUI_FONT_CONTROL, s[i]));
			lines = i + 1;
		}
	for (int i = 0; i < 3; i++)
		if (bt[i]) {
			bw = MAX(bw, gui_button_width(bt[i]));
			nb++;
		}

	tx = pad + (isz ? isz + pad : 0);
	w = MAX(tx + text_w + pad, pad + nb * bw + (nb - 1) * TM.spacing + pad);
	h = pad + MAX(isz, lines * line_h) + pad + bh + pad;
	x0 = alert_dialog[0].x;
	y0 = alert_dialog[0].y;

	alert_dialog[0].proc = d_dialog_frame_proc;
	alert_dialog[0].w = w;
	alert_dialog[0].h = h;
	alert_dialog[0].dp = NULL;

	alert_dialog[A_ICON].flags &= ~D_HIDDEN;
	alert_dialog[A_ICON].d1 = icon;
	alert_dialog[A_ICON].x = x0 + pad;
	alert_dialog[A_ICON].y = y0 + pad;
	alert_dialog[A_ICON].w = alert_dialog[A_ICON].h = isz;

	for (int i = 0; i < 3; i++) {
		DIALOG *o = &alert_dialog[A_S1 + i];
		o->proc = d_label_proc;
		o->dp = s[i] ? (char *)s[i] : empty_string;
		o->d1 = GUI_FONT_CONTROL;
		o->d2 = 0;
		o->x = x0 + tx;
		o->y = y0 + pad + i * line_h;
		o->w = text_w;
		o->h = th;
	}

	/* buttons right-aligned in reading order, b1 the default */
	int bx = x0 + w - pad - nb * bw - (nb - 1) * TM.spacing;
	for (int i = 0; i < 3; i++) {
		DIALOG *o = &alert_dialog[A_B1 + i];
		if (!bt[i]) {
			o->flags |= D_HIDDEN;
			continue;
		}
		o->flags = D_EXIT | (i == 0 ? D_DEFAULT : 0);
		o->key = keys[i];
		o->dp = (char *)bt[i];
		o->x = bx;
		o->y = y0 + h - pad - bh;
		o->w = bw;
		o->h = bh;
		bx += bw + TM.spacing;
	}
	/* Mac order: the default button is the right-most */
	if (nb >= 2 && TM.alert_button_order == 0) {
		int last = A_B1 + nb - 1, first_x = alert_dialog[A_B1].x;
		alert_dialog[A_B1].x = alert_dialog[last].x;
		for (int i = A_B1 + 1; i <= last; i++) {
			int t = alert_dialog[i].x;
			alert_dialog[i].x = first_x;
			first_x = t;
		}
	}
}

DIALOG *gui_alert_dialog(int icon, const char *s1, const char *s2, const char *s3, const char *b1,
                         const char *b2, const char *b3, int c1, int c2, int c3) {
	if (!refresh_theme())
		return NULL;
	for (int c = 0; alert_dialog[c].proc; c++) {
		alert_dialog[c].x = alert_dialog[c].y = 0;
		alert_dialog[c].flags &= ~(D_HIDDEN | D_SELECTED | D_GOTFOCUS | D_GOTMOUSE | D_DEFAULT);
	}
	for (int c = A_B1; c <= A_B3; c++)
		alert_dialog[c].flags |= D_EXIT;

	if (TM.alert_style == GUI_ALERT_STYLE_ALLEGRO && icon == GUI_ALERT_NONE)
		alert_layout_allegro(s1, s2, s3, b1, b2, b3, c1, c2, c3);
	else
		alert_layout_icon(icon, s1, s2, s3, b1, b2, b3, c1, c2, c3);

	centre_dialog(alert_dialog);
	set_dialog_color(alert_dialog, gui_fg_color, gui_bg_color);
	for (int c = 0; alert_dialog[c].proc; c++)
		if (alert_dialog[c].proc == _gui_ctext_proc)
			alert_dialog[c].bg = -1;
	return alert_dialog;
}

static int alert_ex_run(int icon, const char *s1, const char *s2, const char *s3, const char *b1,
                        const char *b2, const char *b3, int c1, int c2, int c3) {
	int c;
	if (!gui_blocking_allowed)
		return -1; /* use alert_async */
	if (!gui_alert_dialog(icon, s1, s2, s3, b1, b2, b3, c1, c2, c3))
		return -1; /* no theme */

	clear_keybuf();
	while (gui_mouse_b())
		gui_poll();

	c = popup_dialog(alert_dialog, A_B1);

	if (c == A_B1)
		return 1;
	else if (c == A_B2)
		return 2;
	else
		return 3;
}

int alert_ex(int icon, const char *s1, const char *s2, const char *s3, const char *b1, const char *b2,
             const char *b3, int c1, int c2, int c3) {
	int ret;
	blocking_depth++;
	ret = alert_ex_run(icon, s1, s2, s3, b1, b2, b3, c1, c2, c3);
	blocking_depth--;
	return ret;
}

/* ══ Non-blocking dialogs: a stack the host steps with gui_update ═════ */

typedef struct GUI_MODAL {
	DIALOG_PLAYER *player;
	DIALOG *dialog;
	BITMAP *saved; /* what was under the dialog (restore_bg) */
	int x, y;
	GUI_DONE_FN done;
	void *user;
	void *owned; /* alert_async: the dialog copy and its strings */
	int alert;   /* map the exit object to 1/2/3 */
	int closing; /* popped while gui_update was running it: removed afterwards */
	int report;  /* closing: call done */
} GUI_MODAL;

static void modal_flush(void);


int gui_push_dialog(DIALOG *dialog, int focus_obj, int restore_bg, GUI_DONE_FN done, void *user) {
	GUI_MODAL m;
	memset(&m, 0, sizeof(m));
	if (!dialog || !refresh_theme())
		return -1;
	if (modal_n == modal_cap) {
		int cap = modal_cap ? modal_cap * 2 : 4;
		GUI_MODAL *n = realloc(modals, (size_t)cap * sizeof(GUI_MODAL));
		if (!n)
			return -1;
		modals = n;
		modal_cap = cap;
	}
	if (restore_bg && gui_get_screen() && dialog->w > 0 && dialog->h > 0) {
		BITMAP *scr = gui_get_screen();
		m.saved = create_bitmap_ex(bitmap_color_depth(scr), dialog->w, dialog->h);
		m.x = dialog->x;
		m.y = dialog->y;
		if (m.saved)
			blit(scr, m.saved, m.x, m.y, 0, 0, dialog->w, dialog->h);
	}
	/* a press held in the dialog underneath must not survive (and fire on
	 * release) once this one covers it */
	if (modal_n > 0 && modals[modal_n - 1].player->capture_obj)
		track_deliver(modals[modal_n - 1].player, GUI_TRACK_ABORT);
	m.player = init_dialog(dialog, focus_obj);
	if (!m.player) {
		if (m.saved)
			destroy_bitmap(m.saved);
		return -1;
	}
	m.dialog = dialog;
	m.done = done;
	m.user = user;
	modals[modal_n++] = m;
	return modal_n;
}

static int modal_live(void) {
	int n = 0;
	for (int i = 0; i < modal_n; i++)
		n += !modals[i].closing;
	return n;
}

int gui_dialog_depth(void) { return modal_live(); }

DIALOG_PLAYER *gui_top_player(void) {
	for (int i = modal_n - 1; i >= 0; i--)
		if (!modals[i].closing)
			return modals[i].player;
	return NULL;
}

/* Remove entry i: shut it down, restore the background, report. While a
 * dialog is being updated nothing is freed, the entry is only marked. */
static void modal_remove(int i, int report) {
	GUI_MODAL m;
	int ret;
	if (i < 0 || i >= modal_n)
		return;
	if (modal_busy) {
		if (!modals[i].closing) {
			modals[i].closing = TRUE;
			modals[i].report = report;
		}
		return;
	}
	m = modals[i];
	memmove(modals + i, modals + i + 1, (size_t)(modal_n - i - 1) * sizeof(GUI_MODAL));
	modal_n--;
	ret = shutdown_dialog(m.player);
	if (m.saved) {
		if (gui_get_screen())
			blit(m.saved, gui_get_screen(), 0, 0, m.x, m.y, m.saved->w, m.saved->h);
		destroy_bitmap(m.saved);
	}
	if (m.alert)
		ret = ret == A_B1 ? 1 : ret == A_B2 ? 2 : ret == A_B3 ? 3 : -1;
	free(m.owned);
	if (report && m.done)
		m.done(ret, m.user);
}

/* Remove the entries marked while gui_update ran, topmost first. */
static void modal_flush(void) {
	for (int i = modal_n - 1; i >= 0 && !modal_busy; i--)
		if (i < modal_n && modals[i].closing) {
			modals[i].closing = FALSE;
			modal_remove(i, modals[i].report);
			i = modal_n; /* a done callback may have pushed or popped: rescan */
		}
}

int gui_update(void) {
	DIALOG_PLAYER *p = gui_top_player();
	int alive;
	if (!p)
		return 0;
	modal_busy++;
	alive = update_dialog(p);
	modal_busy--;
	/* close the dialog that was updated, not whatever its callbacks pushed */
	if (!alive)
		for (int i = 0; i < modal_n; i++)
			if (modals[i].player == p) {
				modal_remove(i, TRUE);
				break;
			}
	if (!modal_busy)
		modal_flush();
	return modal_live();
}

void gui_close_all(int report) {
	if (modal_busy) { /* marked now, removed when gui_update returns */
		for (int i = 0; i < modal_n; i++)
			modal_remove(i, report);
		return;
	}
	while (modal_n > 0) {
		GUI_MODAL *m = &modals[modal_n - 1];
		modal_remove(modal_n - 1, m->closing ? m->report : report);
	}
}

int alert_async(int icon, const char *s1, const char *s2, const char *s3, const char *b1, const char *b2,
                const char *b3, int c1, int c2, int c3, GUI_DONE_FN done, void *user) {
	const char *in[6] = {s1, s2, s3, b1, b2, b3};
	char *out[6] = {NULL};
	size_t len = sizeof(alert_dialog), at;
	if (!gui_has_theme())
		return -1;
	for (int i = 0; i < 6; i++)
		if (in[i])
			len += strlen(in[i]) + 1;
	char *block = malloc(len);
	if (!block)
		return -1;
	/* the strings are copied: the caller's may not live as long as the alert */
	at = sizeof(alert_dialog);
	for (int i = 0; i < 6; i++)
		if (in[i]) {
			out[i] = block + at;
			strcpy(out[i], in[i]);
			at += strlen(in[i]) + 1;
		}
	DIALOG *dlg = (DIALOG *)(void *)block;
	memcpy(dlg, gui_alert_dialog(icon, out[0], out[1], out[2], out[3], out[4], out[5], c1, c2, c3),
	       sizeof(alert_dialog));
	clear_keybuf();
	if (gui_push_dialog(dlg, A_B1, TRUE, done, user) < 0) {
		free(block);
		return -1;
	}
	modals[modal_n - 1].owned = block;
	modals[modal_n - 1].alert = TRUE;
	return modal_n;
}

/* alert3: up to three lines of text and three buttons; returns 1, 2 or 3. */
int alert3(const char *s1, const char *s2, const char *s3, const char *b1, const char *b2, const char *b3, int c1,
           int c2, int c3) {
	return alert_ex(GUI_ALERT_NONE, s1, s2, s3, b1, b2, b3, c1, c2, c3);
}

/* alert: up to three lines of text and one or two buttons; returns 1 or 2. */
int alert(const char *s1, const char *s2, const char *s3, const char *b1, const char *b2, int c1, int c2) {
	int ret = alert3(s1, s2, s3, b1, b2, NULL, c1, c2, 0);
	if (ret > 2)
		ret = 2;
	return ret;
}

/* ══ Contexts ══════════════════════════════════════════════════════════ */

static const GUI_VARS default_vars = GUI_VARS_DEFAULTS;

GUI_CONTEXT *gui_context_create(void) {
	GUI_CONTEXT *ctx = calloc(1, sizeof(GUI_CONTEXT));
	if (!ctx)
		return NULL;
	ctx->v = default_vars;
	return ctx;
}

GUI_CONTEXT *gui_context_current(void) { return gui_ctx; }

GUI_CONTEXT *gui_context_make_current(GUI_CONTEXT *ctx) {
	GUI_CONTEXT *prev = gui_ctx;
	if (!ctx)
		ctx = &default_ctx;
	if (ctx == prev)
		return prev;
	gui_vars = &ctx->v;
	/* the allegro theme struct is shared and built from the colours and
	 * font of whoever loaded it last */
	if (gui_theme_follows_globals(gui_theme))
		refresh_theme();
	return prev;
}

void gui_context_destroy(GUI_CONTEXT *ctx) {
	GUI_CONTEXT *prev;
	if (!ctx || ctx == &default_ctx)
		return;
	prev = gui_context_make_current(ctx);
	gui_close_all(FALSE);
	/* players the owner never shut down (this frees them) */
	while (first_active_dialog_player)
		shutdown_dialog(first_active_dialog_player->player);
	free(ev_queue);
	free(modals);
	gui_context_make_current(prev == ctx ? NULL : prev);
	free(ctx);
}
