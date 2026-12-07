/*
 * al_gui_host.c - the embedding API (al_gui_host.h) over al_gui contexts,
 * the non-blocking dialog stack and resource scripts.
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_host.h"
#include "al_gui_res.h"
#include "al_gui_theme.h"

/* the ALGUI_KEY_* / ALGUI_CURSOR_* values must mirror al_gui's */
#define HOST_ASSERT(name, cond) typedef char host_assert_##name[(cond) ? 1 : -1]
HOST_ASSERT(key_a, ALGUI_KEY_A == KEY_A);
HOST_ASSERT(key_0, ALGUI_KEY_0 == KEY_0);
HOST_ASSERT(key_f1, ALGUI_KEY_F1 == KEY_F1);
HOST_ASSERT(key_esc, ALGUI_KEY_ESC == KEY_ESC);
HOST_ASSERT(key_space, ALGUI_KEY_SPACE == KEY_SPACE);
HOST_ASSERT(key_down, ALGUI_KEY_DOWN == KEY_DOWN);
HOST_ASSERT(key_pause, ALGUI_KEY_PAUSE == KEY_PAUSE);
HOST_ASSERT(key_max, ALGUI_KEY_MAX == KEY_MAX);
HOST_ASSERT(cursor_busy, ALGUI_CURSOR_BUSY == GUI_CURSOR_BUSY);
HOST_ASSERT(cursor_ibeam, ALGUI_CURSOR_IBEAM == GUI_CURSOR_IBEAM);

#define TICK_MS   20
#define MAX_AHEAD 5  /* ticks input may run ahead of the clock */
#define EVENT_QUEUE_MAX 1024 /* undrained events kept */
#define MAX_CATCH 10 /* ticks per update when the frame was long */

typedef struct {
	int index, value;
	unsigned hash; /* edit text */
} SNAP;

typedef struct {
	char *id;
	char *text; /* set_text of a label / button: the host owns the string */
} OWNED_TEXT;

struct ALGUI_HOST {
	GUI_CONTEXT *ctx;
	BITMAP *bmp, *shown; /* target, and what the last algui_host_dirty saw */
	GUI_THEME *theme;
	GUI_RES *res;
	char *dialog_name;
	DIALOG *root;
	int root_open, rebuilding;
	DIALOG_PLAYER *root_player; /* valid while root_open */
	BITMAP **images;
	char **image_names; /* parallel to images: kept so a theme change can rebind them */
	int n_images;
	char *script_text, *script_name; /* kept so a theme change can reparse */
	OWNED_TEXT *texts;
	int n_texts;
	SNAP *snap;
	int n_snap;
	ALGUI_EVENT *ev;
	int ev_head, ev_n, ev_cap;
	int mx, my, mb, mods;
	int acc; /* ms not yet ticked (negative: ran ahead) */
};

typedef struct {
	ALGUI_HOST *h;
	char tag[ALGUI_ID_MAX];
} ALERT_TAG;

static char *host_strdup(const char *s) {
	size_t n = strlen(s) + 1;
	char *p = malloc(n);
	if (p)
		memcpy(p, s, n);
	return p;
}
#define strdup host_strdup

/* ── errors, log ─────────────────────────────────────────────────────── */

static char host_err[256];
static ALGUI_LOG_FN log_fn;
static void *log_user;

void algui_set_log(ALGUI_LOG_FN fn, void *user) {
	log_fn = fn;
	log_user = user;
}

static int fail(const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(host_err, sizeof(host_err), fmt, ap);
	va_end(ap);
	if (log_fn)
		log_fn(2, host_err, log_user);
	return 0;
}

const char *algui_host_error(void) { return host_err; }

/* ── context switching ───────────────────────────────────────────────── */

typedef struct {
	GUI_CONTEXT *ctx;
	AL_GFX_STATE gfx;
} SAVED;

/* Every entry point runs in its own context and in a known al_gfx state
 * (32-bit, solid drawing); the caller's state (an engine binding drawing in
 * xor mode with a trans blender, ...) is restored on the way out, and the
 * themes' alpha blending doesn't leak to it. */
static SAVED enter(const ALGUI_HOST *h) {
	SAVED s;
	s.ctx = gui_context_make_current(h->ctx);
	al_gfx_state_save(&s.gfx);
	if (s.gfx.color_depth != 32)
		set_color_depth(32);
	solid_mode();
	return s;
}

static void leave(SAVED s) {
	al_gfx_state_restore(&s.gfx);
	gui_context_make_current(s.ctx);
}

/* ── events ──────────────────────────────────────────────────────────── */

static void copy_str(char *dst, size_t size, const char *src) {
	snprintf(dst, size, "%s", src ? src : "");
}

