/*
 * EdCounts - non-modal dialogs in windows.
 *
 * Object trees are built at run time (no RSC file), so the dialogs
 * fit any resolution.  Text editing is done here rather than with
 * objc_edit(): every change is redrawn through the window's rectangle
 * list, which is what keeps us safe under MultiTOS when windows of
 * other programs overlap ours.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "edcounts.h"

#define ARENA 6144

/* ------------------------------------------------------------------ */
/* Tree builder                                                        */
/* ------------------------------------------------------------------ */

void tb_init(TB *tb, int max)
{
	tb->tree = malloc(max * sizeof(OBJECT) + ARENA);
	tb->n = 0;
	tb->max = max;
	tb->arena = tb->tree ? (char *)(tb->tree + max) : NULL;
	tb->aused = 0;
	tb->asize = ARENA;
}

void *tb_alloc(TB *tb, int size)
{
	void *p;
	size = (size + 7) & ~7;
	if (!tb->arena || tb->aused + size > tb->asize)
		return NULL;
	p = tb->arena + tb->aused;
	tb->aused += size;
	memset(p, 0, size);
	return p;
}

char *tb_strdup(TB *tb, const char *s, int room)
{
	int len = (int)strlen(s);
	char *p;
	if (room < len + 1)
		room = len + 1;
	p = tb_alloc(tb, room);
	if (p)
		strcpy(p, s);
	return p ? p : (char *)"";
}

int tb_add(TB *tb, int parent, short type, unsigned short flags,
           unsigned short state, long spec, short x, short y, short w, short h)
{
	OBJECT *o;
	int n = tb->n;
	if (!tb->tree || n >= tb->max)
		return -1;
	o = &tb->tree[n];
	o->ob_next = o->ob_head = o->ob_tail = -1;
	o->ob_type = type;
	o->ob_flags = flags;
	o->ob_state = state;
	o->ob_spec.index = spec;
	o->ob_x = x;
	o->ob_y = y;
	o->ob_width = w;
	o->ob_height = h;
	if (parent >= 0) {
		OBJECT *p = &tb->tree[parent];
		if (p->ob_head < 0)
			p->ob_head = (short)n;
		else
			tb->tree[p->ob_tail].ob_next = (short)n;
		p->ob_tail = (short)n;
		o->ob_next = (short)parent;
	}
	tb->n++;
	return n;
}

int tb_root(TB *tb, short w, short h)
{
	return tb_add(tb, -1, G_BOX, OF_FL3DBAK, 0, 0x00001100L, 0, 0, w, h);
}

int tb_ibox(TB *tb, int parent, short x, short y, short w, short h)
{
	return tb_add(tb, parent, G_IBOX, 0, 0, 0L, x, y, w, h);
}

int tb_framebox(TB *tb, int parent, short x, short y, short w, short h)
{
	return tb_add(tb, parent, G_IBOX, 0, 0, 0x00011100L, x, y, w, h);
}

int tb_string(TB *tb, int parent, short x, short y, const char *s)
{
	int o = tb_add(tb, parent, G_STRING, 0, 0, 0L, x, y,
	               (short)strlen(s) * gl_wchar, gl_hchar);
	if (o >= 0)
		tb->tree[o].ob_spec.free_string = tb_strdup(tb, s, 32);
	return o;
}

static TEDINFO *new_ted(TB *tb, const char *text, int room, const char *tmplt,
                        const char *valid, short just, short colour, short thick)
{
	TEDINFO *t = tb_alloc(tb, sizeof(TEDINFO));
	if (!t)
		return NULL;
	t->te_ptext = tb_strdup(tb, text, room + 1);
	t->te_ptmplt = (char *)tb_strdup(tb, tmplt, 0);
	t->te_pvalid = (char *)tb_strdup(tb, valid, 0);
	t->te_font = IBM;
	t->te_fontid = 0;
	t->te_just = just;
	t->te_color = colour;
	t->te_fontsize = 0;
	t->te_thickness = thick;
	t->te_txtlen = (short)(room + 1);
	t->te_tmplen = (short)(strlen(tmplt) + 1);
	return t;
}

