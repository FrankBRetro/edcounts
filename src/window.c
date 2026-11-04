/*
 * EdCounts - window manager.
 * Every window is non-modal; all drawing goes through the AES
 * rectangle list so EdCounts co-exists with other MultiTOS programs.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdlib.h>
#include <string.h>
#include "edcounts.h"

static WIN *wins;

#define MIN_W 120
#define MIN_H 64

WIN *win_by_handle(short h)
{
	WIN *w;
	for (w = wins; w; w = w->next)
		if (w->handle == h)
			return w;
	return NULL;
}

WIN *win_by_type(int type)
{
	WIN *w;
	for (w = wins; w; w = w->next)
		if (w->type == type)
			return w;
	return NULL;
}

WIN *win_top(void)
{
	short h, d;
	wind_get(0, WF_TOP, &h, &d, &d, &d);
	return win_by_handle(h);
}

void win_work(WIN *w, GRECT *r)
{
	wind_get_grect(w->handle, WF_WORKXYWH, r);
}

int win_bring(int type)
{
	WIN *w = win_by_type(type);
	short d;
	if (!w)
		return 0;
	if (w->iconified) {
		short msg[8];
		msg[0] = WM_UNICONIFY;
		msg[1] = ap_id;
		msg[2] = 0;
		msg[3] = w->handle;
		msg[4] = msg[5] = msg[6] = msg[7] = 0;
		win_message(msg);
	}
	d = 0;
	wind_set(w->handle, WF_TOP, d, 0, 0, 0);
	if (w->topped)
		w->topped(w, 1);
	return 1;
}

void win_default_place(GRECT *o, short w, short h)
{
	static int stagger;
	WIN *x;
	int n = 0;
	for (x = wins; x; x = x->next)
		n++;
	o->g_w = w < desk.g_w ? w : desk.g_w;
	o->g_h = h < desk.g_h ? h : desk.g_h;
	o->g_x = desk.g_x + 16 + ((n + stagger) % 6) * 2 * gl_wchar;
	o->g_y = desk.g_y + 8 + ((n + stagger) % 6) * gl_hchar;
	stagger++;
	if (o->g_x + o->g_w > desk.g_x + desk.g_w)
		o->g_x = desk.g_x + desk.g_w - o->g_w;
	if (o->g_y + o->g_h > desk.g_y + desk.g_h)
		o->g_y = desk.g_y + desk.g_h - o->g_h;
	if (o->g_x < desk.g_x)
		o->g_x = desk.g_x;
	if (o->g_y < desk.g_y)
		o->g_y = desk.g_y;
}

WIN *win_create(int type, int kind, const char *title, short ww, short wh)
{
	WIN *w = calloc(1, sizeof(WIN));
	GRECT in, out;
	if (!w)
		return NULL;
	if (has_iconify)
		kind |= SMALLER;
	w->type = (short)type;
	w->kind = (short)kind;
	w->icon = -1;
	str_copy(w->title, title, 79);
	in.g_x = desk.g_x;
	in.g_y = desk.g_y;
	in.g_w = ww;
	in.g_h = wh;
	wind_calc_grect(WC_BORDER, kind, &in, &out);
	w->saved = out;          /* wanted outer size, used by win_open */
	w->handle = wind_create_grect(kind, &desk);
	if (w->handle < 0) {
		free(w);
		form_alert(1, "[3][EdCounts:|No more windows available.|Close a window and|try again.][ OK ]");
		return NULL;
	}
	w->next = wins;
	wins = w;
	return w;
}

int win_open(WIN *w, const GRECT *where)
{
	GRECT o;
	if (where)
		o = *where;
	else
		win_default_place(&o, w->saved.g_w, w->saved.g_h);
	wind_set_str(w->handle, WF_NAME, w->title);
	if (w->kind & INFO)
		wind_set_str(w->handle, WF_INFO, w->info);
	if (w->kind & VSLIDE) {
		wind_set(w->handle, WF_VSLSIZE, 1000, 0, 0, 0);
		wind_set(w->handle, WF_VSLIDE, 0, 0, 0, 0);
	}
	if (!wind_open_grect(w->handle, &o))
		return 0;
	w->opened = 1;
	if (w->line_h)
		win_set_lines(w, w->total_lines);
	return 1;
}

void win_close(WIN *w)
{
	WIN **p;
	wind_close(w->handle);
	wind_delete(w->handle);
	for (p = &wins; *p; p = &(*p)->next)
		if (*p == w) {
			*p = w->next;
			break;
		}
	if (w->destroy)
		w->destroy(w);
	free(w);
}