static void push_event(ALGUI_HOST *h, int type, const char *id, int value, const char *text) {
	ALGUI_EVENT *e;
	if (h->ev_n - h->ev_head >= EVENT_QUEUE_MAX)
		h->ev_head++; /* nobody polls: drop the oldest */
	if (h->ev_head > 0 && h->ev_n == h->ev_cap) {
		memmove(h->ev, h->ev + h->ev_head, (size_t)(h->ev_n - h->ev_head) * sizeof(ALGUI_EVENT));
		h->ev_n -= h->ev_head;
		h->ev_head = 0;
	}
	if (h->ev_n == h->ev_cap) {
		int cap = h->ev_cap ? h->ev_cap * 2 : 16;
		ALGUI_EVENT *p = realloc(h->ev, (size_t)cap * sizeof(ALGUI_EVENT));
		if (!p)
			return;
		h->ev = p;
		h->ev_cap = cap;
	}
	e = &h->ev[h->ev_n++];
	memset(e, 0, sizeof(*e));
	e->type = type;
	e->value = value;
	copy_str(e->id, sizeof(e->id), id);
	copy_str(e->text, sizeof(e->text), text);
}

int algui_host_poll_event(ALGUI_HOST *h, ALGUI_EVENT *ev) {
	if (!h || h->ev_head >= h->ev_n) {
		if (h)
			h->ev_head = h->ev_n = 0;
		return 0;
	}
	*ev = h->ev[h->ev_head++];
	return 1;
}

/* ── control state ───────────────────────────────────────────────────── */

static unsigned str_hash(const char *s) {
	unsigned v = 2166136261u;
	while (s && *s)
		v = (v ^ (unsigned char)*s++) * 16777619u;
	return v;
}

static int obj_value(DIALOG *root, int i) {
	DIALOG *d = &root[i];
	switch (gui_res_value_kind(root, i)) {
		case GUI_RES_VALUE_FLAG: return (d->flags & D_MIXED) ? 2 : (d->flags & D_SELECTED) ? 1 : 0;
		case GUI_RES_VALUE_POS: return d->d2;
		case GUI_RES_VALUE_SEL: return d->d1;
		case GUI_RES_VALUE_EDIT: return d->dp ? atoi(d->dp) : 0;
		default: return 0;
	}
}

static void snap_one(ALGUI_HOST *h, SNAP *s) {
	DIALOG *d = &h->root[s->index];
	s->value = obj_value(h->root, s->index);
	s->hash = gui_res_value_kind(h->root, s->index) == GUI_RES_VALUE_EDIT ? str_hash(d->dp) : 0;
}

/* every object with an id and a value */
static void snap_build(ALGUI_HOST *h) {
	int n = 0;
	free(h->snap);
	h->snap = NULL;
	h->n_snap = 0;
	if (!h->root)
		return;
	while (h->root[n].proc)
		n++;
	h->snap = calloc((size_t)n + 1, sizeof(SNAP));
	if (!h->snap)
		return;
	for (int i = 0; i < n; i++)
		if (gui_res_id(h->root, i) && gui_res_value_kind(h->root, i) != GUI_RES_VALUE_NONE) {
			h->snap[h->n_snap].index = i;
			snap_one(h, &h->snap[h->n_snap++]);
		}
}

static void snap_diff(ALGUI_HOST *h) {
	for (int k = 0; k < h->n_snap; k++) {
		SNAP *s = &h->snap[k];
		SNAP now = *s;
		snap_one(h, &now);
		if (now.value != s->value || now.hash != s->hash) {
			DIALOG *d = &h->root[s->index];
			int edit = gui_res_value_kind(h->root, s->index) == GUI_RES_VALUE_EDIT;
			*s = now;
			push_event(h, ALGUI_EVENT_CHANGED, gui_res_id(h->root, s->index), now.value,
			           edit ? (const char *)d->dp : NULL);
		}
	}
}

static void snap_refresh_index(ALGUI_HOST *h, int index) {
	for (int k = 0; k < h->n_snap; k++)
		if (h->snap[k].index == index)
			snap_one(h, &h->snap[k]);
}

/* ── dialogs ─────────────────────────────────────────────────────────── */

static int on_activate(void *user, const char *id, int kind, int value) {
	ALGUI_HOST *h = user;
	push_event(h, ALGUI_EVENT_ACTIVATED, id, kind == GUI_RES_BUTTON ? value : 0, NULL);
	return D_O_K;
}

static void root_done(int result, void *user) {
	ALGUI_HOST *h = user;
	h->root_open = 0;
	h->root_player = NULL;
	if (h->rebuilding)
		return;
	snap_diff(h); /* changes made by the closing click */
	push_event(h, ALGUI_EVENT_CLOSED, result >= 0 ? gui_res_id(h->root, result) : NULL, result, NULL);
}

static void alert_done(int result, void *user) {
	ALERT_TAG *t = user;
	push_event(t->h, ALGUI_EVENT_MODAL_RESULT, t->tag, result, NULL);
	free(t);
}

