/*
 * al_gui_res.c - resource scripts for al_gui (see al_gui_res.h for the
 * language). The script is parsed once into definitions; gui_res_dialog()
 * and gui_res_menu() build fresh DIALOG / MENU arrays from them, sizing
 * AUTO / FILL / DLU geometry with the current theme's metrics.
 */

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_res.h"
#include "al_gui_theme.h"

/* ══ Errors and small helpers ════════════════════════════════════════════ */

static char res_err[256];

const char *gui_res_error(void) { return res_err; }

static void set_error(const char *src, int line, const char *fmt, ...) {
	va_list ap;
	int n = snprintf(res_err, sizeof(res_err), "%s:%d: ", src ? src : "<resource>", line);
	va_start(ap, fmt);
	if (n >= 0 && n < (int)sizeof(res_err))
		vsnprintf(res_err + n, sizeof(res_err) - (size_t)n, fmt, ap);
	va_end(ap);
}

static char *xstrdup(const char *s) {
	size_t n = strlen(s) + 1;
	char *d = malloc(n);
	if (d)
		memcpy(d, s, n);
	return d;
}

static int word_is(const char *a, const char *b) {
	for (; *a && *b; a++, b++)
		if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
			return 0;
	return *a == *b;
}

/* ══ Tokenizer ═══════════════════════════════════════════════════════════ */

enum { T_EOF, T_WORD, T_NUM, T_STR, T_CHAR, T_PUNCT };

typedef struct {
	int type, line;
	int num;
	char *text; /* word / string (owned by the token list) */
} TOKEN;

typedef struct {
	TOKEN *tok;
	int n, cap, pos;
	const char *src;
	int failed;
} LEXER;

static int push_token(LEXER *lx, int type, int line, int num, const char *s, size_t len) {
	if (lx->n == lx->cap) {
		int cap = lx->cap ? lx->cap * 2 : 256;
		TOKEN *t = realloc(lx->tok, (size_t)cap * sizeof(TOKEN));
		if (!t)
			return 0;
		lx->tok = t;
		lx->cap = cap;
	}
	TOKEN *t = &lx->tok[lx->n++];
	t->type = type;
	t->line = line;
	t->num = num;
	t->text = NULL;
	if (s) {
		t->text = malloc(len + 1);
		if (!t->text)
			return 0;
		memcpy(t->text, s, len);
		t->text[len] = 0;
	}
	return 1;
}

static int lex(LEXER *lx, const char *p) {
	int line = 1;
	char buf[1024];
	while (*p) {
		if (*p == '\n') {
			line++;
			p++;
		} else if (isspace((unsigned char)*p)) {
			p++;
		} else if (p[0] == '/' && p[1] == '/') {
			while (*p && *p != '\n')
				p++;
		} else if (p[0] == '/' && p[1] == '*') {
			for (p += 2; *p && !(p[0] == '*' && p[1] == '/'); p++)
				if (*p == '\n')
					line++;
			if (*p)
				p += 2;
		} else if (isalpha((unsigned char)*p) || *p == '_') {
			const char *s = p;
			while (isalnum((unsigned char)*p) || *p == '_')
				p++;
			if (p - s > 63) { /* ids travel in fixed 64-byte event fields */
				set_error(lx->src, line, "name longer than 63 characters");
				return 0;
			}
			if (!push_token(lx, T_WORD, line, 0, s, (size_t)(p - s)))
				return 0;
		} else if (isdigit((unsigned char)*p) || (*p == '-' && isdigit((unsigned char)p[1]))) {
			char *end;
			/* decimal, or hex with 0x ("010" is ten, not octal eight) */
			int neg = *p == '-';
			const char *q = p + neg;
			long v = (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) ? strtol(q, &end, 16) : strtol(q, &end, 10);
			if (neg)
				v = -v;
			if (v < -INT_MAX || v > INT_MAX) {
				set_error(lx->src, line, "number out of range");
				return 0;
			}
			p = end;
			if (!push_token(lx, T_NUM, line, (int)v, NULL, 0))
				return 0;
		} else if (*p == '"' || *p == '\'') {
			char q = *p++;
			size_t n = 0;
			while (*p && *p != q && *p != '\n') {
				char c = *p++;
				if (c == '\\' && *p) {
					c = *p++;
					c = (c == 'n') ? '\n' : (c == 't') ? '\t' : (c == '0') ? 0 : c;
				}
				if (n >= sizeof(buf) - 1) {
					set_error(lx->src, line, "string longer than %d bytes", (int)sizeof(buf) - 1);
					return 0;
				}
				buf[n++] = c;
			}
			if (*p != q) {
				set_error(lx->src, line, "unterminated %s", q == '"' ? "string" : "character");
				return 0;
			}
			p++;
			if (q == '\'') {
				if (n != 1) {
					set_error(lx->src, line, "a character literal holds one character");
					return 0;
				}
				if (!push_token(lx, T_CHAR, line, (unsigned char)buf[0], NULL, 0))
					return 0;
			} else if (!push_token(lx, T_STR, line, 0, buf, n))
				return 0;
		} else if (strchr(",|{}", *p)) {
			if (!push_token(lx, T_PUNCT, line, *p, NULL, 0))
				return 0;
			p++;
		} else {
			set_error(lx->src, line, "unexpected character '%c'", *p);
			return 0;
		}
	}
	return push_token(lx, T_EOF, line, 0, NULL, 0);
}

static TOKEN *peek(LEXER *lx) { return &lx->tok[lx->pos]; }
static TOKEN *next(LEXER *lx) {
	TOKEN *t = &lx->tok[lx->pos];
	if (t->type != T_EOF)
		lx->pos++;
	return t;
}
static int is_word(TOKEN *t, const char *w) { return t->type == T_WORD && word_is(t->text, w); }
static int is_punct(TOKEN *t, int c) { return t->type == T_PUNCT && t->num == c; }
static int accept_word(LEXER *lx, const char *w) {
	if (is_word(peek(lx), w)) {
		next(lx);
		return 1;
	}
	return 0;
}
static int accept_punct(LEXER *lx, int c) {
	if (is_punct(peek(lx), c)) {
		next(lx);
		return 1;
	}
	return 0;
}

static int fail(LEXER *lx, const char *fmt, const char *arg) {
	if (!lx->failed) {
		char msg[200];
		snprintf(msg, sizeof(msg), fmt, arg ? arg : "");
		set_error(lx->src, peek(lx)->line, "%s", msg);
	}
	lx->failed = 1;
	return 0;
}

static const char *describe(TOKEN *t) {
	switch (t->type) {
		case T_EOF: return "end of file";
		case T_WORD: return t->text;
		case T_STR: return "a string";
		case T_NUM: return "a number";
		case T_CHAR: return "a character";
		default: return t->num == ',' ? "','" : t->num == '|' ? "'|'" : t->num == '{' ? "'{'" : "'}'";
	}
}

static char *expect_name(LEXER *lx, const char *what) {
	TOKEN *t = peek(lx);
	if (t->type != T_WORD) {
		fail(lx, what, NULL);
		return NULL;
	}
	next(lx);
	return t->text;
}

static int expect_string(LEXER *lx, char **out) {
	TOKEN *t = peek(lx);
	if (t->type != T_STR)
		return fail(lx, "expected a string, found %s", describe(t));
	next(lx);
	*out = t->text;
	return 1;
}

static int expect_number(LEXER *lx, int *out) {
	TOKEN *t = peek(lx);
	if (t->type != T_NUM && t->type != T_CHAR)
		return fail(lx, "expected a number, found %s", describe(t));
	next(lx);
	*out = t->num;
	return 1;
}

/* ══ Definitions ═════════════════════════════════════════════════════════ */

#define DIM_AUTO INT_MIN
#define DIM_FILL (INT_MIN + 1)
#define POS_CENTER (INT_MIN + 2)

typedef struct {
	char *text;
	int depth, flags;
	char *icon;
} ITEM_DEF;

enum {
	K_PUSHBUTTON, K_DEFPUSHBUTTON, K_TOGGLE, K_BEVELBUTTON, K_ICONBUTTON, K_CHECKBOX, K_RADIOBUTTON, K_SWITCH,
	K_LTEXT, K_CTEXT, K_RTEXT, K_LABEL, K_EDITTEXT, K_TEXTBOX, K_LISTBOX, K_TEXTLIST, K_TREE, K_ICONLIST,
	K_POPUP, K_STEPPER, K_SLIDER, K_SCROLLBAR, K_PROGRESS, K_TABS, K_GROUPBOX, K_SEPARATOR, K_PANEL, K_BOX,
	K_SHADOWBOX, K_STATUSBAR, K_TOOLTIP, K_IMAGE, K_DESKTOPICON, K_DESKTOP, K_MENUBAR, K_CONTROL, K_COUNT
};

static const char *const kind_names[K_COUNT] = {
	"PUSHBUTTON", "DEFPUSHBUTTON", "TOGGLE", "BEVELBUTTON", "ICONBUTTON", "CHECKBOX", "RADIOBUTTON", "SWITCH",
	"LTEXT", "CTEXT", "RTEXT", "LABEL", "EDITTEXT", "TEXTBOX", "LISTBOX", "TEXTLIST", "TREE", "ICONLIST",
	"POPUP", "STEPPER", "SLIDER", "SCROLLBAR", "PROGRESS", "TABS", "GROUPBOX", "SEPARATOR", "PANEL", "BOX",
	"SHADOWBOX", "STATUSBAR", "TOOLTIP", "PICTURE", "DESKTOPICON", "DESKTOP", "MENUBAR", "CONTROL",
};

