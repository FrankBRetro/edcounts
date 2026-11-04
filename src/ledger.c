/*
 * EdCounts - Ledger window: scrollable, sortable list of entries.
 * Click a column heading to sort (click again to reverse).
 * Double-click or Return edits; Delete removes; Insert adds.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdio.h>
#include <string.h>
#include "edcounts.h"

static WIN *lw;
static int  sel = -1;          /* trans index */

typedef struct {
	short date, cat, item, note, amount, right, note_w, item_w;
} COLS;

static void columns(const GRECT *work, COLS *c)
{
	short x = work->g_x + 4, avail;
	c->date = x;
	c->cat = c->date + 11 * cw;
	c->item = c->cat + (CATLEN + 1) * cw;
	c->right = work->g_x + work->g_w - 6;
	c->amount = c->right - 12 * cw;
	avail = c->amount - c->item - cw;
	if (avail > 44 * cw) {
		c->note_w = avail / 3;
		c->item_w = avail - c->note_w - cw;
		c->note = c->item + c->item_w + cw;
	} else {
		c->note_w = 0;
		c->item_w = avail;
		c->note = 0;
	}
}

static int row_of_sel(void)
{
	int i;
	for (i = 0; i < nview; i++)
		if (view[i] == sel)
			return i;
	return -1;
}

static void ledger_draw(WIN *w, const GRECT *work, const GRECT *clip)
{
	COLS c;
	GRECT r;
	short y, hy, ty;
	long i;
	char buf[40];
	(void)clip;

	columns(work, &c);
	vdi_fill(work, 0);

	/* heading row */
	r.g_x = work->g_x;
	r.g_y = work->g_y;
	r.g_w = work->g_w;
	r.g_h = w->header_h - 1;
	vdi_header_fill(&r);
	vdi_line(work->g_x, work->g_y + w->header_h - 1, work->g_x + work->g_w - 1,
	         work->g_y + w->header_h - 1, col_text());
	hy = work->g_y + (w->header_h - ch) / 2;
	vdi_bold(1);
	{
		char hb[24];
		struct { short x; const char *t; int k; } h[5];
		int k, nh = 0;
		h[nh].x = c.date; h[nh].t = "Date"; h[nh++].k = SORT_DATE;
		h[nh].x = c.cat;  h[nh].t = "Category"; h[nh++].k = SORT_CAT;
		h[nh].x = c.item; h[nh].t = "Item"; h[nh++].k = SORT_ITEM;
		if (c.note) {
			h[nh].x = c.note; h[nh].t = "Note"; h[nh++].k = -1;
		}
		h[nh].x = c.amount + 4 * cw; h[nh].t = "Amount"; h[nh++].k = SORT_AMOUNT;
		for (k = 0; k < nh; k++) {
			strcpy(hb, h[k].t);
			if (h[k].k == sort_key)
				strcat(hb, sort_rev ? " \002" : " \001");
			vdi_text(h[k].x, hy, hb, col_text());
		}
	}
	vdi_bold(0);

	/* rows */
	for (i = w->top_line; i < nview; i++) {
		TRANS *t;
		short tc;
		y = work->g_y + w->header_h + (short)(i - w->top_line) * w->line_h;
		if (y >= work->g_y + work->g_h)
			break;
		if (y + w->line_h < clip->g_y || y > clip->g_y + clip->g_h)
			continue;
		t = &trans[view[i]];
		tc = col_text();
		if (view[i] == sel) {
			r.g_x = work->g_x;
			r.g_y = y;
			r.g_w = work->g_w;
			r.g_h = w->line_h;
			vdi_fill(&r, col_select());
			tc = col_select_text();
		}
		ty = y + (w->line_h - ch) / 2;
		fmt_date(t->date, buf);
		vdi_text(c.date, ty, buf, tc);
		vdi_swatch(c.cat, ty + 1, cw - 1, ch - 2, cats[t->cat].hue);
		vdi_text_fit(c.cat + cw + cw / 2, ty, (CATLEN - 1) * cw, cats[t->cat].name, tc);
		vdi_text_fit(c.item, ty, c.item_w, t->item, tc);
		if (c.note)
			vdi_text_fit(c.note, ty, c.note_w, t->note, tc);
		if (t->flags & TF_INCOME) {
			buf[0] = '+';
			fmt_money(t->amount, buf + 1);
			vdi_text_right(c.right, ty, buf, view[i] == sel ? tc : col_income());
		} else {
			fmt_money(t->amount, buf);
			vdi_text_right(c.right, ty, buf, tc);
		}
	}
	if (nview == 0) {
		const char *msg = ntrans ? "No entries match the filter." :
		                  "No entries yet - double-click New Entry.";
		vdi_text(work->g_x + 8, work->g_y + w->header_h + ch, msg, col_grid());
	}
}