int tb_label(TB *tb, int parent, short x, short y, short w, const char *s, short colour)
{
	int o;
	TEDINFO *t = new_ted(tb, s, w, "", "", TE_LEFT, (short)(colour << 8), 0);
	if (!t)
		return -1;
	o = tb_add(tb, parent, G_TEXT, 0, 0, 0L, x, y, CX(w), gl_hchar);
	if (o >= 0)
		tb->tree[o].ob_spec.tedinfo = t;
	return o;
}

int tb_button(TB *tb, int parent, short x, short y, short w, const char *s,
              unsigned short flags)
{
	int o = tb_add(tb, parent, G_BUTTON, (unsigned short)(OF_SELECTABLE | OF_FL3DIND | flags),
	               0, 0L, x, y, CX(w), gl_hchar);
	if (o >= 0)
		tb->tree[o].ob_spec.free_string = tb_strdup(tb, s, 32);
	return o;
}

int tb_edit(TB *tb, int parent, short x, short y, const char *tmplt,
            const char *valid, int len)
{
	int o;
	TEDINFO *t = new_ted(tb, "", len, tmplt, valid, TE_LEFT, 0x1180, -1);
	if (!t)
		return -1;
	o = tb_add(tb, parent, G_FBOXTEXT, OF_EDITABLE, 0, 0L, x, y,
	           (short)strlen(tmplt) * gl_wchar, gl_hchar);
	if (o >= 0)
		tb->tree[o].ob_spec.tedinfo = t;
	return o;
}

int tb_boxtext(TB *tb, int parent, short x, short y, short w, const char *s,
               unsigned short flags)
{
	int o;
	TEDINFO *t = new_ted(tb, s, w, "", "", TE_CNTR, 0x1180, 1);
	if (!t)
		return -1;
	o = tb_add(tb, parent, G_BOXTEXT, (unsigned short)(OF_FL3DIND | flags), 0, 0L,
	           x, y, CX(w), gl_hchar);
	if (o >= 0)
		tb->tree[o].ob_spec.tedinfo = t;
	return o;
}

OBJECT *tb_finish(TB *tb)
{
	if (tb->tree && tb->n > 0)
		tb->tree[tb->n - 1].ob_flags |= OF_LASTOB;
	return tb->tree;
}

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static void set_origin(DLG *d)
{
	GRECT work;
	win_work(d->w, &work);
	d->tree[ROOT].ob_x = work.g_x;
	d->tree[ROOT].ob_y = work.g_y;
}

void dlg_obj_screen(DLG *d, short obj, GRECT *r)
{
	set_origin(d);
	objc_offset(d->tree, obj, &r->g_x, &r->g_y);
	r->g_w = d->tree[obj].ob_width;
	r->g_h = d->tree[obj].ob_height;
}

static int is_text_type(OBJECT *o)
{
	int t = o->ob_type & 0xff;
	return t == G_TEXT || t == G_BOXTEXT || t == G_FTEXT || t == G_FBOXTEXT;
}

char *dlg_text(DLG *d, short obj)
{
	OBJECT *o = &d->tree[obj];
	return is_text_type(o) ? o->ob_spec.tedinfo->te_ptext : o->ob_spec.free_string;
}

void dlg_set_text(DLG *d, short obj, const char *s)
{
	OBJECT *o = &d->tree[obj];
	int max = is_text_type(o) ? o->ob_spec.tedinfo->te_txtlen - 1 : 31;
	str_copy(dlg_text(d, obj), s, max);
	if (obj == d->edit && d->cpos > (short)strlen(dlg_text(d, obj)))
		d->cpos = (short)strlen(dlg_text(d, obj));
	if (d->w)
		dlg_redraw_obj(d, obj);
}

void dlg_redraw_obj(DLG *d, short obj)
{
	GRECT r;
	if (!d->w || d->w->iconified)
		return;
	dlg_obj_screen(d, obj, &r);
	r.g_x -= 4;
	r.g_y -= 4;
	r.g_w += 8;
	r.g_h += 8;
	win_redraw(d->w, &r);
}