static void free_images(ALGUI_HOST *h) {
	for (int i = 0; i < h->n_images; i++) {
		destroy_bitmap(h->images[i]);
		free(h->image_names[i]);
	}
	free(h->images);
	free(h->image_names);
	h->images = NULL;
	h->image_names = NULL;
	h->n_images = 0;
}

static void free_texts(ALGUI_HOST *h) {
	for (int i = 0; i < h->n_texts; i++) {
		free(h->texts[i].id);
		free(h->texts[i].text);
	}
	free(h->texts);
	h->texts = NULL;
	h->n_texts = 0;
}

/* close everything (no events), free the root dialog */
static void close_all(ALGUI_HOST *h) {
	h->rebuilding = 1;
	gui_close_all(TRUE); /* alerts report -1 */
	h->rebuilding = 0;
	if (h->root)
		gui_res_dialog_free(h->root);
	h->root = NULL;
	h->root_open = 0;
	h->root_player = NULL;
	free(h->snap);
	h->snap = NULL;
	h->n_snap = 0;
}

static int open_root(ALGUI_HOST *h) {
	DIALOG *d = gui_res_dialog(h->res, h->dialog_name);
	if (!d)
		return fail("%s", gui_res_error());
	h->root = d;
	snap_build(h);
	clear_to_color(h->bmp, makecol(0, 0, 0));
	if (gui_push_dialog(d, gui_res_focus(d), FALSE, root_done, h) < 0)
		return fail("cannot open dialog '%s'", h->dialog_name);
	h->root_open = 1;
	h->root_player = gui_top_player();
	return 1;
}

/* Rebuild the root dialog for a new size / theme, keeping its state. */
typedef struct {
	int value, flags;
	char *text;
} KEEP;

/* swap in a new target (resize), after everything drawn on the old one closed */
static void set_target(ALGUI_HOST *h, BITMAP *target) {
	if (!target)
		return;
	gui_set_screen(target);
	destroy_bitmap(h->bmp);
	h->bmp = target;
	if (h->shown) {
		destroy_bitmap(h->shown);
		h->shown = NULL;
	}
}

/* Rebuild the open root dialog for a new target size (new_target may be
 * NULL), keeping control state. A dialog that already closed
 * itself is not reopened. */
static int rebuild(ALGUI_HOST *h, BITMAP *new_target) {
	int n = 0, ok;
	KEEP *keep;
	const int kept_flags = D_SELECTED | D_MIXED | D_DISABLED | D_HIDDEN;
	if (!h->root || !h->root_open) {
		h->rebuilding = 1;
		gui_close_all(TRUE); /* alerts over a closed dialog */
		h->rebuilding = 0;
		set_target(h, new_target);
		clear_to_color(h->bmp, makecol(0, 0, 0));
		return 1;
	}
	while (h->root[n].proc)
		n++;
	keep = calloc((size_t)n + 1, sizeof(KEEP));
	if (!keep) {
		if (new_target)
			destroy_bitmap(new_target);
		return fail("out of memory");
	}
	for (int i = 0; i < n; i++) {
		keep[i].flags = h->root[i].flags & kept_flags;
		keep[i].value = gui_res_value_kind(h->root, i) == GUI_RES_VALUE_POS ? h->root[i].d2 : h->root[i].d1;
		if (gui_res_value_kind(h->root, i) == GUI_RES_VALUE_EDIT && h->root[i].dp)
			keep[i].text = strdup(h->root[i].dp);
	}
	close_all(h);
	set_target(h, new_target);
	ok = open_root(h);
	if (ok) {
		/* the same script and dialog: the objects line up */
		for (int i = 0; i < n && h->root[i].proc; i++) {
			DIALOG *d = &h->root[i];
			int kind = gui_res_value_kind(h->root, i);
			d->flags = (d->flags & ~kept_flags) | keep[i].flags;
			if (kind == GUI_RES_VALUE_POS)
				d->d2 = keep[i].value;
			else if (kind == GUI_RES_VALUE_SEL)
				d->d1 = keep[i].value;
			else if (kind == GUI_RES_VALUE_EDIT && keep[i].text)
				snprintf(d->dp, (size_t)(d->d1 + 1) * 4, "%s", keep[i].text);
		}
		/* texts the host set */
		for (int k = 0; k < h->n_texts; k++) {
			int i = gui_res_find(h->root, h->texts[k].id);
			if (i >= 0) {
				if (gui_res_text_kind(h->root, i) == GUI_RES_TEXT_DP2)
					h->root[i].dp2 = h->texts[k].text;
				else
					h->root[i].dp = h->texts[k].text;
			}
		}
		snap_build(h);
	}
	for (int i = 0; i < n; i++)
		free(keep[i].text);
	free(keep);
	return ok;
}

