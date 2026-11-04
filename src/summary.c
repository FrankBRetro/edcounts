/*
 * EdCounts - Summary window with three tabs:
 *   By Category : count, spent, income, budget and share
 *   By Item     : what each item costs in total and on average
 *   By Month    : spent, income and net per month
 * Double-click a row to open the ledger filtered to it.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "edcounts.h"

typedef struct {
	char  name[ITEMLEN + 1];
	short cat;
	short income;
	long  count, spent, inc, budget, key;
} SROW;

static WIN  *sw;
static int   mode;
static SROW *rows;
static int   nrows, rows_cap;
static long  grand_spent;

static const char *tabs[3] = { "By Category", "By Item", "By Month" };

static int ensure_rows(int n)
{
	if (n > rows_cap) {
		SROW *r = realloc(rows, (n + 16) * sizeof(SROW));
		if (!r)
			return 0;
		rows = r;
		rows_cap = n + 16;
	}
	return 1;
}

static int icmp(const char *a, const char *b)
{
	while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b))
		a++, b++;
	return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int cmp_item_idx(const void *a, const void *b)
{
	const TRANS *x = &trans[*(const int *)a], *y = &trans[*(const int *)b];
	int r = (x->flags & TF_INCOME) - (y->flags & TF_INCOME);
	return r ? r : icmp(x->item, y->item);
}

static int cmp_rows_total(const void *a, const void *b)
{
	const SROW *x = a, *y = b;
	long tx = x->spent + x->inc, ty = y->spent + y->inc;
	return (ty > tx) - (ty < tx);
}

static void build(void)
{
	int i;
	long from, to;
	nrows = 0;
	grand_spent = 0;
	for (i = 0; i < nview; i++)
		if (!(trans[view[i]].flags & TF_INCOME))
			grand_spent += trans[view[i]].amount;

	if (mode == 0) {
		long sp[MAXCATS], in[MAXCATS];
		int months;
		view_cat_totals(sp, in);
		from = filt.from;
		to = filt.to;
		if (!from || !to) {
			for (i = 0; i < nview; i++) {
				long d = trans[view[i]].date;
				if (!filt.from && (!from || d < from)) from = d;
				if (!filt.to && (!to || d > to)) to = d;
			}
		}
		months = (from && to) ? months_spanned(from, to) : 1;
		if (!ensure_rows(ncats))
			return;
		for (i = 0; i < ncats; i++) {
			int k;
			long cnt = 0;
			if (!sp[i] && !in[i])
				continue;
			for (k = 0; k < nview; k++)
				if (trans[view[k]].cat == i)
					cnt++;
			memset(&rows[nrows], 0, sizeof(SROW));
			str_copy(rows[nrows].name, cats[i].name, ITEMLEN);
			rows[nrows].cat = (short)i;
			rows[nrows].count = cnt;
			rows[nrows].spent = sp[i];
			rows[nrows].inc = in[i];
			rows[nrows].budget = cats[i].budget * months;
			nrows++;
		}
		qsort(rows, nrows, sizeof(SROW), cmp_rows_total);
	} else if (mode == 1) {
		int *idx = malloc((nview + 1) * sizeof(int));
		if (!idx || !ensure_rows(nview + 1)) {
			free(idx);
			return;
		}
		memcpy(idx, view, nview * sizeof(int));
		qsort(idx, nview, sizeof(int), cmp_item_idx);
		for (i = 0; i < nview; i++) {
			TRANS *t = &trans[idx[i]];
			SROW *r;
			if (i == 0 || cmp_item_idx(&idx[i - 1], &idx[i]) != 0) {
				r = &rows[nrows++];
				memset(r, 0, sizeof(SROW));
				str_copy(r->name, t->item[0] ? t->item : "(no item)", ITEMLEN);
				r->cat = t->cat;
				r->income = (t->flags & TF_INCOME) != 0;
			}
			r = &rows[nrows - 1];
			r->count++;
			if (t->flags & TF_INCOME)
				r->inc += t->amount;
			else
				r->spent += t->amount;
		}
		free(idx);
		qsort(rows, nrows, sizeof(SROW), cmp_rows_total);
	} else {
		long first = 0, last = 0;
		int nm;
		for (i = 0; i < nview; i++) {
			long d = trans[view[i]].date;
			if (!first || d < first) first = d;
			if (!last || d > last) last = d;
		}
		if (!first)
			return;
		nm = months_spanned(first, last);
		if (!ensure_rows(nm))
			return;
		for (i = 0; i < nm; i++) {
			long m = month_add(month_first(first), nm - 1 - i);   /* newest first */
			memset(&rows[i], 0, sizeof(SROW));
			sprintf(rows[i].name, "%s %ld", month_name((int)((m / 100) % 100)), m / 10000);
			rows[i].key = m;
		}
		nrows = nm;
		for (i = 0; i < nview; i++) {
			TRANS *t = &trans[view[i]];
			int r = nm - months_spanned(month_first(first), t->date);
			if (r < 0 || r >= nm)
				continue;
			rows[r].count++;
			if (t->flags & TF_INCOME)
				rows[r].inc += t->amount;
			else
				rows[r].spent += t->amount;
		}
	}
}