static void ensure_visible(int row)
{
	int vis = win_visible_lines(lw);
	if (row < lw->top_line)
		win_scroll_to(lw, row);
	else if (row >= lw->top_line + vis)
		win_scroll_to(lw, row - vis + 1);
}

static void select_row(int row)
{
	if (row < 0 || row >= nview)
		return;
	sel = view[row];
	ensure_visible(row);
	win_redraw_work(lw);
	menu_update_checks();
}

static void ledger_click(WIN *w, short mx, short my, short clicks, short ks)
{
	GRECT work;
	COLS c;
	int row;
	(void)ks;
	win_work(w, &work);
	columns(&work, &c);
	if (my < work.g_y + w->header_h) {
		int key = mx >= c.amount ? SORT_AMOUNT : mx >= c.item ? SORT_ITEM :
		          mx >= c.cat ? SORT_CAT : SORT_DATE;
		if (c.note && mx >= c.note && mx < c.amount)
			return;
		if (key == sort_key)
			sort_rev = !sort_rev;
		else {
			sort_key = key;
			sort_rev = (key == SORT_DATE || key == SORT_AMOUNT);
		}
		app_data_changed();
		return;
	}
	row = (int)(w->top_line + (my - work.g_y - w->header_h) / w->line_h);
	if (row < 0 || row >= nview) {
		sel = -1;
		win_redraw_work(w);
		menu_update_checks();
		return;
	}
	select_row(row);
	if (clicks >= 2)
		entry_open(sel);
}

static int ledger_key(WIN *w, short kr, short ks)
{
	int scan = (kr >> 8) & 0xff, row = row_of_sel();
	(void)ks;
	switch (scan) {
	case 0x48:                                /* Up */
		select_row(row < 0 ? 0 : row - 1);
		return 1;
	case 0x50:                                /* Down */
		select_row(row < 0 ? 0 : row + 1);
		return 1;
	case 0x47:                                /* ClrHome */
		select_row((ks & 3) ? nview - 1 : 0);
		return 1;
	case 0x1c:
	case 0x72:                                /* Return */
		if (sel >= 0)
			entry_open(sel);
		return 1;
	case 0x53:                                /* Delete */
		ledger_delete_selected();
		return 1;
	case 0x52:                                /* Insert */
		entry_open(-1);
		return 1;
	}
	(void)w;
	return 0;
}

static void ledger_refresh(WIN *w)
{
	char buf[128], a[24], b[24], n[24], f[80];
	long spent, income;
	view_totals(&spent, &income);
	fmt_money(spent, a);
	fmt_money(income, b);
	fmt_money(income - spent, n);
	filter_describe(f);
	sprintf(buf, " %s: %d entries  Out %s  In %s  Net %s", f, nview, a, b, n);
	win_set_info(w, buf);
	if (sel >= ntrans)
		sel = -1;
	win_set_lines(w, nview);
}

static void ledger_destroy(WIN *w)
{
	(void)w;
	lw = NULL;
	sel = -1;
	menu_update_checks();
}

void ledger_open(void)
{
	GRECT where;
	short ww, wh;
	if (win_bring(WT_LEDGER))
		return;
	ww = (short)(cw * 74);
	wh = (short)((ch + 2) * 16 + ch + 4);
	if (ww > desk.g_w - 40)
		ww = desk.g_w - 40;
	if (wh > desk.g_h - 50)
		wh = desk.g_h - 50;
	lw = win_create(WT_LEDGER, NAME | CLOSER | FULLER | MOVER | INFO | SIZER |
	                UPARROW | DNARROW | VSLIDE, "", ww, wh);
	if (!lw)
		return;
	lw->icon = IC_LEDGER;
	lw->line_h = ch + 2;
	lw->header_h = ch + 4;
	lw->draw = ledger_draw;
	lw->click = ledger_click;
	lw->key = ledger_key;
	lw->refresh = ledger_refresh;
	lw->destroy = ledger_destroy;
	app_update_titles();
	ledger_refresh(lw);
	win_default_place(&where, lw->saved.g_w, lw->saved.g_h);
	win_open(lw, &where);
	ledger_refresh(lw);
}

int ledger_selected(void)
{
	return (lw && sel >= 0 && sel < ntrans) ? sel : -1;
}

void ledger_delete_selected(void)
{
	char msg[160], d[16], m[24], item[24];
	int idx = ledger_selected();
	if (idx < 0)
		return;
	fmt_date(trans[idx].date, d);
	fmt_money(trans[idx].amount, m);
	str_copy(item, trans[idx].item, 20);
	{
		char *p;
		while ((p = strpbrk(item, "[]|")) != NULL)
			*p = ' ';
	}
	sprintf(msg, "[2][Delete this entry?| |%s  %s|%s][Delete|Cancel]", d, m,
	        item[0] ? item : "(no item)");
	if (form_alert(2, msg) != 1)
		return;
	data_delete(idx);
	entry_on_delete(idx);
	sel = -1;
	app_data_changed();
	menu_update_checks();
}