/* controls whose first argument is the text */
static int kind_has_text(int k) {
	switch (k) {
		case K_EDITTEXT: case K_LISTBOX: case K_TEXTLIST: case K_TREE: case K_ICONLIST: case K_POPUP:
		case K_STEPPER: case K_SLIDER: case K_SCROLLBAR: case K_TABS: case K_SEPARATOR: case K_PANEL:
		case K_BOX: case K_SHADOWBOX: case K_IMAGE: case K_DESKTOP: case K_MENUBAR:
			return 0;
		default:
			return 1;
	}
}

typedef struct {
	int kind, line;
	char *text, *id, *proc;
	int x, y, w, h;
	int flags, key;
	int has_max, max, has_value, value, limit, group, rows, page, role, align, style;
	int has_d1, d1, has_d2, d2;
	int vertical, square, multi, focus;
	char *placeholder, *image, *menu, *on;
	ITEM_DEF *items;
	int n_items;
} CONTROL_DEF;

typedef struct {
	char *name;
	int line;
	int x, y, w, h;
	char *caption, *info, *on;
	int style, inactive, frame, dlu; /* frame: 0 none, 1 window, 2 dialog frame, -1 = default */
	CONTROL_DEF *ctl;
	int n_ctl;
} DIALOG_DEF;

typedef struct MENU_DEF {
	char *text, *id, *icon;
	int flags, separator;
	struct MENU_DEF *child; /* POPUP: its items */
	int n_child;
} MENU_DEF;

typedef struct {
	char *name;
	MENU_DEF *items;
	int n;
} MENUS_DEF;

typedef struct {
	char *name;
	GUI_RES_FUNC fn;
	void *data;
} BINDING;

/* A dialog built from a definition: everything it allocated. */
typedef struct INSTANCE {
	GUI_RES *res;
	DIALOG *dialog;
	int n;
	char **ids;    /* per object (borrowed from the definitions) */
	int *kinds;    /* per object: K_* + 1, 0 = frame / end marker */
	void **owned;  /* malloc'd blocks to free */
	int n_owned, cap_owned;
	int *slots;    /* trampoline slots in use */
	int n_slots;
	struct INSTANCE *next;
} INSTANCE;

/* A built menu: the MENU arrays and the id of every item. */
typedef struct BUILT_MENU {
	MENU *menu;
	void **owned;
	int n_owned, cap_owned;
	const MENU **items;
	const char **ids;
	int n_items, cap_items;
	struct INSTANCE *owner; /* the dialog of a MENUBAR: freed with it */
	struct BUILT_MENU *next;
} BUILT_MENU;

struct GUI_RES {
	LEXER lx; /* the tokens own every string of the definitions */
	DIALOG_DEF *dialogs;
	int n_dialogs;
	MENUS_DEF *menus;
	int n_menus;
	BINDING *bind;
	int n_bind;
	BUILT_MENU *built_menus;
	GUI_RES_HANDLER handler;
	void *handler_user;
	GUI_RES *next;
};

static INSTANCE *all_instances = NULL; /* every built dialog */
static GUI_RES *all_res = NULL;         /* every parsed resource */

/* ══ Parser ══════════════════════════════════════════════════════════════ */

static int grow(void **arr, int n, size_t size) {
	/* grows by doubling at powers of two (n is the count before adding) */
	if (n == 0 || (n & (n - 1)) == 0) {
		void *p = realloc(*arr, (size_t)(n ? 2 * n : 4) * size);
		if (!p)
			return 0;
		*arr = p;
	}
	return 1;
}

#define GEOM_MAX 16384

static int parse_dim(LEXER *lx, int *out, int allow_center) {
	TOKEN *t = peek(lx);
	if (accept_word(lx, "AUTO"))
		*out = DIM_AUTO;
	else if (accept_word(lx, "FILL"))
		*out = DIM_FILL;
	else if (allow_center && (accept_word(lx, "CENTER") || accept_word(lx, "CENTRE")))
		*out = POS_CENTER;
	else if (t->type == T_NUM) {
		/* geometry stays far from int overflow (and from the sentinels) */
		if (t->num < -GEOM_MAX || t->num > GEOM_MAX)
			return fail(lx, "%s out of range (-16384..16384)", "coordinate");
		next(lx);
		*out = t->num;
	} else
		return fail(lx, "expected a number, AUTO or FILL, found %s", describe(t));
	return 1;
}

static int parse_win_style(LEXER *lx, int *style, int *inactive) {
	static const struct { const char *w; int f; } styles[] = {
		{"CLOSE", GUI_WIN_CLOSE}, {"ZOOM", GUI_WIN_ZOOM}, {"COLLAPSE", GUI_WIN_COLLAPSE},
		{"MINIMIZE", GUI_WIN_MINIMIZE}, {"MAXIMIZE", GUI_WIN_MAXIMIZE}, {"HELP", GUI_WIN_HELP},
		{"GROW", GUI_WIN_GROW}, {"SCROLLS", GUI_WIN_SCROLLS}};
	do {
		TOKEN *t = peek(lx);
		int found = 0;
		if (accept_word(lx, "INACTIVE")) {
			*inactive = 1;
			continue;
		}
		for (size_t i = 0; i < sizeof(styles) / sizeof(styles[0]); i++)
			if (is_word(t, styles[i].w)) {
				next(lx);
				*style |= styles[i].f;
				found = 1;
				break;
			}
		if (!found)
			return fail(lx, "unknown window style %s", describe(t));
	} while (accept_punct(lx, '|'));
	return 1;
}

static int parse_items(LEXER *lx, CONTROL_DEF *c) {
	if (!accept_punct(lx, '{'))
		return fail(lx, "expected '{' after ITEMS, found %s", describe(peek(lx)));
	while (!accept_punct(lx, '}')) {
		ITEM_DEF it = {NULL, 0, 0, NULL};
		if (!expect_string(lx, &it.text))
			return 0;
		for (;;) {
			TOKEN *t = peek(lx);
			if (t->type == T_NUM) {
				next(lx);
				it.depth = t->num;
			} else if (accept_word(lx, "PARENT"))
				it.flags |= GUI_ITEM_PARENT;
			else if (accept_word(lx, "EXPANDED"))
				it.flags |= GUI_ITEM_EXPANDED | GUI_ITEM_PARENT;
			else if (accept_word(lx, "DISABLED"))
				it.flags |= GUI_ITEM_DISABLED;
			else if (accept_word(lx, "ICON")) {
				if (!(it.icon = expect_name(lx, "expected an image name after ICON")))
					return 0;
			} else
				break;
		}
		if (!grow((void **)&c->items, c->n_items, sizeof(ITEM_DEF)))
			return fail(lx, "out of memory", NULL);
		c->items[c->n_items++] = it;
		if (!accept_punct(lx, ',') && !is_punct(peek(lx), '}'))
			return fail(lx, "expected ',' or '}' in ITEMS, found %s", describe(peek(lx)));
	}
	return 1;
}

static int parse_attribute(LEXER *lx, CONTROL_DEF *c) {
	static const struct { const char *w; int f; } flags[] = {
		{"EXIT", D_EXIT}, {"DEFAULT", D_DEFAULT}, {"DISABLED", D_DISABLED}, {"HIDDEN", D_HIDDEN},
		{"CHECKED", D_SELECTED}, {"SELECTED", D_SELECTED}, {"MIXED", D_MIXED}, {"PASSWORD", D_PASSWORD},
		{"INACTIVE", D_INACTIVE}};
	static const char *const roles[] = {"CONTROL", "MENU", "TITLE", "SMALL", "MONO"};
	static const char *const panel_styles[] = {"RAISED", "INSET", "INVERTED", "FLAT"};
	static const char *const desk_styles[] = {"THEME", "SOLID", "PATTERN", "TILE", "PICTURE"};
	TOKEN *t = peek(lx);
	if (t->type != T_WORD)
		return fail(lx, "expected an attribute, found %s", describe(t));
	for (size_t i = 0; i < sizeof(flags) / sizeof(flags[0]); i++)
		if (is_word(t, flags[i].w)) {
			next(lx);
			c->flags |= flags[i].f;
			return 1;
		}
	next(lx);
	if (word_is(t->text, "FOCUS")) c->focus = 1;
	else if (word_is(t->text, "VERTICAL")) c->vertical = 1;
	else if (word_is(t->text, "SQUARE")) c->square = 1;
	else if (word_is(t->text, "MULTI")) c->multi = 1;
	else if (word_is(t->text, "KEY")) return expect_number(lx, &c->key);
	else if (word_is(t->text, "MAX")) return (c->has_max = 1, expect_number(lx, &c->max));
	else if (word_is(t->text, "VALUE")) return (c->has_value = 1, expect_number(lx, &c->value));
	else if (word_is(t->text, "LIMIT")) return expect_number(lx, &c->limit);
	else if (word_is(t->text, "GROUP")) return expect_number(lx, &c->group);
	else if (word_is(t->text, "ROWS")) return expect_number(lx, &c->rows);
	else if (word_is(t->text, "PAGE")) return expect_number(lx, &c->page);
	else if (word_is(t->text, "D1")) return (c->has_d1 = 1, expect_number(lx, &c->d1));
	else if (word_is(t->text, "D2")) return (c->has_d2 = 1, expect_number(lx, &c->d2));
	else if (word_is(t->text, "PLACEHOLDER")) return expect_string(lx, &c->placeholder);
	else if (word_is(t->text, "IMAGE")) return (c->image = expect_name(lx, "expected an image name")) != NULL;
	else if (word_is(t->text, "MENU")) return (c->menu = expect_name(lx, "expected a menu name")) != NULL;
	else if (word_is(t->text, "ON")) return (c->on = expect_name(lx, "expected a callback name after ON")) != NULL;
	else if (word_is(t->text, "ITEMS")) return parse_items(lx, c);
	else if (word_is(t->text, "ROLE")) {
		for (int i = 0; i < 5; i++)
			if (accept_word(lx, roles[i]))
				return (c->role = i, 1);
		return fail(lx, "unknown ROLE %s", describe(peek(lx)));
	} else if (word_is(t->text, "ALIGN")) {
		if (accept_word(lx, "LEFT")) c->align = 0;
		else if (accept_word(lx, "CENTER") || accept_word(lx, "CENTRE")) c->align = 1;
		else if (accept_word(lx, "RIGHT")) c->align = 2;
		else return fail(lx, "unknown ALIGN %s", describe(peek(lx)));
	} else if (word_is(t->text, "STYLE")) {
		const char *const *names = (c->kind == K_DESKTOP) ? desk_styles : panel_styles;
		int n = (c->kind == K_DESKTOP) ? 5 : 4;
		for (int i = 0; i < n; i++)
			if (accept_word(lx, names[i]))
				return (c->style = i, 1);
		return fail(lx, "unknown STYLE %s", describe(peek(lx)));
	} else {
		lx->pos--;
		return fail(lx, "unknown attribute %s", t->text);
	}
	return 1;
}