void win_close_all(void)
{
	while (wins)
		win_close(wins);
}

void win_set_title(WIN *w, const char *t)
{
	str_copy(w->title, t, 79);
	wind_set_str(w->handle, WF_NAME, w->title);
}

void win_set_info(WIN *w, const char *t)
{
	if (!(w->kind & INFO))
		return;
	if (strcmp(w->info, t) == 0)
		return;
	str_copy(w->info, t, 127);
	wind_set_str(w->handle, WF_INFO, w->info);
}

/* ------------------------------------------------------------------ */
/* Redraw                                                              */
/* ------------------------------------------------------------------ */

void win_redraw(WIN *w, const GRECT *area)
{
	GRECT r, work, a = *area;
	if (!w->opened || !rc_intersect(&desk, &a))
		return;
	win_work(w, &work);
	wind_update(BEG_UPDATE);
	graf_mouse(M_OFF, NULL);
	wind_get_grect(w->handle, WF_FIRSTXYWH, &r);
	while (r.g_w > 0 && r.g_h > 0) {
		if (rc_intersect(&a, &r)) {
			vdi_clip(&r);
			if (w->iconified)
				desk_draw_icon(w->icon, &work, &r);
			else if (w->draw)
				w->draw(w, &work, &r);
		}
		wind_get_grect(w->handle, WF_NEXTXYWH, &r);
	}
	vdi_noclip();
	graf_mouse(M_ON, NULL);
	wind_update(END_UPDATE);
}

void win_redraw_work(WIN *w)
{
	GRECT work;
	win_work(w, &work);
	win_redraw(w, &work);
}

void win_refresh_all(void)
{
	WIN *w;
	for (w = wins; w; w = w->next) {
		if (w->refresh)
			w->refresh(w);
		if (!w->iconified && w->type != WT_ENTRY && w->type != WT_CATS &&
		    w->type != WT_FILTER && w->type != WT_ABOUT)
			win_redraw_work(w);
	}
}

/* ------------------------------------------------------------------ */
/* Line scrolling                                                      */
/* ------------------------------------------------------------------ */

int win_visible_lines(WIN *w)
{
	GRECT work;
	int n;
	if (w->line_h <= 0)
		return 1;
	win_work(w, &work);
	n = (work.g_h - w->header_h) / w->line_h;
	return n < 1 ? 1 : n;
}

static void update_slider(WIN *w)
{
	long vis = win_visible_lines(w), size, pos;
	if (!(w->kind & VSLIDE))
		return;
	if (w->total_lines <= vis) {
		size = 1000;
		pos = 0;
	} else {
		size = 1000L * vis / w->total_lines;
		if (size < 1)
			size = 1;
		pos = 1000L * w->top_line / (w->total_lines - vis);
	}
	wind_set(w->handle, WF_VSLSIZE, (short)size, 0, 0, 0);
	wind_set(w->handle, WF_VSLIDE, (short)pos, 0, 0, 0);
}

static long clamp_top(WIN *w, long line)
{
	long max = w->total_lines - win_visible_lines(w);
	if (line > max)
		line = max;
	if (line < 0)
		line = 0;
	return line;
}

void win_set_lines(WIN *w, long total)
{
	w->total_lines = total;
	w->top_line = clamp_top(w, w->top_line);
	update_slider(w);
}

void win_scroll_to(WIN *w, long line)
{
	line = clamp_top(w, line);
	if (line == w->top_line)
		return;
	w->top_line = line;
	update_slider(w);
	win_redraw_work(w);
}

/* ------------------------------------------------------------------ */
/* Window arrangement                                                  */
/* ------------------------------------------------------------------ */

void win_cycle(void)
{
	WIN *t = win_top(), *n;
	if (!wins)
		return;
	n = t && t->next ? t->next : wins;
	wind_set(n->handle, WF_TOP, 0, 0, 0, 0);
}