/* ── lifecycle ───────────────────────────────────────────────────────── */

const char *algui_version(void) { return ALGFX_VERSION_STR; }
int algui_version_number(void) { return ALGFX_VERSION; }

int algui_theme_count(void) {
	int n = 0;
	while (gui_themes()[n])
		n++;
	return n;
}

const char *algui_theme_name(int index) {
	return index >= 0 && index < algui_theme_count() ? gui_themes()[index]->name : NULL;
}

const char *algui_theme_title(int index) {
	return index >= 0 && index < algui_theme_count() ? gui_themes()[index]->title : NULL;
}

/* the theme is always named: there is no default one */
static GUI_THEME *find_theme(const char *name) { return name ? gui_theme_by_name(name) : NULL; }

ALGUI_HOST *algui_host_create(int width, int height, const char *theme) {
	ALGUI_HOST *h;
	GUI_THEME *t = find_theme(theme);
	SAVED s;
	if (width <= 0 || height <= 0) {
		fail("bad size %dx%d", width, height);
		return NULL;
	}
	if (!t) {
		if (theme)
			fail("unknown theme '%s'", theme);
		else
			fail("no theme given (there is no default theme)");
		return NULL;
	}
	h = calloc(1, sizeof(ALGUI_HOST));
	if (!h)
		return NULL;
	h->ctx = gui_context_create();
	h->bmp = create_bitmap_ex(32, width, height);
	if (!h->ctx || !h->bmp) {
		if (h->bmp)
			destroy_bitmap(h->bmp);
		gui_context_destroy(h->ctx);
		free(h);
		fail("out of memory");
		return NULL;
	}
	h->theme = t;
	h->mx = width / 2;
	h->my = height / 2;
	s = enter(h);
	gui_blocking_allowed = FALSE;
	gui_set_screen(h->bmp);
	/* a new context has Allegro's 8-bit palette indices (255 / 8 / 0), which
	 * are red / black in 32-bit: the allegro theme draws with these */
	gui_fg_color = makecol(0, 0, 0);
	gui_mg_color = makecol(128, 128, 128);
	gui_bg_color = makecol(255, 255, 255);
	gui_set_theme(t);
	clear_to_color(h->bmp, makecol(0, 0, 0));
	leave(s);
	return h;
}

void algui_host_destroy(ALGUI_HOST *h) {
	SAVED s;
	if (!h)
		return;
	s = enter(h);
	close_all(h);
	leave(s);
	gui_context_destroy(h->ctx);
	if (h->res)
		gui_res_free(h->res);
	free_images(h);
	free_texts(h);
	free(h->dialog_name);
	free(h->script_text);
	free(h->script_name);
	free(h->ev);
	if (h->shown)
		destroy_bitmap(h->shown);
	destroy_bitmap(h->bmp);
	free(h);
}

int algui_host_width(const ALGUI_HOST *h) { return h ? h->bmp->w : 0; }
int algui_host_height(const ALGUI_HOST *h) { return h ? h->bmp->h : 0; }

int algui_host_resize(ALGUI_HOST *h, int width, int height) {
	BITMAP *b;
	SAVED s;
	int ok;
	if (!h || width <= 0 || height <= 0)
		return fail("bad size %dx%d", width, height);
	if (width == h->bmp->w && height == h->bmp->h)
		return 1;
	b = create_bitmap_ex(32, width, height);
	if (!b)
		return fail("out of memory");
	s = enter(h);
	ok = rebuild(h, b);
	leave(s);
	return ok;
}

/* ── content ─────────────────────────────────────────────────────────── */

int algui_host_load_script(ALGUI_HOST *h, const char *text, const char *name) {
	GUI_RES *res;
	SAVED s;
	if (!h || !text)
		return fail("no script");
	res = gui_res_parse(text, name ? name : "script");
	if (!res)
		return fail("%s", gui_res_error());
	s = enter(h);
	close_all(h);
	leave(s);
	if (h->res)
		gui_res_free(h->res);
	free_images(h);
	free_texts(h);
	free(h->dialog_name);
	h->dialog_name = NULL;
	free(h->script_text);
	free(h->script_name);
	h->script_text = strdup(text);
	h->script_name = strdup(name ? name : "script");
	h->res = res;
	gui_res_set_handler(res, on_activate, h);
	return 1;
}