static int find_kind(TOKEN *t) {
	if (t->type != T_WORD)
		return -1;
	for (int k = 0; k < K_COUNT; k++)
		if (word_is(t->text, kind_names[k]))
			return k;
	return -1;
}

static int parse_control(LEXER *lx, int kind, CONTROL_DEF *c) {
	memset(c, 0, sizeof(*c));
	c->kind = kind;
	c->line = peek(lx)->line;
	c->x = c->y = 0;
	c->w = c->h = DIM_AUTO;
	c->rows = 0;
	if (kind == K_STATUSBAR)
		c->y = INT_MAX; /* default: at the bottom */
	if (kind_has_text(kind) && peek(lx)->type == T_STR) {
		expect_string(lx, &c->text);
		if (!accept_punct(lx, ','))
			return fail(lx, "expected ',' after the text", NULL);
	} else if (kind == K_EDITTEXT || kind == K_TEXTBOX)
		c->text = NULL;
	/* id */
	TOKEN *t = peek(lx);
	if (t->type == T_WORD && find_kind(t) < 0) {
		next(lx);
		c->id = t->text;
	} else if (t->type == T_NUM) {
		next(lx);
	} else
		return fail(lx, "expected a control id (a name or -1), found %s", describe(t));
	if (kind == K_CONTROL) {
		if (!accept_punct(lx, ','))
			return fail(lx, "expected ',' and a proc name after the CONTROL id", NULL);
		t = peek(lx);
		if (t->type == T_STR || t->type == T_WORD) {
			next(lx);
			c->proc = t->text;
		} else
			return fail(lx, "expected a proc name, found %s", describe(t));
	}
	/* geometry: x, y [, w [, h]] */
	int *dims[4] = {&c->x, &c->y, &c->w, &c->h};
	for (int i = 0; i < 4; i++) {
		if (!is_punct(peek(lx), ','))
			break;
		TOKEN *after = &lx->tok[lx->pos + 1];
		if (!(after->type == T_NUM || is_word(after, "AUTO") || is_word(after, "FILL")))
			break;
		next(lx);
		if (!parse_dim(lx, dims[i], 0))
			return 0;
		if (i < 2 && (*dims[i] == DIM_AUTO || *dims[i] == DIM_FILL))
			return fail(lx, "%s: AUTO / FILL are sizes, not positions", i ? "y" : "x");
	}
	/* EDITTEXT / TEXTBOX: an optional initial text after the geometry */
	if ((kind == K_EDITTEXT || kind == K_TEXTBOX) && is_punct(peek(lx), ',') &&
	    lx->tok[lx->pos + 1].type == T_STR) {
		next(lx);
		expect_string(lx, &c->text);
	}
	/* attributes until the next statement */
	for (;;) {
		accept_punct(lx, ',');
		t = peek(lx);
		if (t->type == T_EOF || is_word(t, "END") || find_kind(t) >= 0)
			break;
		if (!parse_attribute(lx, c))
			return 0;
	}
	return 1;
}

static int parse_dialog(GUI_RES *res, LEXER *lx) {
	DIALOG_DEF d;
	memset(&d, 0, sizeof(d));
	d.line = peek(lx)->line;
	d.frame = -1;
	if (!(d.name = expect_name(lx, "expected a dialog name")))
		return 0;
	int *dims[4] = {&d.x, &d.y, &d.w, &d.h};
	for (int i = 0; i < 4; i++) {
		if (i > 0 && !accept_punct(lx, ','))
			return fail(lx, "expected ',' in the dialog geometry", NULL);
		if (!parse_dim(lx, dims[i], i < 2))
			return 0;
		if (i < 2 && (*dims[i] == DIM_AUTO || *dims[i] == DIM_FILL))
			return fail(lx, "%s: AUTO / FILL are sizes, not positions", i ? "y" : "x");
	}
	for (;;) {
		if (accept_word(lx, "BEGIN"))
			break;
		if (accept_word(lx, "CAPTION")) {
			if (!expect_string(lx, &d.caption))
				return 0;
		} else if (accept_word(lx, "INFO")) {
			if (!expect_string(lx, &d.info))
				return 0;
		} else if (accept_word(lx, "STYLE")) {
			if (!parse_win_style(lx, &d.style, &d.inactive))
				return 0;
		} else if (accept_word(lx, "ON")) {
			if (!(d.on = expect_name(lx, "expected a callback name after ON")))
				return 0;
		} else if (accept_word(lx, "UNITS")) {
			if (accept_word(lx, "DLU")) d.dlu = 1;
			else if (accept_word(lx, "PIXELS")) d.dlu = 0;
			else return fail(lx, "UNITS is PIXELS or DLU, not %s", describe(peek(lx)));
		} else if (accept_word(lx, "FRAME")) {
			if (accept_word(lx, "WINDOW")) d.frame = 1;
			else if (accept_word(lx, "DIALOG")) d.frame = 2;
			else if (accept_word(lx, "NONE")) d.frame = 0;
			else return fail(lx, "FRAME is WINDOW, DIALOG or NONE, not %s", describe(peek(lx)));
		} else
			return fail(lx, "expected a dialog option or BEGIN, found %s", describe(peek(lx)));
	}
	while (!accept_word(lx, "END")) {
		int k = find_kind(peek(lx));
		if (k < 0)
			return fail(lx, "expected a control or END, found %s", describe(peek(lx)));
		next(lx);
		if (!grow((void **)&d.ctl, d.n_ctl, sizeof(CONTROL_DEF)))
			return fail(lx, "out of memory", NULL);
		if (!parse_control(lx, k, &d.ctl[d.n_ctl])) {
			d.n_ctl++;
			goto bad;
		}
		d.n_ctl++;
	}
	if (d.frame < 0)
		d.frame = (d.caption || d.style) ? 1 : 0;
	if (!grow((void **)&res->dialogs, res->n_dialogs, sizeof(DIALOG_DEF)))
		goto bad;
	res->dialogs[res->n_dialogs++] = d;
	return 1;
bad:
	for (int i = 0; i < d.n_ctl; i++)
		free(d.ctl[i].items);
	free(d.ctl);
	return 0;
}

static void free_menu_defs(MENU_DEF *m, int n) {
	for (int i = 0; i < n; i++)
		free_menu_defs(m[i].child, m[i].n_child);
	free(m);
}

static int parse_menu_flags(LEXER *lx, MENU_DEF *m) {
	while (accept_punct(lx, ',') || is_word(peek(lx), "CHECKED") || is_word(peek(lx), "DISABLED") ||
	       is_word(peek(lx), "ICON")) {
		do {
			if (accept_word(lx, "CHECKED")) m->flags |= D_SELECTED;
			else if (accept_word(lx, "DISABLED")) m->flags |= D_DISABLED;
			else if (accept_word(lx, "ICON")) {
				if (!(m->icon = expect_name(lx, "expected an image name after ICON")))
					return 0;
			} else
				return fail(lx, "expected CHECKED, DISABLED or ICON, found %s", describe(peek(lx)));
		} while (accept_punct(lx, '|'));
	}
	return 1;
}

#define MENU_DEPTH_MAX 16