void win_tile(void)
{
	WIN *w;
	int n = 0, cols = 1, rows, i = 0;
	GRECT c, cur;
	for (w = wins; w; w = w->next)
		if (!w->iconified)
			n++;
	if (!n)
		return;
	while (cols * cols < n)
		cols++;
	rows = (n + cols - 1) / cols;
	for (w = wins; w; w = w->next) {
		if (w->iconified)
			continue;
		c.g_w = desk.g_w / cols;
		c.g_h = desk.g_h / rows;
		c.g_x = desk.g_x + (i % cols) * c.g_w;
		c.g_y = desk.g_y + (i / cols) * c.g_h;
		wind_get_grect(w->handle, WF_CURRXYWH, &cur);
		if (w->kind & SIZER) {
			cur = c;
		} else {
			cur.g_x = c.g_x;
			cur.g_y = c.g_y;
		}
		wind_set_grect(w->handle, WF_CURRXYWH, &cur);
		if (w->resized)
			w->resized(w);
		if (w->line_h)
			win_set_lines(w, w->total_lines);
		i++;
	}
}

/* ------------------------------------------------------------------ */
/* Message dispatch                                                    */
/* ------------------------------------------------------------------ */

int win_message(short msg[8])
{
	WIN *w = win_by_handle(msg[3]);
	GRECT r;
	if (!w)
		return 0;
	r.g_x = msg[4];
	r.g_y = msg[5];
	r.g_w = msg[6];
	r.g_h = msg[7];

	switch (msg[0]) {
	case WM_REDRAW:
		win_redraw(w, &r);
		break;
	case WM_TOPPED:
		wind_set(w->handle, WF_TOP, 0, 0, 0, 0);
		if (w->topped)
			w->topped(w, 1);
		break;
	case WM_NEWTOP:
	case WM_ONTOP:
		if (w->topped)
			w->topped(w, 1);
		break;
	case WM_UNTOPPED:
		if (w->topped)
			w->topped(w, 0);
		break;
	case WM_BOTTOMED:
		wind_set(w->handle, WF_BOTTOM, 0, 0, 0, 0);
		break;
	case WM_CLOSED:
		if (!w->closing || w->closing(w))
			win_close(w);
		break;
	case WM_MOVED:
		wind_set_grect(w->handle, WF_CURRXYWH, &r);
		break;
	case WM_SIZED:
		if (r.g_w < MIN_W)
			r.g_w = MIN_W;
		if (r.g_h < MIN_H)
			r.g_h = MIN_H;
		wind_set_grect(w->handle, WF_CURRXYWH, &r);
		if (w->resized)
			w->resized(w);
		if (w->line_h)
			win_set_lines(w, w->total_lines);
		win_redraw_work(w);
		break;
	case WM_FULLED: {
		GRECT cur, full, prev;
		wind_get_grect(w->handle, WF_CURRXYWH, &cur);
		wind_get_grect(w->handle, WF_FULLXYWH, &full);
		wind_get_grect(w->handle, WF_PREVXYWH, &prev);
		if (cur.g_x == full.g_x && cur.g_y == full.g_y &&
		    cur.g_w == full.g_w && cur.g_h == full.g_h)
			wind_set_grect(w->handle, WF_CURRXYWH, &prev);
		else
			wind_set_grect(w->handle, WF_CURRXYWH, &full);
		if (w->resized)
			w->resized(w);
		if (w->line_h)
			win_set_lines(w, w->total_lines);
		win_redraw_work(w);
		break;
	}
	case WM_ARROWED: {
		long vis = win_visible_lines(w);
		switch (msg[4]) {
		case WA_UPPAGE: win_scroll_to(w, w->top_line - vis); break;
		case WA_DNPAGE: win_scroll_to(w, w->top_line + vis); break;
		case WA_UPLINE: win_scroll_to(w, w->top_line - 1); break;
		case WA_DNLINE: win_scroll_to(w, w->top_line + 1); break;
		}
		break;
	}
	case WM_VSLID: {
		long vis = win_visible_lines(w);
		if (w->total_lines > vis)
			win_scroll_to(w, (long)msg[4] * (w->total_lines - vis) / 1000L);
		break;
	}
	case WM_ICONIFY:
	case WM_ALLICONIFY:
		if (!w->iconified) {
			wind_get_grect(w->handle, WF_CURRXYWH, &w->saved);
			wind_set_grect(w->handle, WF_ICONIFY, &r);
			w->iconified = 1;
			wind_set_str(w->handle, WF_NAME, APP_NAME);
		}
		break;
	case WM_UNICONIFY:
		if (w->iconified) {
			wind_set_grect(w->handle, WF_UNICONIFY, &w->saved);
			w->iconified = 0;
			wind_set_str(w->handle, WF_NAME, w->title);
			if (w->line_h)
				win_set_lines(w, w->total_lines);
		}
		break;
	default:
		return 0;
	}
	return 1;
}