static short tab_h(void)
{
	return ch + 8;
}

static void draw_tabs(const GRECT *work)
{
	short x = work->g_x + 4, i, y = work->g_y + 3, tw;
	GRECT r;
	r.g_x = work->g_x;
	r.g_y = work->g_y;
	r.g_w = work->g_w;
	r.g_h = tab_h();
	vdi_header_fill(&r);
	for (i = 0; i < 3; i++) {
		tw = (short)(strlen(tabs[i]) + 2) * cw;
		r.g_x = x;
		r.g_y = y;
		r.g_w = tw;
		r.g_h = tab_h() - 3;
		if (i == mode) {
			vdi_fill(&r, 0);
			vdi_line(x, y, x + tw - 1, y, col_text());
			vdi_line(x, y, x, y + r.g_h, col_text());
			vdi_line(x + tw - 1, y, x + tw - 1, y + r.g_h, col_text());
			vdi_bold(1);
		} else {
			vdi_frame(x, y + 2, tw, r.g_h - 2, col_grid());
		}
		vdi_text(x + cw, y + 3, tabs[i], col_text());
		vdi_bold(0);
		x += tw + 2;
	}
	vdi_line(work->g_x, work->g_y + tab_h() - 1, work->g_x + work->g_w - 1,
	         work->g_y + tab_h() - 1, col_text());
}

static void summary_draw(WIN *w, const GRECT *work, const GRECT *clip)
{
	short right = work->g_x + work->g_w - 6, c1, c2, c3, c4, x0 = work->g_x + 6;
	short hy = work->g_y + tab_h() + 2, y;
	long i;
	char a[24], b[24], c[24], d[24];
	(void)clip;

	vdi_fill(work, 0);
	draw_tabs(work);

	/* column right edges */
	c4 = right;
	c3 = c4 - 13 * cw;
	c2 = c3 - 13 * cw;
	c1 = c2 - 12 * cw;

	vdi_bold(1);
	switch (mode) {
	case 0:
		vdi_text(x0, hy, "Category", col_text());
		vdi_text_right(c1, hy, "Entries", col_text());
		vdi_text_right(c2, hy, "Spent", col_text());
		vdi_text_right(c3, hy, "Budget", col_text());
		vdi_text_right(c4, hy, "Share/In", col_text());
		break;
	case 1:
		vdi_text(x0, hy, "Item", col_text());
		vdi_text_right(c1, hy, "Times", col_text());
		vdi_text_right(c2, hy, "Total", col_text());
		vdi_text_right(c3, hy, "Average", col_text());
		vdi_text_right(c4, hy, "Category", col_text());
		break;
	case 2:
		vdi_text(x0, hy, "Month", col_text());
		vdi_text_right(c1, hy, "Entries", col_text());
		vdi_text_right(c2, hy, "Spent", col_text());
		vdi_text_right(c3, hy, "Income", col_text());
		vdi_text_right(c4, hy, "Net", col_text());
		break;
	}
	vdi_bold(0);
	vdi_line(work->g_x, work->g_y + w->header_h - 1, work->g_x + work->g_w - 1,
	         work->g_y + w->header_h - 1, col_grid());

	for (i = w->top_line; i < nrows; i++) {
		SROW *r = &rows[i];
		short tc = col_text();
		y = work->g_y + w->header_h + (short)(i - w->top_line) * w->line_h + 1;
		if (y + ch > work->g_y + work->g_h)
			break;
		switch (mode) {
		case 0:
			vdi_swatch(x0, y + 1, 2 * cw, ch - 2, cats[r->cat].hue);
			vdi_text_fit(x0 + 3 * cw, y, c1 - x0 - 10 * cw, r->name, tc);
			sprintf(a, "%ld", r->count);
			vdi_text_right(c1, y, a, tc);
			fmt_money(r->spent, b);
			vdi_text_right(c2, y, b, r->budget && r->spent > r->budget ? col_alert() : tc);
			if (r->budget)
				fmt_money(r->budget, c);
			else
				strcpy(c, "-");
			vdi_text_right(c3, y, c, col_grid());
			if (r->inc) {
				d[0] = '+';
				fmt_money(r->inc, d + 1);
				vdi_text_right(c4, y, d, col_income());
			} else {
				sprintf(d, "%ld%%", grand_spent ? (r->spent * 100L + grand_spent / 2) / grand_spent : 0L);
				vdi_text_right(c4, y, d, tc);
			}
			break;
		case 1:
			vdi_text_fit(x0, y, c1 - x0 - 7 * cw, r->name, tc);
			sprintf(a, "%ld", r->count);
			vdi_text_right(c1, y, a, tc);
			fmt_money(r->spent + r->inc, b);
			vdi_text_right(c2, y, b, r->income ? col_income() : tc);
			fmt_money((r->spent + r->inc) / (r->count ? r->count : 1), c);
			vdi_text_right(c3, y, c, col_grid());
			str_copy(d, cats[r->cat].name, 12);
			vdi_text_right(c4, y, d, col_grid());
			break;
		case 2:
			vdi_text(x0, y, r->name, tc);
			sprintf(a, "%ld", r->count);
			vdi_text_right(c1, y, a, tc);
			fmt_money(r->spent, b);
			vdi_text_right(c2, y, b, tc);
			fmt_money(r->inc, c);
			vdi_text_right(c3, y, c, col_income());
			fmt_money(r->inc - r->spent, d);
			vdi_text_right(c4, y, d, r->inc - r->spent < 0 ? col_alert() : tc);
			break;
		}
	}
	if (!nrows)
		vdi_text(x0, work->g_y + w->header_h + ch, "Nothing in this period.", col_grid());
}