static int parse_menu_body(LEXER *lx, MENU_DEF **out, int *n, int depth) {
	if (depth > MENU_DEPTH_MAX)
		return fail(lx, "%s nested too deeply", "POPUP");
	if (!accept_word(lx, "BEGIN"))
		return fail(lx, "expected BEGIN, found %s", describe(peek(lx)));
	while (!accept_word(lx, "END")) {
		MENU_DEF m;
		memset(&m, 0, sizeof(m));
		if (accept_word(lx, "POPUP")) {
			if (!expect_string(lx, &m.text) || !parse_menu_flags(lx, &m) ||
			    !parse_menu_body(lx, &m.child, &m.n_child, depth + 1)) {
				free_menu_defs(m.child, m.n_child);
				return 0;
			}
		} else if (accept_word(lx, "MENUITEM")) {
			if (accept_word(lx, "SEPARATOR"))
				m.separator = 1;
			else {
				if (!expect_string(lx, &m.text))
					return 0;
				if (accept_punct(lx, ',')) {
					TOKEN *t = peek(lx);
					if (t->type == T_WORD && !is_word(t, "CHECKED") && !is_word(t, "DISABLED") &&
					    !is_word(t, "ICON")) {
						next(lx);
						m.id = t->text;
					} else if (t->type == T_NUM)
						next(lx);
				}
				if (!parse_menu_flags(lx, &m))
					return 0;
			}
		} else
			return fail(lx, "expected POPUP, MENUITEM or END, found %s", describe(peek(lx)));
		if (!grow((void **)out, *n, sizeof(MENU_DEF))) {
			free_menu_defs(m.child, m.n_child);
			return fail(lx, "out of memory", NULL);
		}
		(*out)[(*n)++] = m;
	}
	return 1;
}

static int parse_menu(GUI_RES *res, LEXER *lx) {
	MENUS_DEF m = {NULL, NULL, 0};
	if (!(m.name = expect_name(lx, "expected a menu name")))
		return 0;
	if (!parse_menu_body(lx, &m.items, &m.n, 0)) {
		free_menu_defs(m.items, m.n);
		return 0;
	}
	if (!grow((void **)&res->menus, res->n_menus, sizeof(MENUS_DEF))) {
		free_menu_defs(m.items, m.n);
		return fail(lx, "out of memory", NULL);
	}
	res->menus[res->n_menus++] = m;
	return 1;
}

GUI_RES *gui_res_parse(const char *text, const char *name) {
	GUI_RES *res = calloc(1, sizeof(GUI_RES));
	if (!res)
		return NULL;
	res_err[0] = 0;
	res->lx.src = name ? name : "<resource>";
	if (!lex(&res->lx, text ? text : "")) {
		gui_res_free(res);
		return NULL;
	}
	LEXER *lx = &res->lx;
	while (peek(lx)->type != T_EOF && !lx->failed) {
		if (accept_word(lx, "DIALOG") || accept_word(lx, "DIALOGEX"))
			parse_dialog(res, lx);
		else if (accept_word(lx, "MENU"))
			parse_menu(res, lx);
		else
			fail(lx, "expected DIALOG or MENU, found %s", describe(peek(lx)));
	}
	if (lx->failed) {
		gui_res_free(res);
		return NULL;
	}
	res->next = all_res;
	all_res = res;
	return res;
}

/* ══ Bindings ════════════════════════════════════════════════════════════ */

static BINDING *find_binding(GUI_RES *res, const char *name) {
	for (int i = 0; name && i < res->n_bind; i++)
		if (strcmp(res->bind[i].name, name) == 0)
			return &res->bind[i];
	return NULL;
}

static BINDING *add_binding(GUI_RES *res, const char *name) {
	BINDING *b = find_binding(res, name);
	if (b)
		return b;
	if (!grow((void **)&res->bind, res->n_bind, sizeof(BINDING)))
		return NULL;
	b = &res->bind[res->n_bind];
	b->name = xstrdup(name);
	if (!b->name)
		return NULL;
	b->fn = NULL;
	b->data = NULL;
	res->n_bind++;
	return b;
}

void gui_res_bind_func(GUI_RES *res, const char *name, GUI_RES_FUNC fn) {
	BINDING *b = res ? add_binding(res, name) : NULL;
	if (b)
		b->fn = fn;
}

void gui_res_bind_data(GUI_RES *res, const char *name, void *data) {
	BINDING *b = res ? add_binding(res, name) : NULL;
	if (b)
		b->data = data;
}

static GUI_RES_FUNC bound_func(GUI_RES *res, const char *name) {
	BINDING *b = find_binding(res, name);
	return b ? b->fn : NULL;
}

static void *bound_data(GUI_RES *res, const char *name) {
	BINDING *b = find_binding(res, name);
	return b ? b->data : NULL;
}

/* ══ List getters: a pool of trampolines ═════════════════════════════════
 * Allegro's list getters get no DIALOG, so each built list gets a slot with
 * its own function that knows where its items are. */

#define SLOTS 64

typedef struct {
	int used;
	GUI_ITEM *items; /* all items (trees: the full tree, flags updated in place) */
	int n;
	GUI_ITEM **visible; /* trees: the rows currently shown */
} SLOT;

static SLOT slots[SLOTS];

static char *slot_text(int s, int index, int *size) {
	if (index < 0) {
		*size = slots[s].n;
		return NULL;
	}
	return (char *)slots[s].items[index].text;
}

static GUI_ITEM *slot_item(int s, int index, int *size) {
	SLOT *sl = &slots[s];
	if (!sl->visible) { /* icon list: every item */
		if (index < 0) {
			*size = sl->n;
			return NULL;
		}
		return &sl->items[index];
	}
	if (index < 0) { /* tree: rebuild the visible rows (children of collapsed parents are hidden) */
		int n = 0, hide_below = -1;
		for (int i = 0; i < sl->n; i++) {
			GUI_ITEM *it = &sl->items[i];
			if (hide_below >= 0 && it->depth > hide_below)
				continue;
			hide_below = -1;
			sl->visible[n++] = it;
			if ((it->flags & GUI_ITEM_PARENT) && !(it->flags & GUI_ITEM_EXPANDED))
				hide_below = it->depth;
		}
		*size = n;
		return NULL;
	}
	return sl->visible[index];
}

#define TEXT_FN(i) static char *text_tramp_##i(int index, int *size) { return slot_text(i, index, size); }
#define ITEM_FN(i) static GUI_ITEM *item_tramp_##i(int index, int *size) { return slot_item(i, index, size); }

typedef char *(*TEXT_GETTER)(int, int *);
typedef GUI_ITEM *(*ITEM_GETTER)(int, int *);

#define DEF_TRAMP(i) TEXT_FN(i) ITEM_FN(i)
DEF_TRAMP(0) DEF_TRAMP(1) DEF_TRAMP(2) DEF_TRAMP(3) DEF_TRAMP(4) DEF_TRAMP(5) DEF_TRAMP(6) DEF_TRAMP(7)
DEF_TRAMP(8) DEF_TRAMP(9) DEF_TRAMP(10) DEF_TRAMP(11) DEF_TRAMP(12) DEF_TRAMP(13) DEF_TRAMP(14) DEF_TRAMP(15)
DEF_TRAMP(16) DEF_TRAMP(17) DEF_TRAMP(18) DEF_TRAMP(19) DEF_TRAMP(20) DEF_TRAMP(21) DEF_TRAMP(22) DEF_TRAMP(23)
DEF_TRAMP(24) DEF_TRAMP(25) DEF_TRAMP(26) DEF_TRAMP(27) DEF_TRAMP(28) DEF_TRAMP(29) DEF_TRAMP(30) DEF_TRAMP(31)
DEF_TRAMP(32) DEF_TRAMP(33) DEF_TRAMP(34) DEF_TRAMP(35) DEF_TRAMP(36) DEF_TRAMP(37) DEF_TRAMP(38) DEF_TRAMP(39)
DEF_TRAMP(40) DEF_TRAMP(41) DEF_TRAMP(42) DEF_TRAMP(43) DEF_TRAMP(44) DEF_TRAMP(45) DEF_TRAMP(46) DEF_TRAMP(47)
DEF_TRAMP(48) DEF_TRAMP(49) DEF_TRAMP(50) DEF_TRAMP(51) DEF_TRAMP(52) DEF_TRAMP(53) DEF_TRAMP(54) DEF_TRAMP(55)
DEF_TRAMP(56) DEF_TRAMP(57) DEF_TRAMP(58) DEF_TRAMP(59) DEF_TRAMP(60) DEF_TRAMP(61) DEF_TRAMP(62) DEF_TRAMP(63)

#define REF_TEXT(i) text_tramp_##i,
#define REF_ITEM(i) item_tramp_##i,
static const TEXT_GETTER text_tramps[SLOTS] = {
	REF_TEXT(0) REF_TEXT(1) REF_TEXT(2) REF_TEXT(3) REF_TEXT(4) REF_TEXT(5) REF_TEXT(6) REF_TEXT(7)
	REF_TEXT(8) REF_TEXT(9) REF_TEXT(10) REF_TEXT(11) REF_TEXT(12) REF_TEXT(13) REF_TEXT(14) REF_TEXT(15)
	REF_TEXT(16) REF_TEXT(17) REF_TEXT(18) REF_TEXT(19) REF_TEXT(20) REF_TEXT(21) REF_TEXT(22) REF_TEXT(23)
	REF_TEXT(24) REF_TEXT(25) REF_TEXT(26) REF_TEXT(27) REF_TEXT(28) REF_TEXT(29) REF_TEXT(30) REF_TEXT(31)
	REF_TEXT(32) REF_TEXT(33) REF_TEXT(34) REF_TEXT(35) REF_TEXT(36) REF_TEXT(37) REF_TEXT(38) REF_TEXT(39)
	REF_TEXT(40) REF_TEXT(41) REF_TEXT(42) REF_TEXT(43) REF_TEXT(44) REF_TEXT(45) REF_TEXT(46) REF_TEXT(47)
	REF_TEXT(48) REF_TEXT(49) REF_TEXT(50) REF_TEXT(51) REF_TEXT(52) REF_TEXT(53) REF_TEXT(54) REF_TEXT(55)
	REF_TEXT(56) REF_TEXT(57) REF_TEXT(58) REF_TEXT(59) REF_TEXT(60) REF_TEXT(61) REF_TEXT(62) REF_TEXT(63)};