void dlg_set_state(DLG *d, short obj, unsigned short st, int on, int redraw)
{
	unsigned short old = d->tree[obj].ob_state;
	if (on)
		d->tree[obj].ob_state |= st;
	else
		d->tree[obj].ob_state &= ~st;
	if (redraw && old != d->tree[obj].ob_state)
		dlg_redraw_obj(d, obj);
}

int dlg_selected(DLG *d, short obj)
{
	return (d->tree[obj].ob_state & OS_SELECTED) != 0;
}

static short obj_parent(OBJECT *tree, short obj)
{
	short i = obj, nx;
	if (obj == ROOT)
		return -1;
	for (;;) {
		nx = tree[i].ob_next;
		if (nx < 0)
			return -1;
		if (tree[nx].ob_tail == i)
			return nx;
		i = nx;
	}
}

/* x offset (in characters) of cursor position cpos within a template */
static int cursor_col(OBJECT *o, int cpos)
{
	const char *t = o->ob_spec.tedinfo->te_ptmplt;
	int i, n = 0;
	for (i = 0; t[i]; i++)
		if (t[i] == '_') {
			if (n == cpos)
				return i;
			n++;
		}
	return i;
}

static int max_chars(OBJECT *o)
{
	const char *t = o->ob_spec.tedinfo->te_ptmplt;
	int n = 0;
	for (; *t; t++)
		if (*t == '_')
			n++;
	if (n > o->ob_spec.tedinfo->te_txtlen - 1)
		n = o->ob_spec.tedinfo->te_txtlen - 1;
	return n;
}

/* ------------------------------------------------------------------ */
/* Window callbacks                                                    */
/* ------------------------------------------------------------------ */

static void dlg_draw(WIN *w, const GRECT *work, const GRECT *clip)
{
	DLG *d = w->data;
	d->tree[ROOT].ob_x = work->g_x;
	d->tree[ROOT].ob_y = work->g_y;
	objc_draw_grect(d->tree, ROOT, MAX_DEPTH, clip);
	if (d->postdraw)
		d->postdraw(d, clip);
	if (d->edit > 0) {
		OBJECT *o = &d->tree[d->edit];
		short x, y, cy;
		objc_offset(d->tree, d->edit, &x, &y);
		x += cursor_col(o, d->cpos) * gl_wchar;
		cy = y + (o->ob_height - gl_hchar) / 2;
		vdi_line(x, cy, x, cy + gl_hchar - 1, col_alert());
		vdi_line(x + 1, cy, x + 1, cy + gl_hchar - 1, col_alert());
	}
}

void dlg_set_focus(DLG *d, short obj)
{
	short old = d->edit;
	d->edit = obj;
	d->cpos = obj > 0 ? (short)strlen(dlg_text(d, obj)) : 0;
	if (old > 0 && old != obj)
		dlg_redraw_obj(d, old);
	if (obj > 0)
		dlg_redraw_obj(d, obj);
}

static short next_edit(DLG *d, int dir)
{
	int i, n = 0, cur = d->edit;
	while (!(d->tree[n].ob_flags & OF_LASTOB))
		n++;
	n++;
	for (i = 1; i <= n; i++) {
		int k = ((cur + dir * i) % n + n) % n;
		OBJECT *o = &d->tree[k];
		if ((o->ob_flags & OF_EDITABLE) && !(o->ob_flags & OF_HIDETREE) &&
		    !(o->ob_state & OS_DISABLED))
			return (short)k;
	}
	return (short)cur;
}

static void press_button(DLG *d, short obj)
{
	dlg_set_state(d, obj, OS_SELECTED, 1, 1);
	evnt_timer(90L);
	dlg_set_state(d, obj, OS_SELECTED, 0, 1);
	if (d->button)
		d->button(d, obj, 1);
}

static int char_ok(OBJECT *o, int pos, int *c)
{
	const char *v = o->ob_spec.tedinfo->te_pvalid;
	int n = (int)strlen(v);
	char vc = n ? v[pos < n ? pos : n - 1] : 'X';
	switch (vc) {
	case '9':
		return isdigit(*c);
	case 'A':
		*c = toupper(*c);
		/* fall through */
	case 'a':
		return isalpha(*c) || *c == ' ';
	case 'N':
	case 'n':
		return isalnum(*c) || *c == ' ';
	default:
		return *c >= 32;
	}
}