static void summary_refresh(WIN *w)
{
	char f[90];
	build();
	f[0] = ' ';
	filter_describe(f + 1);
	win_set_info(w, f);
	win_set_lines(w, nrows);
}

static void summary_click(WIN *w, short mx, short my, short clicks, short ks)
{
	GRECT work;
	long row;
	(void)ks;
	win_work(w, &work);
	if (my < work.g_y + tab_h()) {
		short x = work.g_x + 4, i;
		for (i = 0; i < 3; i++) {
			short tw = (short)(strlen(tabs[i]) + 2) * cw;
			if (mx >= x && mx < x + tw && i != mode) {
				mode = i;
				w->top_line = 0;
				summary_refresh(w);
				win_redraw_work(w);
				return;
			}
			x += tw + 2;
		}
		return;
	}
	if (clicks < 2 || my < work.g_y + w->header_h)
		return;
	row = w->top_line + (my - work.g_y - w->header_h) / w->line_h;
	if (row < 0 || row >= nrows)
		return;
	if (mode == 0)
		filt.cat = rows[row].cat;
	else if (mode == 1)
		str_copy(filt.text, rows[row].name, ITEMLEN);
	else {
		filt.from = rows[row].key;
		filt.to = month_last(rows[row].key);
		filt.preset = PERIOD_CUSTOM;
	}
	app_data_changed();
	ledger_open();
}

static int summary_key(WIN *w, short kr, short ks)
{
	int scan = (kr >> 8) & 0xff;
	(void)ks;
	if (scan == 0x0f) {                 /* Tab cycles the tabs */
		mode = (mode + 1) % 3;
		w->top_line = 0;
		summary_refresh(w);
		win_redraw_work(w);
		return 1;
	}
	if (scan == 0x48) {
		win_scroll_to(w, w->top_line - 1);
		return 1;
	}
	if (scan == 0x50) {
		win_scroll_to(w, w->top_line + 1);
		return 1;
	}
	return 0;
}

static void summary_destroy(WIN *w)
{
	(void)w;
	sw = NULL;
}

void summary_open(void)
{
	short ww, wh;
	if (win_bring(WT_SUMMARY))
		return;
	ww = (short)(cw * 72);
	wh = (short)((ch + 2) * 16 + 2 * ch + 12);
	if (ww > desk.g_w - 40)
		ww = desk.g_w - 40;
	if (wh > desk.g_h - 50)
		wh = desk.g_h - 50;
	sw = win_create(WT_SUMMARY, NAME | CLOSER | FULLER | MOVER | INFO | SIZER |
	                UPARROW | DNARROW | VSLIDE, " Summary ", ww, wh);
	if (!sw)
		return;
	sw->icon = IC_SUMMARY;
	sw->line_h = ch + 2;
	sw->header_h = tab_h() + ch + 5;
	sw->draw = summary_draw;
	sw->click = summary_click;
	sw->key = summary_key;
	sw->refresh = summary_refresh;
	sw->destroy = summary_destroy;
	summary_refresh(sw);
	win_open(sw, NULL);
	summary_refresh(sw);
}