static const ITEM_GETTER item_tramps[SLOTS] = {
	REF_ITEM(0) REF_ITEM(1) REF_ITEM(2) REF_ITEM(3) REF_ITEM(4) REF_ITEM(5) REF_ITEM(6) REF_ITEM(7)
	REF_ITEM(8) REF_ITEM(9) REF_ITEM(10) REF_ITEM(11) REF_ITEM(12) REF_ITEM(13) REF_ITEM(14) REF_ITEM(15)
	REF_ITEM(16) REF_ITEM(17) REF_ITEM(18) REF_ITEM(19) REF_ITEM(20) REF_ITEM(21) REF_ITEM(22) REF_ITEM(23)
	REF_ITEM(24) REF_ITEM(25) REF_ITEM(26) REF_ITEM(27) REF_ITEM(28) REF_ITEM(29) REF_ITEM(30) REF_ITEM(31)
	REF_ITEM(32) REF_ITEM(33) REF_ITEM(34) REF_ITEM(35) REF_ITEM(36) REF_ITEM(37) REF_ITEM(38) REF_ITEM(39)
	REF_ITEM(40) REF_ITEM(41) REF_ITEM(42) REF_ITEM(43) REF_ITEM(44) REF_ITEM(45) REF_ITEM(46) REF_ITEM(47)
	REF_ITEM(48) REF_ITEM(49) REF_ITEM(50) REF_ITEM(51) REF_ITEM(52) REF_ITEM(53) REF_ITEM(54) REF_ITEM(55)
	REF_ITEM(56) REF_ITEM(57) REF_ITEM(58) REF_ITEM(59) REF_ITEM(60) REF_ITEM(61) REF_ITEM(62) REF_ITEM(63)};

static int alloc_slot(void) {
	for (int i = 0; i < SLOTS; i++)
		if (!slots[i].used) {
			memset(&slots[i], 0, sizeof(SLOT));
			slots[i].used = 1;
			return i;
		}
	return -1;
}

/* ══ Building dialogs ════════════════════════════════════════════════════ */

static INSTANCE *find_instance(const DIALOG *dialog) {
	for (INSTANCE *in = all_instances; in; in = in->next)
		if (in->dialog == dialog)
			return in;
	return NULL;
}

static void *own(INSTANCE *in, size_t size) {
	void *p = calloc(1, size ? size : 1);
	if (!p)
		return NULL;
	if (!grow((void **)&in->owned, in->n_owned, sizeof(void *))) {
		free(p);
		return NULL;
	}
	in->owned[in->n_owned++] = p;
	return p;
}

static char *own_str(INSTANCE *in, const char *s) {
	char *d = own(in, strlen(s ? s : "") + 1);
	if (d && s)
		strcpy(d, s);
	return d;
}

/* Built-in procs CONTROL may name: only those whose dp is the (optional)
 * text. Procs that take a bitmap, a getter, a menu, a callback or an edit
 * buffer in dp have their own keyword (PICTURE, LISTBOX, MENUBAR, EDITTEXT,
 * ...); given CONTROL's text there, they would read garbage. */
static const struct { const char *name; DIALOG_PROC proc; } builtin_procs[] = {
	{"d_yield_proc", d_yield_proc}, {"d_clear_proc", d_clear_proc}, {"d_box_proc", d_box_proc},
	{"d_shadow_box_proc", d_shadow_box_proc}, {"d_text_proc", d_text_proc},
	{"d_ctext_proc", d_ctext_proc}, {"d_rtext_proc", d_rtext_proc}, {"d_button_proc", d_button_proc},
	{"d_check_proc", d_check_proc}, {"d_radio_proc", d_radio_proc},
	{"d_textbox_proc", d_textbox_proc}, {"d_panel_proc", d_panel_proc},
	{"d_groupbox_proc", d_groupbox_proc}, {"d_separator_proc", d_separator_proc},
	{"d_window_proc", d_window_proc}, {"d_dialog_frame_proc", d_dialog_frame_proc},
	{"d_statusbar_proc", d_statusbar_proc}, {"d_toggle_proc", d_toggle_proc},
	{"d_bevel_button_proc", d_bevel_button_proc}, {"d_switch_proc", d_switch_proc},
	{"d_stepper_proc", d_stepper_proc}, {"d_label_proc", d_label_proc},
	{"d_scrollbar_proc", d_scrollbar_proc}, {"d_progress_proc", d_progress_proc},
	{"d_tooltip_proc", d_tooltip_proc},
};

/* the instance holding object d, and d's index in it */
static INSTANCE *instance_of_obj(const DIALOG *d, int *index) {
	for (INSTANCE *in = all_instances; in; in = in->next)
		if (d >= in->dialog && d < in->dialog + in->n) {
			*index = (int)(d - in->dialog);
			return in;
		}
	return NULL;
}

void gui_res_set_handler(GUI_RES *res, GUI_RES_HANDLER fn, void *user) {
	if (!res)
		return;
	res->handler = fn;
	res->handler_user = user;
}

/* unbound push buttons of a resource with a handler: notify it on click */
static int res_handler_click(DIALOG *d, int ret) {
	int index;
	INSTANCE *in = instance_of_obj(d, &index);
	if (in && in->res->handler)
		ret |= in->res->handler(in->res->handler_user, in->ids[index], GUI_RES_BUTTON, index);
	return ret;
}

/* EXIT / DEFPUSHBUTTON: closes as before, after the handler */
static int res_handler_exit_proc(int msg, DIALOG *d, int c) {
	int ret = d_button_proc(msg, d, c);
	return (ret & D_CLOSE) ? res_handler_click(d, ret) : ret;
}

/* plain PUSHBUTTON: D_EXIT is set only to see the click; stays open unless
 * the handler returns D_CLOSE */
static int res_handler_push_proc(int msg, DIALOG *d, int c) {
	int ret = d_button_proc(msg, d, c);
	return (ret & D_CLOSE) ? res_handler_click(d, ret & ~D_CLOSE) : ret;
}

/* unbound menu items of a resource with a handler (active_menu = the item) */
static int res_menu_dispatch(void) {
	for (GUI_RES *r = all_res; r; r = r->next)
		for (BUILT_MENU *bm = r->built_menus; bm; bm = bm->next)
			for (int i = 0; i < bm->n_items; i++)
				if (bm->items[i] == active_menu)
					return r->handler ? r->handler(r->handler_user, bm->ids[i], GUI_RES_MENUITEM, 0) : D_O_K;
	return D_O_K;
}

/* push buttons with ON: the callback's result replaces D_CLOSE (dp3) */
static int res_button_proc(int msg, DIALOG *d, int c) {
	int ret = d_button_proc(msg, d, c);
	if ((ret & D_CLOSE) && d->dp3)
		return (ret & ~D_CLOSE) | ((int (*)(DIALOG *))d->dp3)(d);
	return ret;
}

/* Layout context: client rectangle, units, theme metrics. */
typedef struct {
	int cx, cy, cw, ch;
	int dlu, base_x, base_y;
	int margin;
} LAYOUT;

static int ux(const LAYOUT *L, int v) { return L->dlu ? (v * L->base_x + 2) / 4 : v; }
static int uy(const LAYOUT *L, int v) { return L->dlu ? (v * L->base_y + 4) / 8 : v; }

static int text_w(int role, const char *s) { return s ? gui_theme_text_width(role, s) : 0; }