static int dlg_key(WIN *w, short kr, short ks)
{
	DLG *d = w->data;
	int scan = (kr >> 8) & 0xff, asc = kr & 0xff, i;
	OBJECT *o;
	char *s;
	int len;

	if (ks & K_CTRL)
		return 0;
	if (scan == 0x1c || scan == 0x72) {           /* Return / Enter */
		for (i = 0; ; i++) {
			if ((d->tree[i].ob_flags & OF_DEFAULT) && !(d->tree[i].ob_state & OS_DISABLED)) {
				press_button(d, (short)i);
				return 1;
			}
			if (d->tree[i].ob_flags & OF_LASTOB)
				break;
		}
		return 1;
	}
	if (d->edit <= 0)
		return 0;
	o = &d->tree[d->edit];
	s = o->ob_spec.tedinfo->te_ptext;
	len = (int)strlen(s);

	switch (scan) {
	case 0x0f:                                     /* Tab */
		dlg_set_focus(d, next_edit(d, (ks & 3) ? -1 : 1));
		return 1;
	case 0x50:                                     /* Down */
		dlg_set_focus(d, next_edit(d, 1));
		return 1;
	case 0x48:                                     /* Up */
		dlg_set_focus(d, next_edit(d, -1));
		return 1;
	case 0x4b:                                     /* Left */
		if (d->cpos > 0)
			d->cpos--;
		dlg_redraw_obj(d, d->edit);
		return 1;
	case 0x4d:                                     /* Right */
		if (d->cpos < len)
			d->cpos++;
		dlg_redraw_obj(d, d->edit);
		return 1;
	case 0x47:                                     /* ClrHome */
		d->cpos = (ks & 3) ? (short)len : 0;
		dlg_redraw_obj(d, d->edit);
		return 1;
	case 0x01:                                     /* Esc: clear */
		s[0] = 0;
		d->cpos = 0;
		break;
	case 0x0e:                                     /* Backspace */
		if (d->cpos == 0)
			return 1;
		memmove(s + d->cpos - 1, s + d->cpos, len - d->cpos + 1);
		d->cpos--;
		break;
	case 0x53:                                     /* Delete */
		if (d->cpos >= len)
			return 1;
		memmove(s + d->cpos, s + d->cpos + 1, len - d->cpos);
		break;
	default: {
		int c = asc;
		if (c < 32 || c == 127)
			return 0;
		if (len >= max_chars(o) || !char_ok(o, d->cpos, &c))
			return 1;
		memmove(s + d->cpos + 1, s + d->cpos, len - d->cpos + 1);
		s[d->cpos++] = (char)c;
		break;
	}
	}
	dlg_redraw_obj(d, d->edit);
	if (d->changed)
		d->changed(d, d->edit);
	return 1;
}

static void track_exit(DLG *d, short obj)
{
	GRECT r;
	short mbuf[8], mx, my, mb, mk, kr, clk, ev, inside = 1;

	dlg_obj_screen(d, obj, &r);
	wind_update(BEG_MCTRL);
	dlg_set_state(d, obj, OS_SELECTED, 1, 1);
	for (;;) {
		ev = evnt_multi(MU_BUTTON | MU_M1, 1, 1, 0,
		                inside, r.g_x, r.g_y, r.g_w, r.g_h,
		                0, 0, 0, 0, 0, mbuf, 0L, &mx, &my, &mb, &mk, &kr, &clk);
		if (ev & MU_M1) {
			inside = !inside;
			dlg_set_state(d, obj, OS_SELECTED, inside, 1);
		}
		if (ev & MU_BUTTON)
			break;
	}
	wind_update(END_MCTRL);
	dlg_set_state(d, obj, OS_SELECTED, 0, 1);
	if (inside && d->button)
		d->button(d, obj, 1);
}