int algui_host_bind_image_rgba(ALGUI_HOST *h, const char *name, const unsigned char *rgba, int width,
                               int height, int pitch) {
	BITMAP *b, **list;
	char **names, *copy;
	if (!h || !h->res || !name || !rgba || width <= 0 || height <= 0)
		return fail("bind_image: load a script first, then pass a name and pixels");
	if (pitch <= 0)
		pitch = width * 4;
	b = create_bitmap_ex(32, width, height);
	list = realloc(h->images, (size_t)(h->n_images + 1) * sizeof(BITMAP *));
	if (list)
		h->images = list;
	names = realloc(h->image_names, (size_t)(h->n_images + 1) * sizeof(char *));
	if (names)
		h->image_names = names;
	copy = strdup(name);
	if (!b || !list || !names || !copy) {
		if (b)
			destroy_bitmap(b);
		free(copy);
		return fail("out of memory");
	}
	h->image_names[h->n_images] = copy;
	for (int y = 0; y < height; y++) {
		const unsigned char *p = rgba + (size_t)y * (size_t)pitch;
		unsigned int *row = (unsigned int *)b->line[y];
		for (int x = 0; x < width; x++, p += 4)
			row[x] = (unsigned int)makeacol32(p[0], p[1], p[2], p[3]);
	}
	h->images[h->n_images++] = b;
	gui_res_bind_data(h->res, name, b);
	return 1;
}

/* Fresh start with another theme: the script is parsed again for it, the
 * images rebound and the dialog reopened; control values, texts set by the
 * host, alerts and queued events are NOT carried over. */
int algui_host_set_theme(ALGUI_HOST *h, const char *theme) {
	GUI_THEME *t = find_theme(theme);
	SAVED s;
	char *dialog;
	int ok = 1;
	if (!h)
		return 0;
	if (!t)
		return theme ? fail("unknown theme '%s'", theme) : fail("no theme given (there is no default theme)");
	s = enter(h);
	close_all(h);
	free_texts(h);
	gui_set_theme(t);
	h->theme = t;
	h->ev_head = h->ev_n = 0;
	if (h->shown) {
		destroy_bitmap(h->shown);
		h->shown = NULL;
	}
	clear_to_color(h->bmp, makecol(0, 0, 0));
	if (h->res) {
		gui_res_free(h->res);
		h->res = gui_res_parse(h->script_text, h->script_name);
		if (!h->res)
			ok = fail("%s", gui_res_error());
		else {
			gui_res_set_handler(h->res, on_activate, h);
			for (int i = 0; i < h->n_images; i++)
				gui_res_bind_data(h->res, h->image_names[i], h->images[i]);
		}
	}
	dialog = h->dialog_name;
	h->dialog_name = NULL;
	if (ok && dialog && h->res) {
		h->dialog_name = dialog;
		ok = open_root(h);
	} else
		free(dialog);
	leave(s);
	return ok;
}

int algui_host_open_dialog(ALGUI_HOST *h, const char *name) {
	SAVED s;
	int ok;
	if (!h || !h->res || !name)
		return fail("open_dialog: load a script first");
	s = enter(h);
	close_all(h);
	free_texts(h);
	free(h->dialog_name);
	h->dialog_name = strdup(name);
	ok = h->dialog_name ? open_root(h) : fail("out of memory");
	if (!ok) {
		free(h->dialog_name);
		h->dialog_name = NULL;
	}
	leave(s);
	return ok;
}

void algui_host_close_dialog(ALGUI_HOST *h) {
	SAVED s;
	if (!h)
		return;
	s = enter(h);
	close_all(h);
	free_texts(h);
	free(h->dialog_name);
	h->dialog_name = NULL;
	clear_to_color(h->bmp, makecol(0, 0, 0));
	leave(s);
}