/* AUTO size of a control (in pixels) */
static void auto_size(const CONTROL_DEF *c, DIALOG *d, int *w, int *h) {
	int th = gui_metric(GUI_M_TEXT_H), ch = gui_metric(GUI_M_CHECK_H), sp = gui_metric(GUI_M_SPACING);
	int bh = gui_metric(GUI_M_BUTTON_H), rows = c->rows > 0 ? c->rows : 5;
	*w = 100;
	*h = th;
	switch (c->kind) {
		case K_PUSHBUTTON: case K_DEFPUSHBUTTON: case K_TOGGLE:
			*w = gui_button_width(c->text ? c->text : "");
			*h = bh;
			break;
		case K_BEVELBUTTON:
			*w = gui_button_width(c->text ? c->text : "");
			*h = 2 * bh;
			break;
		case K_ICONBUTTON: {
			BITMAP *ic = d->dp;
			*w = *h = MAX(bh, ic ? MAX(ic->w, ic->h) + 8 : bh);
			break;
		}
		case K_CHECKBOX: case K_RADIOBUTTON:
			*w = ch + 2 * sp + text_w(GUI_FONT_CONTROL, c->text);
			*h = ch;
			break;
		case K_SWITCH:
			*w = 2 * ch + 2 * sp + text_w(GUI_FONT_CONTROL, c->text);
			*h = MAX(ch, bh);
			break;
		case K_LTEXT: case K_CTEXT: case K_RTEXT:
			*w = text_w(GUI_FONT_CONTROL, c->text) + 2;
			*h = th;
			break;
		case K_LABEL:
			*w = text_w(c->role, c->text) + 2;
			*h = gui_theme_text_height(c->role);
			break;
		case K_EDITTEXT: {
			int chars = c->limit > 0 ? MIN(c->limit, 20) : 20;
			*w = chars * MAX(1, text_w(GUI_FONT_CONTROL, "n")) + 8;
			*h = gui_metric(GUI_M_EDIT_H);
			break;
		}
		case K_TEXTBOX:
			*w = 200;
			*h = rows * gui_metric(GUI_M_ROW_H) + 8;
			break;
		case K_LISTBOX: case K_TEXTLIST: case K_TREE:
			*w = 160;
			*h = rows * gui_metric(GUI_M_ROW_H) + 4;
			break;
		case K_ICONLIST:
			*w = 240;
			*h = 160;
			break;
		case K_POPUP: {
			int mw = 0;
			for (int i = 0; i < c->n_items; i++)
				mw = MAX(mw, text_w(GUI_FONT_CONTROL, c->items[i].text));
			*w = mw + 2 * sp + 2 * gui_metric(GUI_M_POPUP_H);
			*h = gui_metric(GUI_M_POPUP_H);
			break;
		}
		case K_STEPPER: {
			char buf[16];
			snprintf(buf, sizeof(buf), "%d", c->has_max ? c->max : 99);
			*w = text_w(GUI_FONT_CONTROL, buf) + 2 * sp + gui_metric(GUI_M_POPUP_H);
			*h = gui_metric(GUI_M_POPUP_H);
			break;
		}
		case K_SLIDER:
			*w = c->vertical ? gui_metric(GUI_M_SLIDER_H) : 160;
			*h = c->vertical ? 100 : gui_metric(GUI_M_SLIDER_H);
			break;
		case K_SCROLLBAR:
			*w = c->vertical ? gui_metric(GUI_M_SCROLL_W) : 160;
			*h = c->vertical ? 100 : gui_metric(GUI_M_SCROLL_W);
			break;
		case K_PROGRESS:
			*w = 160;
			*h = gui_metric(GUI_M_PROGRESS_H);
			break;
		case K_TABS:
			*w = 240;
			*h = 160;
			break;
		case K_GROUPBOX: case K_PANEL: case K_BOX: case K_SHADOWBOX:
			*w = 160;
			*h = 80;
			break;
		case K_SEPARATOR:
			*w = 160;
			*h = 2;
			break;
		case K_STATUSBAR:
			*w = DIM_FILL;
			*h = th + 6;
			break;
		case K_TOOLTIP:
			*w = text_w(GUI_FONT_CONTROL, c->text) + 16;
			*h = th + 10;
			break;
		case K_IMAGE: {
			BITMAP *im = d->dp;
			*w = im ? im->w : 32;
			*h = im ? im->h : 32;
			break;
		}
		case K_DESKTOPICON:
			*w = 72;
			*h = 64;
			break;
		case K_DESKTOP:
			*w = *h = DIM_FILL;
			break;
		case K_MENUBAR:
			*w = DIM_FILL;
			*h = gui_metric(GUI_M_MENU_BAR_H);
			break;
		default:
			break;
	}
}

static int place(int pos, int size, int origin, int extent, int (*u)(const LAYOUT *, int), const LAYOUT *L) {
	if (pos == INT_MAX) /* bottom / right edge */
		return origin + extent - size;
	if (pos < 0)
		return origin + extent + u(L, pos) - size;
	return origin + u(L, pos);
}

static int build_control(INSTANCE *in, const CONTROL_DEF *c, DIALOG *d, const LAYOUT *L, int *focus) {
	GUI_RES *res = in->res;
	DIALOG zero = {NULL, 0, 0, 0, 0, gui_fg_color, gui_bg_color, 0, 0, 0, 0, NULL, NULL, NULL};
	*d = zero;
	d->key = c->key;
	d->flags = c->flags;
	if (c->focus)
		*focus = 1;

	void *image = c->image ? bound_data(res, c->image) : NULL;
	if (c->image && !image) {
		set_error(res->lx.src, c->line, "image '%s' is not bound (gui_res_bind_data)", c->image);
		return 0;
	}
	GUI_RES_FUNC on = c->on ? bound_func(res, c->on) : NULL;
	if (c->on && !on) {
		set_error(res->lx.src, c->line, "callback '%s' is not bound (gui_res_bind_func)", c->on);
		return 0;
	}
	char *text = c->text ? own_str(in, c->text) : NULL;

	switch (c->kind) {
		case K_PUSHBUTTON: case K_DEFPUSHBUTTON:
			d->proc = on ? res_button_proc : d_button_proc;
			d->dp = text;
			if (c->kind == K_DEFPUSHBUTTON)
				d->flags |= D_DEFAULT | D_EXIT;
			if (on) {
				d->flags |= D_EXIT;
				d->dp3 = (void *)on;
			} else if (res->handler && c->id) {
				d->proc = (d->flags & D_EXIT) ? res_handler_exit_proc : res_handler_push_proc;
				d->flags |= D_EXIT;
			}
			break;
		case K_TOGGLE: d->proc = d_toggle_proc; d->dp = text; break;
		case K_BEVELBUTTON: d->proc = d_bevel_button_proc; d->dp = text; d->dp2 = image; break;
		case K_ICONBUTTON: d->proc = d_icon_button_proc; d->dp = image; d->dp2 = text; break;
		case K_CHECKBOX: d->proc = d_check_proc; d->dp = text; d->d1 = 1; break;
		case K_RADIOBUTTON: d->proc = d_radio_proc; d->dp = text; d->d1 = c->group; d->d2 = c->square; break;
		case K_SWITCH: d->proc = d_switch_proc; d->dp = text; break;
		case K_LTEXT: d->proc = d_text_proc; d->dp = text; break;
		case K_CTEXT: d->proc = d_ctext_proc; d->dp = text; break;
		case K_RTEXT: d->proc = d_rtext_proc; d->dp = text; break;
		case K_LABEL: d->proc = d_label_proc; d->dp = text; d->d1 = c->role; d->d2 = c->align; break;
		case K_EDITTEXT: {
			/* d1 is the edit buffer's size limit: D1 sets it like LIMIT */
			int limit = c->has_d1 ? c->d1 : c->limit > 0 ? c->limit : 64;
			limit = MID(1, limit, 65535);
			char *buf = own(in, (size_t)(limit + 1) * 4);
			if (!buf)
				return 0;
			if (c->text)
				snprintf(buf, (size_t)(limit + 1) * 4, "%s", c->text);
			d->proc = d_edit_proc;
			d->dp = buf;
			d->d1 = limit;
			d->d2 = ustrlen(buf); /* d2 is the cursor, in characters */
			d->dp2 = c->placeholder ? own_str(in, c->placeholder) : NULL;
			break;
		}
		case K_TEXTBOX: d->proc = d_textbox_proc; d->dp = text ? text : own_str(in, ""); break;
		case K_LISTBOX: case K_TEXTLIST: case K_TREE: case K_ICONLIST: {
			int s = alloc_slot();
			if (s < 0) {
				set_error(res->lx.src, c->line, "too many lists (at most %d live ones)", SLOTS);
				return 0;
			}
			if (!grow((void **)&in->slots, in->n_slots, sizeof(int)))
				return 0;
			in->slots[in->n_slots++] = s;
			GUI_ITEM *items = own(in, sizeof(GUI_ITEM) * (size_t)MAX(1, c->n_items));
			if (!items)
				return 0;
			for (int i = 0; i < c->n_items; i++) {
				items[i].text = own_str(in, c->items[i].text);
				items[i].depth = c->items[i].depth;
				items[i].flags = c->items[i].flags;
				items[i].icon = c->items[i].icon ? bound_data(res, c->items[i].icon) : NULL;
				if (c->items[i].icon && !items[i].icon) {
					set_error(res->lx.src, c->line, "image '%s' is not bound (gui_res_bind_data)", c->items[i].icon);
					return 0;
				}
			}
			slots[s].items = items;
			slots[s].n = c->n_items;
			if (c->kind == K_TREE) {
				slots[s].visible = own(in, sizeof(GUI_ITEM *) * (size_t)MAX(1, c->n_items));
				if (!slots[s].visible)
					return 0;
				d->proc = d_tree_proc;
				d->dp = (void *)item_tramps[s];
			} else if (c->kind == K_ICONLIST) {
				d->proc = d_icon_list_proc;
				d->dp = (void *)item_tramps[s];
			} else {
				d->proc = (c->kind == K_LISTBOX) ? d_list_proc : d_text_list_proc;
				d->dp = (void *)text_tramps[s];
				if (c->multi)
					d->dp2 = own(in, (size_t)MAX(1, c->n_items));
			}
			d->d1 = c->has_value ? c->value : 0;
			break;
		}
		case K_POPUP: {
			MENU *m = own(in, sizeof(MENU) * (size_t)(c->n_items + 1));
			if (!m)
				return 0;
			for (int i = 0; i < c->n_items; i++)
				m[i].text = own_str(in, c->items[i].text);
			d->proc = d_popup_proc;
			d->dp = m;
			d->d1 = c->has_value ? c->value : 0;
			d->dp2 = (void *)on;
			break;
		}
		case K_STEPPER:
			d->proc = d_stepper_proc;
			d->d1 = c->has_max ? c->max : 99;
			d->d2 = c->has_value ? c->value : 0;
			d->dp2 = (void *)on;
			break;
		case K_SLIDER:
			d->proc = d_slider_proc;
			d->d1 = c->has_max ? c->max : 100;
			d->d2 = c->has_value ? c->value : 0;
			d->dp2 = (void *)on;
			break;
		case K_SCROLLBAR:
			d->proc = d_scrollbar_proc;
			d->d1 = c->has_max ? c->max : 100;
			d->d2 = c->has_value ? c->value : 0;
			d->dp2 = (void *)(intptr_t)(c->page > 0 ? c->page : MAX(1, d->d1 / 10));
			d->dp3 = (void *)on;
			break;
		case K_PROGRESS:
			d->proc = d_progress_proc;
			d->d1 = c->has_max ? c->max : 100;
			d->d2 = c->has_value ? c->value : 0;
			d->dp = text;
			break;
		case K_TABS: {
			const char **names = own(in, sizeof(char *) * (size_t)(c->n_items + 1));
			if (!names)
				return 0;
			for (int i = 0; i < c->n_items; i++)
				names[i] = own_str(in, c->items[i].text);
			d->proc = d_tabs_proc;
			d->dp = names;
			d->d1 = c->has_value ? c->value : 0;
			for (int i = 0; i < c->n_items && i < 31; i++)
				if (c->items[i].flags & GUI_ITEM_DISABLED)
					d->d2 |= 1 << i;
			d->dp2 = (void *)on;
			break;
		}
		case K_GROUPBOX: d->proc = d_groupbox_proc; d->dp = text; break;
		case K_SEPARATOR: d->proc = d_separator_proc; break;
		case K_PANEL: d->proc = d_panel_proc; d->d1 = c->style; break;
		case K_BOX: d->proc = d_box_proc; break;
		case K_SHADOWBOX: d->proc = d_shadow_box_proc; break;
		case K_STATUSBAR: d->proc = d_statusbar_proc; d->dp = text; break;
		case K_TOOLTIP: d->proc = d_tooltip_proc; d->dp = text; break;
		case K_IMAGE: d->proc = d_image_proc; d->dp = image; break;
		case K_DESKTOPICON: d->proc = d_desktop_icon_proc; d->dp = image; d->dp2 = text; break;
		case K_DESKTOP: d->proc = d_desktop_proc; d->d1 = c->style; d->dp = image; break;
		case K_MENUBAR: {
			MENU *m = c->menu ? gui_res_menu(res, c->menu) : NULL;
			if (!m) {
				if (c->menu && !res_err[0])
					set_error(res->lx.src, c->line, "unknown menu '%s'", c->menu);
				else if (!c->menu)
					set_error(res->lx.src, c->line, "MENUBAR needs MENU name");
				return 0;
			}
			res->built_menus->owner = in; /* the one just built */
			d->proc = d_menu_proc;
			d->dp = m;
			break;
		}
		case K_CONTROL: {
			DIALOG_PROC p = NULL;
			for (size_t i = 0; i < sizeof(builtin_procs) / sizeof(builtin_procs[0]); i++)
				if (strcmp(builtin_procs[i].name, c->proc) == 0)
					p = builtin_procs[i].proc;
			if (!p)
				p = (DIALOG_PROC)bound_func(res, c->proc);
			if (!p) {
				set_error(res->lx.src, c->line, "unknown proc '%s' (not a d_*_proc, not bound)", c->proc);
				return 0;
			}
			d->proc = p;
			d->dp = text;
			if (image)
				d->dp2 = image;
			if (on)
				d->dp3 = (void *)on;
			break;
		}
		default:
			return 0;
	}
	if (c->has_d1 && c->kind != K_EDITTEXT)
		d->d1 = c->d1;
	if (c->has_d2)
		d->d2 = c->d2;

	/* geometry */
	int aw, ah;
	auto_size(c, d, &aw, &ah);
	int w = (c->w == DIM_AUTO) ? aw : c->w;
	int h = (c->h == DIM_AUTO) ? ah : c->h;
	w = (w == DIM_FILL) ? DIM_FILL : (c->w == DIM_AUTO ? w : ux(L, w));
	h = (h == DIM_FILL) ? DIM_FILL : (c->h == DIM_AUTO ? h : uy(L, h));
	/* menu bars, desktops and status bars span the client without margins */
	int edge = (c->kind == K_MENUBAR || c->kind == K_DESKTOP || c->kind == K_STATUSBAR) ? 0 : L->margin;
	int x0 = (c->x == INT_MAX || c->x < 0) ? 0 : ux(L, c->x);
	int y0 = (c->y == INT_MAX || c->y < 0) ? 0 : uy(L, c->y);
	if (w == DIM_FILL)
		w = MAX(1, L->cw - x0 - edge);
	if (h == DIM_FILL)
		h = MAX(1, L->ch - y0 - edge);
	d->w = w;
	d->h = h;
	d->x = place(c->x, w, L->cx, L->cw, ux, L);
	d->y = place(c->y, h, L->cy, L->ch, uy, L);
	return 1;
}