static void dlg_click(WIN *w, short mx, short my, short clicks, short ks)
{
	DLG *d = w->data;
	OBJECT *o;
	short obj;
	(void)ks;

	set_origin(d);
	obj = objc_find(d->tree, ROOT, MAX_DEPTH, mx, my);
	if (obj < 0)
		return;
	o = &d->tree[obj];
	if (o->ob_state & OS_DISABLED)
		return;

	if (o->ob_flags & OF_EDITABLE) {
		short x, y;
		int col, i, n = 0;
		const char *t = o->ob_spec.tedinfo->te_ptmplt;
		objc_offset(d->tree, obj, &x, &y);
		col = (mx - x) / gl_wchar;
		for (i = 0; t[i] && i < col; i++)
			if (t[i] == '_')
				n++;
		if (n > (int)strlen(o->ob_spec.tedinfo->te_ptext))
			n = (int)strlen(o->ob_spec.tedinfo->te_ptext);
		if (d->edit != obj)
			dlg_set_focus(d, obj);
		d->cpos = (short)n;
		dlg_redraw_obj(d, obj);
	} else if (o->ob_flags & OF_TOUCHEXIT) {
		if (d->button)
			d->button(d, obj, clicks);
	} else if (o->ob_flags & OF_SELECTABLE) {
		if (o->ob_flags & OF_RBUTTON) {
			short p = obj_parent(d->tree, obj), k;
			if (p >= 0)
				for (k = d->tree[p].ob_head; k != p && k >= 0; k = d->tree[k].ob_next)
					if (k != obj && (d->tree[k].ob_flags & OF_RBUTTON))
						dlg_set_state(d, k, OS_SELECTED, 0, 1);
			dlg_set_state(d, obj, OS_SELECTED, 1, 1);
			if (d->changed)
				d->changed(d, obj);
		} else if (o->ob_flags & OF_EXIT) {
			track_exit(d, obj);
		} else {
			dlg_set_state(d, obj, OS_SELECTED, !(o->ob_state & OS_SELECTED), 1);
			if (d->changed)
				d->changed(d, obj);
		}
	}
}

WIN *dlg_window(DLG *d, int type, const char *title, int with_info)
{
	WIN *w = win_create(type, NAME | CLOSER | MOVER | (with_info ? INFO : 0), title,
	                    d->tree[ROOT].ob_width, d->tree[ROOT].ob_height);
	if (!w)
		return NULL;
	d->w = w;
	w->data = d;
	w->draw = dlg_draw;
	w->click = dlg_click;
	w->key = dlg_key;
	return w;
}

/* ------------------------------------------------------------------ */
/* Category picker: AES popup where available, else cycles            */
/* ------------------------------------------------------------------ */

int cat_popup(DLG *d, short anchor, int current, int allow_all)
{
	GRECT r;
	TB tb;
	MENU m, out;
	OBJECT *tree;
	int i, root, first, n, chosen = -2;
	char line[CATLEN + 8];

	if (!has_popup) {
		int next = current + 1;
		if (next >= ncats)
			next = allow_all ? -1 : 0;
		return next;
	}
	n = ncats + (allow_all ? 1 : 0);
	tb_init(&tb, n + 2);
	root = tb_add(&tb, -1, G_BOX, 0, 0, 0x00FF1100L, 0, 0,
	              CX(CATLEN + 4), (short)(n * gl_hchar));
	first = tb.n;
	for (i = 0; i < n; i++) {
		int c = allow_all ? i - 1 : i;
		int o;
		strcpy(line, "  ");
		strcat(line, c < 0 ? "All categories" : cats[c].name);
		o = tb_string(&tb, root, 0, (short)(i * gl_hchar), line);
		if (o >= 0) {
			tb.tree[o].ob_width = CX(CATLEN + 4);
			if (c == current)
				tb.tree[o].ob_state |= OS_CHECKED;
		}
	}
	tree = tb_finish(&tb);
	if (!tree)
		return -2;
	dlg_obj_screen(d, anchor, &r);
	m.mn_tree = tree;
	m.mn_menu = ROOT;
	m.mn_item = (short)(first + (allow_all ? current + 1 : (current < 0 ? 0 : current)));
	m.mn_scroll = n > 16 ? first : 0;
	m.mn_keystate = 0;
	if (menu_popup(&m, r.g_x, r.g_y, &out) && out.mn_tree == tree) {
		i = out.mn_item - first;
		if (i >= 0 && i < n)
			chosen = allow_all ? i - 1 : i;
	}
	free(tree);
	return chosen;
}