/* the shortcut of a "&Yes" label */
static int amp_key(const char *s) {
	const char *a = s ? strchr(s, '&') : NULL;
	int c = a ? (unsigned char)a[1] : 0;
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

int algui_host_alert(ALGUI_HOST *h, const char *tag, const char *line1, const char *line2, const char *line3,
                     const char *button1, const char *button2, const char *button3) {
	ALERT_TAG *t;
	SAVED s;
	int r;
	if (!h)
		return 0;
	t = calloc(1, sizeof(ALERT_TAG));
	if (!t)
		return fail("out of memory");
	t->h = h;
	copy_str(t->tag, sizeof(t->tag), tag);
	s = enter(h);
	r = alert_async(GUI_ALERT_NONE, line1, line2, line3, button1 ? button1 : "OK", button2, button3,
	                amp_key(button1), amp_key(button2), amp_key(button3), alert_done, t);
	leave(s);
	if (r < 0) {
		free(t);
		return fail("cannot open the alert");
	}
	return 1;
}

/* ── input ───────────────────────────────────────────────────────────── */

void algui_host_mouse_move(ALGUI_HOST *h, int x, int y) {
	SAVED s;
	if (!h)
		return;
	h->mx = x;
	h->my = y;
	s = enter(h);
	gui_input_motion(x, y, h->mb);
	leave(s);
}

void algui_host_mouse_button(ALGUI_HOST *h, int button, int down) {
	SAVED s;
	int b;
	if (!h)
		return;
	b = down ? (h->mb | button) : (h->mb & ~button);
	if (b == h->mb)
		return;
	h->mb = b;
	s = enter(h);
	gui_input_mouse(h->mx, h->my, b);
	leave(s);
}

void algui_host_wheel(ALGUI_HOST *h, int dz) {
	SAVED s;
	if (!h || !dz)
		return;
	s = enter(h);
	gui_input_wheel(dz);
	leave(s);
}

void algui_host_modifiers(ALGUI_HOST *h, int mods) {
	SAVED s;
	int kb = 0;
	if (!h || mods == h->mods)
		return;
	h->mods = mods;
	if (mods & ALGUI_MOD_SHIFT) kb |= KB_SHIFT_FLAG;
	if (mods & ALGUI_MOD_CTRL) kb |= KB_CTRL_FLAG;
	if (mods & ALGUI_MOD_ALT) kb |= KB_ALT_FLAG;
	if (mods & ALGUI_MOD_META) kb |= KB_COMMAND_FLAG | KB_LWIN_FLAG;
	s = enter(h);
	gui_input_shifts(kb);
	leave(s);
}

void algui_host_key(ALGUI_HOST *h, int key, int unicode) {
	SAVED s;
	if (!h || (key <= 0 && unicode <= 0))
		return;
	if (key <= 0 || key >= KEY_MAX)
		key = 0;
	/* Navigation keys come without a character (engines send unicode 0),
	 * but Allegro's keyboard gives these an ASCII code and the dialogs test
	 * it: ESC (27) cancels, ENTER (13) presses the default button. */
	if (unicode <= 0) {
		switch (key) {
		case KEY_ESC: unicode = 27; break;
		case KEY_ENTER:
		case KEY_ENTER_PAD: unicode = 13; break;
		case KEY_BACKSPACE: unicode = 8; break;
		case KEY_TAB: unicode = 9; break;
		default: break;
		}
	}
	s = enter(h);
	gui_input_key(key, unicode);
	leave(s);
}

void algui_host_text(ALGUI_HOST *h, const char *utf8) {
	SAVED s;
	if (!h || !utf8 || !*utf8)
		return;
	s = enter(h);
	gui_input_text(utf8);
	leave(s);
}

void algui_host_reset_input(ALGUI_HOST *h) {
	SAVED s;
	if (!h)
		return;
	s = enter(h);
	gui_input_reset();
	gui_input_mouse(h->mx, h->my, 0);
	leave(s);
	h->mb = 0;
}

/* ── time ────────────────────────────────────────────────────────────── */

int algui_host_update(ALGUI_HOST *h, int elapsed_ms) {
	SAVED s;
	int ticks = 0, flags = 0;
	if (!h)
		return 0;
	if (elapsed_ms > 0) /* capped first: no overflow for absurd deltas */
		h->acc += MIN(elapsed_ms, MAX_CATCH * TICK_MS);
	if (h->acc > MAX_CATCH * TICK_MS)
		h->acc = MAX_CATCH * TICK_MS; /* a long stall: don't replay it */
	s = enter(h);
	while (ticks < MAX_CATCH + MAX_AHEAD &&
	       (h->acc >= TICK_MS || (gui_input_pending() && h->acc > -MAX_AHEAD * TICK_MS))) {
		if (gui_dialog_depth() == 0) {
			gui_input_reset(); /* nobody to read it */
			h->acc = h->acc % TICK_MS;
			break;
		}
		gui_update();
		h->acc -= TICK_MS;
		ticks++;
		if (h->root_open)
			snap_diff(h);
	}
	if (gui_dialog_depth() > 0)
		flags |= ALGUI_UPDATE_OPEN;
	if (gui_dialog_depth() > (h->root_open ? 1 : 0))
		flags |= ALGUI_UPDATE_MODAL;
	leave(s);
	if (ticks)
		flags |= ALGUI_UPDATE_TICKED;
	if (h->ev_head < h->ev_n)
		flags |= ALGUI_UPDATE_EVENTS;
	return flags;
}

/* ── output ──────────────────────────────────────────────────────────── */

void algui_host_copy_rgba8(ALGUI_HOST *h, unsigned char *dst, int dst_pitch, int x, int y, int w, int h_) {
	BITMAP *b;
	if (!h || !dst)
		return;
	b = h->bmp;
	if (dst_pitch <= 0)
		dst_pitch = w * 4;
	for (int j = 0; j < h_; j++) {
		int sy = y + j;
		unsigned char *out = dst + (size_t)j * (size_t)dst_pitch;
		if (sy < 0 || sy >= b->h)
			continue;
		const unsigned int *row = (const unsigned int *)b->line[sy];
		for (int i = 0; i < w; i++) {
			int sx = x + i;
			if (sx < 0 || sx >= b->w)
				continue;
			unsigned int c = row[sx];
			out[i * 4 + 0] = (unsigned char)getr32(c);
			out[i * 4 + 1] = (unsigned char)getg32(c);
			out[i * 4 + 2] = (unsigned char)getb32(c);
			out[i * 4 + 3] = 255;
		}
	}
}

int algui_host_dirty(ALGUI_HOST *h, int *x, int *y, int *w, int *h_) {
	BITMAP *b;
	int x0, y0, x1, y1;
	size_t row_bytes;
	int dummy;
	if (!h)
		return 0;
	if (!x) x = &dummy;
	if (!y) y = &dummy;
	if (!w) w = &dummy;
	if (!h_) h_ = &dummy;
	b = h->bmp;
	row_bytes = (size_t)b->w * 4;
	if (!h->shown) {
		h->shown = create_bitmap_ex(32, b->w, b->h);
		if (!h->shown)
			return 0;
		blit(b, h->shown, 0, 0, 0, 0, b->w, b->h);
		*x = *y = 0;
		*w = b->w;
		*h_ = b->h;
		return 1;
	}
	x0 = b->w;
	y0 = b->h;
	x1 = y1 = -1;
	for (int j = 0; j < b->h; j++) {
		const unsigned int *a = (const unsigned int *)b->line[j], *o = (const unsigned int *)h->shown->line[j];
		int l, r;
		if (memcmp(a, o, row_bytes) == 0)
			continue;
		for (l = 0; a[l] == o[l]; l++)
			;
		for (r = b->w - 1; a[r] == o[r]; r--)
			;
		if (l < x0) x0 = l;
		if (r > x1) x1 = r;
		if (j < y0) y0 = j;
		y1 = j;
		memcpy(h->shown->line[j], a, row_bytes);
	}
	if (y1 < 0) {
		*x = *y = *w = *h_ = 0;
		return 0;
	}
	*x = x0;
	*y = y0;
	*w = x1 - x0 + 1;
	*h_ = y1 - y0 + 1;
	return 1;
}

/* the top dialog's object under (x, y), or NULL */
static DIALOG *object_at(DIALOG_PLAYER *p, int x, int y) {
	DIALOG *hit = NULL;
	if (!p)
		return NULL;
	for (DIALOG *d = p->dialog; d->proc; d++)
		if (!(d->flags & D_HIDDEN) && x >= d->x && y >= d->y && x < d->x + d->w && y < d->y + d->h)
			hit = d; /* the last one is on top */
	return hit;
}

int algui_host_cursor(ALGUI_HOST *h) {
	SAVED s;
	DIALOG *d;
	int c = ALGUI_CURSOR_ARROW;
	if (!h)
		return c;
	s = enter(h);
	d = object_at(gui_top_player(), h->mx, h->my);
	if (d && d->proc == d_edit_proc && !(d->flags & D_DISABLED))
		c = ALGUI_CURSOR_IBEAM;
	leave(s);
	return c;
}

int algui_host_wants_text_input(ALGUI_HOST *h) {
	SAVED s;
	DIALOG_PLAYER *p;
	int r = 0;
	if (!h)
		return 0;
	s = enter(h);
	p = gui_top_player();
	if (p && p->focus_obj >= 0 && p->dialog[p->focus_obj].proc == d_edit_proc)
		r = 1;
	leave(s);
	return r;
}

/* ── controls by id ──────────────────────────────────────────────────── */

static int find_obj(ALGUI_HOST *h, const char *id) {
	return h && h->root && id ? gui_res_find(h->root, id) : -1;
}

int algui_host_has(ALGUI_HOST *h, const char *id) { return find_obj(h, id) >= 0; }

int algui_host_rect(ALGUI_HOST *h, const char *id, int *x, int *y, int *w, int *h_) {
	int i = find_obj(h, id), dummy;
	if (i < 0)
		return 0;
	if (!x) x = &dummy;
	if (!y) y = &dummy;
	if (!w) w = &dummy;
	if (!h_) h_ = &dummy;
	*x = h->root[i].x;
	*y = h->root[i].y;
	*w = h->root[i].w;
	*h_ = h->root[i].h;
	return 1;
}

int algui_host_get_value(ALGUI_HOST *h, const char *id) {
	int i = find_obj(h, id);
	return i >= 0 ? obj_value(h->root, i) : 0;
}

static void touched(ALGUI_HOST *h, int i) {
	h->root[i].flags |= D_DIRTY;
	snap_refresh_index(h, i);
}

/* labels draw their text transparently over what is behind them: a new
 * text (or a hidden object) needs the whole dialog repainted. Under an
 * alert this happens on the root's first tick after the alert closed (and
 * restored the old pixels). */
static void repaint_root(ALGUI_HOST *h) {
	if (h->root_open && h->root_player)
		h->root_player->res |= D_REDRAW;
}

int algui_host_set_value(ALGUI_HOST *h, const char *id, int value) {
	int i = find_obj(h, id);
	DIALOG *d;
	if (i < 0)
		return 0;
	d = &h->root[i];
	switch (gui_res_value_kind(h->root, i)) {
		case GUI_RES_VALUE_FLAG:
			d->flags &= ~(D_SELECTED | D_MIXED);
			if (value == 2)
				d->flags |= D_SELECTED | D_MIXED;
			else if (value)
				d->flags |= D_SELECTED;
			break;
		case GUI_RES_VALUE_POS:
			if (value < 0 && d->proc != d_progress_proc)
				value = 0;
			if (d->proc == d_scrollbar_proc) {
				int page = (int)(intptr_t)d->dp2;
				if (value > d->d1 - page)
					value = d->d1 - page > 0 ? d->d1 - page : 0;
			} else if (value > d->d1)
				value = d->d1;
			d->d2 = value;
			break;
		case GUI_RES_VALUE_SEL:
			d->d1 = value < 0 ? 0 : value;
			break;
		case GUI_RES_VALUE_EDIT: {
			char buf[32];
			snprintf(buf, sizeof(buf), "%d", value);
			return algui_host_set_text(h, id, buf);
		}
		default:
			return 0;
	}
	touched(h, i);
	return 1;
}

const char *algui_host_get_text(ALGUI_HOST *h, const char *id) {
	int i = find_obj(h, id);
	if (i < 0)
		return NULL;
	switch (gui_res_text_kind(h->root, i)) {
		case GUI_RES_TEXT_EDIT: case GUI_RES_TEXT_DP: return h->root[i].dp;
		case GUI_RES_TEXT_DP2: return h->root[i].dp2;
		default: return NULL;
	}
}

int algui_host_set_text(ALGUI_HOST *h, const char *id, const char *text) {
	int i = find_obj(h, id), kind;
	DIALOG *d;
	char *copy;
	if (i < 0)
		return 0;
	d = &h->root[i];
	kind = gui_res_text_kind(h->root, i);
	if (!text)
		text = "";
	if (kind == GUI_RES_TEXT_EDIT) {
		size_t size = (size_t)(d->d1 + 1) * 4;
		/* whole characters only, at most d1 of them */
		size_t n = 0;
		int chars = 0;
		while (text[n] && chars < d->d1) {
			size_t w = 1;
			while ((text[n + w] & 0xC0) == 0x80)
				w++;
			if (n + w >= size)
				break;
			n += w;
			chars++;
		}
		memmove(d->dp, text, n); /* text may be what get_text returned */
		((char *)d->dp)[n] = 0;
		d->d2 = chars; /* cursor at the end */
		touched(h, i);
		return 1;
	}
	if (kind == GUI_RES_TEXT_NONE)
		return 0;
	copy = strdup(text);
	if (!copy)
		return fail("out of memory");
	for (int k = 0; k < h->n_texts; k++)
		if (strcmp(h->texts[k].id, id) == 0) {
			free(h->texts[k].text);
			h->texts[k].text = copy;
			goto set;
		}
	{
		OWNED_TEXT *t = realloc(h->texts, (size_t)(h->n_texts + 1) * sizeof(OWNED_TEXT));
		char *idc = strdup(id);
		if (!t || !idc) {
			if (t)
				h->texts = t;
			free(idc);
			free(copy);
			return fail("out of memory");
		}
		h->texts = t;
		h->texts[h->n_texts].id = idc;
		h->texts[h->n_texts].text = copy;
		h->n_texts++;
	}
set:
	if (kind == GUI_RES_TEXT_DP2)
		d->dp2 = copy;
	else
		d->dp = copy;
	touched(h, i);
	repaint_root(h);
	return 1;
}

static int set_flag(ALGUI_HOST *h, const char *id, int flag, int on) {
	int i = find_obj(h, id);
	if (i < 0)
		return 0;
	if (on)
		h->root[i].flags |= flag;
	else
		h->root[i].flags &= ~flag;
	touched(h, i);
	if (flag == D_HIDDEN)
		repaint_root(h); /* what was under it shows again */
	return 1;
}

int algui_host_set_enabled(ALGUI_HOST *h, const char *id, int enabled) {
	return set_flag(h, id, D_DISABLED, !enabled);
}

int algui_host_set_visible(ALGUI_HOST *h, const char *id, int visible) {
	return set_flag(h, id, D_HIDDEN, !visible);
}

int algui_host_set_checked(ALGUI_HOST *h, const char *id, int checked) {
	int i = find_obj(h, id);
	if (i < 0)
		return 0;
	if (gui_res_value_kind(h->root, i) == GUI_RES_VALUE_FLAG)
		return algui_host_set_value(h, id, checked ? 1 : 0);
	return set_flag(h, id, D_SELECTED, checked);
}