static void free_built_menu(BUILT_MENU *bm);

static void free_instance(INSTANCE *in) {
	/* menus built for the dialog's MENUBARs (one per build, so a rebuilt
	 * dialog doesn't pile them up) */
	for (BUILT_MENU **p = in->res ? &in->res->built_menus : NULL; p && *p;) {
		BUILT_MENU *bm = *p;
		if (bm->owner == in) {
			*p = bm->next;
			free_built_menu(bm);
		} else
			p = &bm->next;
	}
	for (int i = 0; i < in->n_slots; i++)
		slots[in->slots[i]].used = 0;
	for (int i = 0; i < in->n_owned; i++)
		free(in->owned[i]);
	free(in->owned);
	free(in->slots);
	free(in->ids);
	free(in->kinds);
	free(in->dialog);
	free(in);
}

static void unlink_instance(INSTANCE *in) {
	for (INSTANCE **p = &all_instances; *p; p = &(*p)->next)
		if (*p == in) {
			*p = in->next;
			return;
		}
}

DIALOG *gui_res_dialog(GUI_RES *res, const char *name) {
	DIALOG_DEF *def = NULL;
	if (!res)
		return NULL;
	for (int i = 0; i < res->n_dialogs; i++)
		if (strcmp(res->dialogs[i].name, name) == 0)
			def = &res->dialogs[i];
	if (!def) {
		set_error(res->lx.src, 0, "no dialog named '%s'", name);
		return NULL;
	}
	if (!gui_has_theme()) { /* sizes come from the theme */
		set_error(res->lx.src, def->line, "no theme selected (gui_set_theme) for dialog '%s'", name);
		return NULL;
	}
	res_err[0] = 0;
	INSTANCE *in = calloc(1, sizeof(INSTANCE));
	if (!in)
		return NULL;
	in->res = res;
	int n = def->n_ctl + 1 + (def->frame ? 1 : 0);
	in->dialog = calloc((size_t)n + 1, sizeof(DIALOG));
	in->ids = calloc((size_t)n + 1, sizeof(char *));
	in->kinds = calloc((size_t)n + 1, sizeof(int));
	if (!in->dialog || !in->ids || !in->kinds) {
		free_instance(in);
		return NULL;
	}

	/* units */
	LAYOUT L;
	L.dlu = def->dlu;
	L.base_x = MAX(1, (gui_theme_text_width(GUI_FONT_CONTROL,
	                                        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") + 26) / 52);
	L.base_y = MAX(1, gui_metric(GUI_M_TEXT_H));
	L.margin = gui_metric(GUI_M_MARGIN);
	int cw = def->w == DIM_AUTO || def->w == DIM_FILL ? 300 : ux(&L, def->w);
	int ch = def->h == DIM_AUTO || def->h == DIM_FILL ? 200 : uy(&L, def->h);
	BITMAP *scr = gui_get_screen();
	if (def->w == DIM_FILL && scr)
		cw = scr->w;
	if (def->h == DIM_FILL && scr)
		ch = scr->h;

	/* frame: find its insets with a probe, so the client is cw x ch */
	int k = 0, left = 0, top = 0, right = 0, bottom = 0;
	if (def->frame) {
		DIALOG *f = &in->dialog[k++];
		DIALOG zero = {NULL, 0, 0, 400, 300, gui_fg_color, gui_bg_color, 0, 0, 0, 0, NULL, NULL, NULL};
		*f = zero;
		if (def->frame == 1) {
			f->proc = d_window_proc;
			f->dp = def->caption ? own_str(in, def->caption) : NULL;
			f->dp2 = def->info ? own_str(in, def->info) : NULL;
			f->d1 = def->style;
			if (def->inactive)
				f->flags |= D_INACTIVE;
			if (def->on) {
				GUI_RES_FUNC fn = bound_func(res, def->on);
				if (!fn) {
					set_error(res->lx.src, def->line, "callback '%s' is not bound (gui_res_bind_func)", def->on);
					unlink_instance(in);
					free_instance(in);
					return NULL;
				}
				f->dp3 = (void *)fn;
			}
			int x, y, w, h;
			gui_window_client(f, &x, &y, &w, &h);
			left = x - f->x;
			top = y - f->y;
			right = f->w - w - left;
			bottom = f->h - h - top;
		} else {
			f->proc = d_dialog_frame_proc;
			f->dp = def->caption ? own_str(in, def->caption) : NULL;
			left = right = bottom = 2;
			top = def->caption ? gui_metric(GUI_M_TITLE_H) : 2;
		}
		f->w = cw + left + right;
		f->h = ch + top + bottom;
	}
	int fw = cw + left + right, fh = ch + top + bottom;
	int fx = (def->x == POS_CENTER && scr) ? (scr->w - fw) / 2 : (def->x == POS_CENTER ? 0 : def->x);
	int fy = (def->y == POS_CENTER && scr) ? (scr->h - fh) / 2 : (def->y == POS_CENTER ? 0 : def->y);
	if (def->frame) {
		in->dialog[0].x = fx;
		in->dialog[0].y = fy;
	}
	L.cx = fx + left;
	L.cy = fy + top;
	L.cw = cw;
	L.ch = ch;

	int focus_set = 0;
	for (int i = 0; i < def->n_ctl; i++) {
		int focus = 0;
		in->ids[k] = def->ctl[i].id;
		in->kinds[k] = def->ctl[i].kind + 1;
		if (!build_control(in, &def->ctl[i], &in->dialog[k], &L, &focus)) {
			if (!res_err[0])
				set_error(res->lx.src, def->ctl[i].line, "cannot build the control (out of memory)");
			free_instance(in);
			return NULL;
		}
		if (focus && !focus_set) {
			in->dialog[k].flags |= D_GOTFOCUS; /* do_dialog(dlg, gui_res_focus(dlg)) starts here */
			focus_set = 1;
		}
		k++;
	}
	in->n = k;
	in->dialog[k].proc = NULL;
	in->next = all_instances;
	all_instances = in;
	return in->dialog;
}

void gui_res_dialog_free(DIALOG *dialog) {
	INSTANCE *in = find_instance(dialog);
	if (!in)
		return;
	unlink_instance(in);
	free_instance(in);
}

int gui_res_find(const DIALOG *dialog, const char *id) {
	INSTANCE *in = find_instance(dialog);
	for (int i = 0; in && id && i < in->n; i++)
		if (in->ids[i] && strcmp(in->ids[i], id) == 0)
			return i;
	return -1;
}

DIALOG *gui_res_obj(DIALOG *dialog, const char *id) {
	int i = gui_res_find(dialog, id);
	return i >= 0 ? &dialog[i] : NULL;
}

const char *gui_res_id(const DIALOG *dialog, int index) {
	INSTANCE *in = find_instance(dialog);
	return (in && index >= 0 && index < in->n) ? in->ids[index] : NULL;
}

int gui_res_value_kind(const DIALOG *dialog, int index) {
	INSTANCE *in = find_instance(dialog);
	if (!in || index < 0 || index >= in->n)
		return GUI_RES_VALUE_NONE;
	switch (in->kinds[index] - 1) {
		case K_TOGGLE: case K_CHECKBOX: case K_RADIOBUTTON: case K_SWITCH:
			return GUI_RES_VALUE_FLAG;
		case K_STEPPER: case K_SLIDER: case K_SCROLLBAR: case K_PROGRESS:
			return GUI_RES_VALUE_POS;
		case K_LISTBOX: case K_TEXTLIST: case K_TREE: case K_ICONLIST: case K_POPUP: case K_TABS:
			return GUI_RES_VALUE_SEL;
		case K_EDITTEXT:
			return GUI_RES_VALUE_EDIT;
		default:
			return GUI_RES_VALUE_NONE;
	}
}

int gui_res_text_kind(const DIALOG *dialog, int index) {
	INSTANCE *in = find_instance(dialog);
	if (!in || index < 0 || index >= in->n)
		return GUI_RES_TEXT_NONE;
	switch (in->kinds[index] - 1) {
		case K_EDITTEXT:
			return GUI_RES_TEXT_EDIT;
		case K_PUSHBUTTON: case K_DEFPUSHBUTTON: case K_TOGGLE: case K_BEVELBUTTON: case K_CHECKBOX:
		case K_RADIOBUTTON: case K_SWITCH: case K_LTEXT: case K_CTEXT: case K_RTEXT: case K_LABEL:
		case K_TEXTBOX: case K_GROUPBOX: case K_STATUSBAR: case K_TOOLTIP:
			return GUI_RES_TEXT_DP;
		case K_ICONBUTTON: case K_DESKTOPICON:
			return GUI_RES_TEXT_DP2;
		default:
			return GUI_RES_TEXT_NONE;
	}
}

int gui_res_focus(const DIALOG *dialog) {
	INSTANCE *in = find_instance(dialog);
	for (int i = 0; in && i < in->n; i++)
		if (dialog[i].flags & D_GOTFOCUS)
			return i;
	return -1;
}

const char *gui_res_text(const DIALOG *dialog, const char *id) {
	int i = gui_res_find(dialog, id);
	return i >= 0 ? (const char *)dialog[i].dp : NULL;
}

/* ══ Building menus ══════════════════════════════════════════════════════ */

static void *menu_own(BUILT_MENU *bm, size_t size) {
	void *p = calloc(1, size ? size : 1);
	if (!p)
		return NULL;
	if (!grow((void **)&bm->owned, bm->n_owned, sizeof(void *))) {
		free(p);
		return NULL;
	}
	bm->owned[bm->n_owned++] = p;
	return p;
}

static MENU *build_menu(GUI_RES *res, BUILT_MENU *bm, const MENU_DEF *defs, int n, int *ok) {
	MENU *m = menu_own(bm, sizeof(MENU) * (size_t)(n + 1));
	if (!m) {
		*ok = 0;
		return NULL;
	}
	for (int i = 0; i < n && *ok; i++) {
		const MENU_DEF *d = &defs[i];
		if (d->separator) {
			m[i].text = menu_own(bm, 1); /* "" */
			continue;
		}
		size_t len = strlen(d->text) + 1;
		m[i].text = menu_own(bm, len);
		if (!m[i].text) {
			*ok = 0;
			break;
		}
		memcpy(m[i].text, d->text, len);
		m[i].flags = d->flags;
		m[i].proc = d->id ? (int (*)(void))bound_func(res, d->id) : NULL;
		if (d->id && !m[i].proc && res->handler)
			m[i].proc = res_menu_dispatch;
		if (d->icon) {
			m[i].dp = bound_data(res, d->icon);
			if (!m[i].dp) {
				set_error(res->lx.src, 0, "image '%s' is not bound (gui_res_bind_data)", d->icon);
				*ok = 0;
			}
		}
		if (d->child)
			m[i].child = build_menu(res, bm, d->child, d->n_child, ok);
		if (d->id) {
			if (bm->n_items == bm->cap_items) {
				int cap = bm->cap_items ? 2 * bm->cap_items : 16;
				const MENU **it = realloc(bm->items, sizeof(MENU *) * (size_t)cap);
				const char **ids = realloc(bm->ids, sizeof(char *) * (size_t)cap);
				if (it) bm->items = it;
				if (ids) bm->ids = ids;
				if (!it || !ids) {
					*ok = 0;
					break;
				}
				bm->cap_items = cap;
			}
			bm->items[bm->n_items] = &m[i];
			bm->ids[bm->n_items++] = d->id;
		}
	}
	return m;
}

static void free_built_menu(BUILT_MENU *bm) {
	for (int i = 0; i < bm->n_owned; i++)
		free(bm->owned[i]);
	free(bm->owned);
	free(bm->items);
	free(bm->ids);
	free(bm);
}

MENU *gui_res_menu(GUI_RES *res, const char *name) {
	MENUS_DEF *def = NULL;
	if (!res)
		return NULL;
	for (int i = 0; i < res->n_menus; i++)
		if (strcmp(res->menus[i].name, name) == 0)
			def = &res->menus[i];
	if (!def) {
		set_error(res->lx.src, 0, "no menu named '%s'", name);
		return NULL;
	}
	BUILT_MENU *bm = calloc(1, sizeof(BUILT_MENU));
	if (!bm)
		return NULL;
	int ok = 1;
	bm->menu = build_menu(res, bm, def->items, def->n, &ok);
	if (!ok) {
		free_built_menu(bm);
		return NULL;
	}
	bm->next = res->built_menus;
	res->built_menus = bm;
	return bm->menu;
}

const char *gui_res_menu_id(const MENU *item) {
	for (GUI_RES *r = all_res; r; r = r->next)
		for (BUILT_MENU *bm = r->built_menus; bm; bm = bm->next)
			for (int i = 0; i < bm->n_items; i++)
				if (bm->items[i] == item)
					return bm->ids[i];
	return NULL;
}

/* ══ Freeing ═════════════════════════════════════════════════════════════ */

void gui_res_free(GUI_RES *res) {
	if (!res)
		return;
	for (GUI_RES **p = &all_res; *p; p = &(*p)->next)
		if (*p == res) {
			*p = res->next;
			break;
		}
	for (INSTANCE **p = &all_instances; *p;) {
		INSTANCE *in = *p;
		if (in->res == res) {
			*p = in->next;
			free_instance(in);
		} else
			p = &in->next;
	}
	while (res->built_menus) {
		BUILT_MENU *bm = res->built_menus;
		res->built_menus = bm->next;
		free_built_menu(bm);
	}
	for (int i = 0; i < res->n_dialogs; i++) {
		for (int j = 0; j < res->dialogs[i].n_ctl; j++)
			free(res->dialogs[i].ctl[j].items);
		free(res->dialogs[i].ctl);
	}
	free(res->dialogs);
	for (int i = 0; i < res->n_menus; i++)
		free_menu_defs(res->menus[i].items, res->menus[i].n);
	free(res->menus);
	for (int i = 0; i < res->n_bind; i++)
		free(res->bind[i].name);
	free(res->bind);
	for (int i = 0; i < res->lx.n; i++)
		free(res->lx.tok[i].text);
	free(res->lx.tok);
	free(res);
}
