/*
 * EdCounts - graph windows.
 *   Pie chart      : share of spending per category
 *   Category bars  : spending per category against budget
 *   Monthly trend  : stacked monthly spending with an income line
 * Every graph follows the current filter, rescales with its window,
 * and double-clicking a category or month opens the matching ledger.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "edcounts.h"

#define MAXHIT   64
#define MAXMON   24

typedef struct {
	GRECT r;
	short kind;          /* 1 = category, 2 = month */
	long  val;
} HIT;

typedef struct {
	HIT  hit[MAXHIT];
	int  nhit;
} GDATA;

static long spent[MAXCATS], income[MAXCATS];
static int  order[MAXCATS], norder;

static void add_hit(GDATA *g, short x, short y, short w, short h, short kind, long val)
{
	if (g->nhit >= MAXHIT)
		return;
	g->hit[g->nhit].r.g_x = x;
	g->hit[g->nhit].r.g_y = y;
	g->hit[g->nhit].r.g_w = w;
	g->hit[g->nhit].r.g_h = h;
	g->hit[g->nhit].kind = kind;
	g->hit[g->nhit].val = val;
	g->nhit++;
}

static int cmp_spent(const void *a, const void *b)
{
	long x = spent[*(const int *)a], y = spent[*(const int *)b];
	return (y > x) - (y < x);
}

/* categories with spending, biggest first */
static long gather(int include_budgeted)
{
	long total = 0;
	int i;
	view_cat_totals(spent, income);
	norder = 0;
	for (i = 0; i < ncats; i++) {
		total += spent[i];
		if (spent[i] > 0 || (include_budgeted && cats[i].budget > 0 && !income[i]))
			order[norder++] = i;
	}
	qsort(order, norder, sizeof(int), cmp_spent);
	return total;
}

static void set_fill(int hue)
{
	short in, st, co;
	hue_fill(hue, &in, &st, &co);
	vswr_mode(vdi_h, MD_REPLACE);
	vsf_interior(vdi_h, in);
	vsf_style(vdi_h, st);
	vsf_color(vdi_h, co);
}

static void filled_box(short x, short y, short w, short h, int hue)
{
	short pxy[4];
	if (w <= 0 || h <= 0)
		return;
	set_fill(hue);
	vsf_perimeter(vdi_h, 0);
	pxy[0] = x;
	pxy[1] = y;
	pxy[2] = x + w - 1;
	pxy[3] = y + h - 1;
	vr_recfl(vdi_h, pxy);
	vdi_frame(x, y, w, h, 1);
}

static void centre_text(short cx, short y, const char *s, short colour)
{
	vdi_text(cx - (short)strlen(s) * cw / 2, y, s, colour);
}

static void empty_message(const GRECT *a, const char *s)
{
	centre_text(a->g_x + a->g_w / 2, a->g_y + a->g_h / 2 - ch / 2, s, col_grid());
}

/* period covered by the view, for budgets and the trend chart */
static void view_period(long *from, long *to)
{
	int i;
	*from = filt.from;
	*to = filt.to;
	if (*from && *to)
		return;
	for (i = 0; i < nview; i++) {
		long d = trans[view[i]].date;
		if (!filt.from && (!*from || d < *from))
			*from = d;
		if (!filt.to && (!*to || d > *to))
			*to = d;
	}
	if (!*from)
		*from = month_first(today());
	if (!*to)
		*to = today();
}

/* ------------------------------------------------------------------ */
/* Pie chart                                                           */
/* ------------------------------------------------------------------ */

static void pie_slice(short x, short y, short rx, short ry, int a0, int a1)
{
	/* a0 < a1, both may be outside 0..3600 */
	while (a0 < 0) {
		a0 += 3600;
		a1 += 3600;
	}
	if (a1 > 3600) {
		v_ellpie(vdi_h, x, y, rx, ry, (short)a0, 3600);
		v_ellpie(vdi_h, x, y, rx, ry, 0, (short)(a1 - 3600));
	} else
		v_ellpie(vdi_h, x, y, rx, ry, (short)a0, (short)a1);
}

static void draw_pie(WIN *w, const GRECT *work)
{
	GDATA *g = w->data;
	long total = gather(0);
	GRECT pa, la;
	short cx, cy, rx, ry, lw, rowh, maxrx, i, cols;
	int a, legend_right;
	char buf[48], m[24];

	if (!total) {
		empty_message(work, "No spending in this period.");
		return;
	}
	lw = (CATLEN + 22) * cw;
	legend_right = work->g_w > lw + 8 * ch;
	rowh = ch + 4;
	cols = legend_right ? 1 : work->g_w / (30 * cw);
	if (cols < 1)
		cols = 1;
	if (cols > 3)
		cols = 3;
	if (legend_right) {
		pa = *work;
		pa.g_w -= lw;
		la.g_x = work->g_x + pa.g_w;
		la.g_y = work->g_y + ch;
		la.g_w = lw;
		la.g_h = work->g_h - ch;
	} else {
		short lh = (short)((norder + cols - 1) / cols) * rowh + ch;
		if (lh > work->g_h / 2)
			lh = work->g_h / 2;
		pa = *work;
		pa.g_h -= lh;
		la.g_x = work->g_x;
		la.g_y = work->g_y + pa.g_h;
		la.g_w = work->g_w;
		la.g_h = lh;
	}

	/* fit the ellipse so it looks round whatever the pixel aspect */
	maxrx = pa.g_w / 2 - 3 * cw;
	rx = (short)((long)(pa.g_h / 2 - ch - 4) * pix_h / pix_w);
	if (rx > maxrx)
		rx = maxrx;
	if (rx < 8)
		rx = 8;
	ry = (short)((long)rx * pix_w / pix_h);
	cx = pa.g_x + pa.g_w / 2;
	cy = pa.g_y + pa.g_h / 2;

	vsf_perimeter(vdi_h, 1);
	if (ncolours >= 16) {
		vswr_mode(vdi_h, MD_REPLACE);
		vsf_interior(vdi_h, FIS_SOLID);
		vsf_color(vdi_h, col_grid());
		v_ellipse(vdi_h, cx + 4, cy + 4, rx, ry);
	}
	vsf_interior(vdi_h, FIS_SOLID);
	vsf_color(vdi_h, 0);
	v_ellipse(vdi_h, cx, cy, rx, ry);

	a = 900;                        /* start at twelve o'clock, go clockwise */
	for (i = 0; i < norder; i++) {
		int c = order[i];
		int span = (int)((spent[c] * 3600L + total / 2) / total);
		if (i == norder - 1)
			span = a - (900 - 3600);
		if (span >= 3) {
			set_fill(cats[c].hue);
			vsf_perimeter(vdi_h, 1);
			pie_slice(cx, cy, rx, ry, a - span, a);
		}
		/* percentage label outside the slice */
		if (span >= 180) {
			double mid = (a - span / 2) * 3.14159265 / 1800.0;
			short lx = cx + (short)((rx + 2 * cw) * cos(mid));
			short ly = cy - (short)((ry + ch) * sin(mid)) - ch / 2;
			sprintf(buf, "%ld%%", (spent[c] * 100L + total / 2) / total);
			centre_text(lx, ly, buf, col_text());
		}
		a -= span;
	}
	/* outline the whole pie */
	vswr_mode(vdi_h, MD_REPLACE);
	vsf_interior(vdi_h, FIS_HOLLOW);
	vsf_color(vdi_h, 1);
	vsf_perimeter(vdi_h, 1);
	v_ellipse(vdi_h, cx, cy, rx, ry);

	/* legend */
	g->nhit = 0;
	{
		short colw = la.g_w / cols;
		short y0 = la.g_y + 2;
		for (i = 0; i < norder; i++) {
			int c = order[i];
			short x = la.g_x + 4 + (i % cols) * colw;
			short y = y0 + (i / cols) * rowh;
			if (y + rowh > la.g_y + la.g_h)
				break;
			vdi_swatch(x, y + 1, 2 * cw, ch, cats[c].hue);
			fmt_money(spent[c], m);
			sprintf(buf, "%s %3ld%%", m, (spent[c] * 100L + total / 2) / total);
			vdi_text_fit(x + 3 * cw, y + 1,
			             colw - 6 * cw - (short)strlen(buf) * cw, cats[c].name, col_text());
			vdi_text_right(x + colw - 2 * cw, y + 1, buf, col_text());
			add_hit(g, x, y, colw - cw, rowh, 1, c);
		}
	}
	fmt_money(total, m);
	sprintf(buf, "Total spent %s", m);
	vdi_bold(1);
	vdi_text(work->g_x + 6, work->g_y + 2, buf, col_text());
	vdi_bold(0);
}

/* ------------------------------------------------------------------ */
/* Category bars                                                       */
/* ------------------------------------------------------------------ */

static void draw_bars(WIN *w, const GRECT *work)
{
	GDATA *g = w->data;
	long total = gather(1), max = 0, from, to;
	int months, i, shown;
	short lx, bx, bw, ax, rowh, y, top;
	char buf[64], m[24];

	if (!norder) {
		empty_message(work, "Nothing to show for this period.");
		return;
	}
	view_period(&from, &to);
	months = months_spanned(from, to);
	if (months < 1)
		months = 1;
	for (i = 0; i < norder; i++) {
		int c = order[i];
		if (spent[c] > max)
			max = spent[c];
		if (cats[c].budget * months > max)
			max = cats[c].budget * months;
	}
	if (max <= 0)
		max = 1;

	top = work->g_y + ch + 8;
	lx = work->g_x + 6;
	bx = lx + (CATLEN - 1) * cw;
	ax = work->g_x + work->g_w - 6;
	bw = ax - 13 * cw - bx;
	if (bw < 20)
		bw = 20;
	rowh = (work->g_h - (ch + 8) - (ch + 6)) / norder;
	if (rowh > 2 * ch + 4)
		rowh = 2 * ch + 4;
	if (rowh < ch + 2)
		rowh = ch + 2;

	g->nhit = 0;
	shown = 0;
	for (i = 0; i < norder; i++) {
		int c = order[i];
		long budget = cats[c].budget * months;
		short len = (short)(spent[c] * bw / max);
		short by, bh = rowh - 4;
		y = top + i * rowh;
		if (y + rowh > work->g_y + work->g_h - ch - 4)
			break;
		shown++;
		by = y + 2;
		vdi_text_fit(lx, y + (rowh - ch) / 2, (CATLEN - 2) * cw, cats[c].name, col_text());
		vdi_line(bx - 1, y, bx - 1, y + rowh - 1, col_grid());
		if (len > 0)
			filled_box(bx, by, len, bh, cats[c].hue);
		if (budget > 0) {
			short mx = bx + (short)(budget * bw / max);
			vdi_line(mx, y, mx, y + rowh - 1, col_alert());
			vdi_line(mx + 1, y, mx + 1, y + rowh - 1, col_alert());
		}
		fmt_money(spent[c], m);
		if (budget > 0 && spent[c] > budget) {
			strcat(m, "!");
			vdi_bold(1);
			vdi_text_right(ax, y + (rowh - ch) / 2, m, col_alert());
			vdi_bold(0);
		} else
			vdi_text_right(ax, y + (rowh - ch) / 2, m, col_text());
		add_hit(g, work->g_x, y, work->g_w, rowh, 1, c);
	}
	fmt_money(total, m);
	sprintf(buf, "Spent %s over %d month%s", m, months, months == 1 ? "" : "s");
	vdi_bold(1);
	vdi_text(lx, work->g_y + 3, buf, col_text());
	vdi_bold(0);
	y = work->g_y + work->g_h - ch - 3;
	vdi_line(lx, y + ch / 2, lx + cw, y + ch / 2, col_alert());
	vdi_line(lx + cw / 2, y, lx + cw / 2, y + ch - 1, col_alert());
	sprintf(buf, "= budget for the period%s", shown < norder ? "  (enlarge to see all)" : "");
	vdi_text(lx + 2 * cw, y, buf, col_grid());
}

/* ------------------------------------------------------------------ */
/* Monthly trend                                                       */
/* ------------------------------------------------------------------ */

static long mon_cat[MAXMON][MAXCATS];
static long mon_inc[MAXMON];

static long nice_step(long v)
{
	long p = 1, s;
	while (p * 10 <= v)
		p *= 10;
	s = p;
	if (v / s > 5)
		s = p * 2;
	if (v / s > 5)
		s = p * 5;
	if (v / s > 5)
		s = p * 10;
	return s < 1 ? 1 : s;
}

static void draw_trend(WIN *w, const GRECT *work)
{
	GDATA *g = w->data;
	long from, to, ymax = 0, step, v, first;
	int nm, i, k, c, every, any_inc;
	short px, py, pw, ph, colw, barw, x, y, lh, legend_rows, per_row;
	short pl[2 * MAXMON];
	char buf[32];

	gather(0);
	if (!nview) {
		empty_message(work, "No entries in this period.");
		return;
	}
	view_period(&from, &to);
	nm = months_spanned(from, to);
	if (nm > MAXMON) {
		from = month_add(to, -(MAXMON - 1));
		nm = MAXMON;
	}
	if (nm < 1)
		nm = 1;
	first = month_first(from);
	memset(mon_cat, 0, sizeof(mon_cat));
	memset(mon_inc, 0, sizeof(mon_inc));
	for (i = 0; i < nview; i++) {
		TRANS *t = &trans[view[i]];
		int mi = months_spanned(first, t->date) - 1;
		if (mi < 0 || mi >= nm)
			continue;
		if (t->flags & TF_INCOME)
			mon_inc[mi] += t->amount;
		else
			mon_cat[mi][t->cat] += t->amount;
	}
	for (i = 0; i < nm; i++) {
		long s = 0;
		for (c = 0; c < ncats; c++)
			s += mon_cat[i][c];
		if (s > ymax)
			ymax = s;
		if (filt.show_inc && mon_inc[i] > ymax)
			ymax = mon_inc[i];
	}
	if (ymax <= 0)
		ymax = 100;
	step = nice_step(ymax);
	ymax = ((ymax + step - 1) / step) * step;

	/* legend size */
	per_row = (work->g_w - 8) / ((CATLEN - 2) * cw);
	if (per_row < 1)
		per_row = 1;
	legend_rows = (norder + 1 + per_row - 1) / per_row;
	lh = legend_rows * (ch + 3) + 4;
	if (lh > work->g_h / 3)
		lh = work->g_h / 3;

	px = work->g_x + 8 * cw;
	py = work->g_y + ch;
	pw = work->g_w - 8 * cw - 2 * cw;
	ph = work->g_h - ch - 2 * ch - 6 - lh;
	if (pw < 40 || ph < 30) {
		empty_message(work, "Window too small.");
		return;
	}
	while (ymax / step > 1 && (ymax / step) * (ch + 4) > ph) {
		step *= 2;
		ymax = ((ymax + step - 1) / step) * step;
	}
	for (i = 0, any_inc = 0; i < nm; i++)
		if (mon_inc[i])
			any_inc = 1;
	if (!filt.show_inc)
		any_inc = 0;

	/* grid and y labels */
	vsl_type(vdi_h, 3);
	for (v = 0; v <= ymax; v += step) {
		y = py + ph - (short)(v * ph / ymax);
		vsl_color(vdi_h, col_grid());
		{
			short l[4];
			l[0] = px;
			l[1] = y;
			l[2] = px + pw;
			l[3] = y;
			v_pline(vdi_h, 2, l);
		}
		fmt_money_short(v, buf);
		vdi_text_right(px - cw / 2, y - ch / 2, buf, col_text());
	}
	vsl_type(vdi_h, 1);
	vdi_line(px, py, px, py + ph, col_text());
	vdi_line(px, py + ph, px + pw, py + ph, col_text());

	colw = pw / nm;
	barw = colw * 2 / 3;
	if (barw < 2)
		barw = 2;
	every = 1;
	while (colw * every < 4 * cw)
		every++;
	g->nhit = 0;

	for (i = 0; i < nm; i++) {
		long mdate = month_add(first, i), acc = 0;
		x = px + i * colw + (colw - barw) / 2;
		/* stacked: biggest categories at the bottom */
		for (k = 0; k < norder; k++) {
			short y0, y1;
			c = order[k];
			if (!mon_cat[i][c])
				continue;
			y0 = py + ph - (short)(acc * ph / ymax);
			acc += mon_cat[i][c];
			y1 = py + ph - (short)(acc * ph / ymax);
			filled_box(x, y1, barw, y0 - y1 + 1, cats[c].hue);
		}
		pl[i * 2] = px + i * colw + colw / 2;
		pl[i * 2 + 1] = py + ph - (short)(mon_inc[i] * ph / ymax);
		if (i % every == 0) {
			int mo = (int)((mdate / 100) % 100);
			centre_text(px + i * colw + colw / 2, py + ph + 3, month_name(mo), col_text());
			int to_jan = (13 - (int)((first / 100) % 100)) % 12;
			if (mo == 1 || (i == 0 && (to_jan >= 3 * every || to_jan >= nm))) {
				sprintf(buf, "%ld", mdate / 10000);
				centre_text(px + i * colw + colw / 2, py + ph + 3 + ch, buf, col_grid());
			}
		}
		add_hit(g, px + i * colw, py, colw, ph, 2, mdate);
	}

	/* income line */
	{
		if (any_inc) {
			vswr_mode(vdi_h, MD_REPLACE);
			vsl_color(vdi_h, col_income());
			vsl_width(vdi_h, 3);
			if (nm > 1)
				v_pline(vdi_h, (short)nm, pl);
			vsl_width(vdi_h, 1);
			for (i = 0; i < nm; i++) {
				GRECT r;
				r.g_x = pl[i * 2] - 2;
				r.g_y = pl[i * 2 + 1] - 2;
				r.g_w = 5;
				r.g_h = 5;
				vdi_fill(&r, col_income());
				vdi_frame(r.g_x, r.g_y, 5, 5, 1);
			}
		}
	}

	/* legend */
	y = work->g_y + work->g_h - lh + 2;
	for (k = 0; k <= norder; k++) {
		short lx = work->g_x + 6 + (k % per_row) * (CATLEN - 2) * cw;
		short ly = y + (k / per_row) * (ch + 3);
		if (ly + ch > work->g_y + work->g_h)
			break;
		if (k == norder) {
			if (!any_inc)
				break;
			vdi_line(lx, ly + ch / 2, lx + 2 * cw, ly + ch / 2, col_income());
			vdi_line(lx, ly + ch / 2 + 1, lx + 2 * cw, ly + ch / 2 + 1, col_income());
			vdi_text(lx + 3 * cw, ly, "Income", col_text());
		} else {
			vdi_swatch(lx, ly + 1, 2 * cw, ch - 1, cats[order[k]].hue);
			vdi_text_fit(lx + 3 * cw, ly, (CATLEN - 6) * cw, cats[order[k]].name, col_text());
		}
	}
}

/* ------------------------------------------------------------------ */
/* Window plumbing                                                     */
/* ------------------------------------------------------------------ */

static void graph_draw(WIN *w, const GRECT *work, const GRECT *clip)
{
	(void)clip;
	vdi_fill(work, 0);
	vst_effects(vdi_h, 0);
	switch (w->type) {
	case WT_PIE:   draw_pie(w, work);   break;
	case WT_BARS:  draw_bars(w, work);  break;
	case WT_TREND: draw_trend(w, work); break;
	}
}

static void graph_click(WIN *w, short mx, short my, short clicks, short ks)
{
	GDATA *g = w->data;
	int i;
	(void)ks;
	if (clicks < 2)
		return;
	for (i = 0; i < g->nhit; i++) {
		GRECT *r = &g->hit[i].r;
		if (mx >= r->g_x && mx < r->g_x + r->g_w && my >= r->g_y && my < r->g_y + r->g_h) {
			if (g->hit[i].kind == 1)
				filt.cat = (short)g->hit[i].val;
			else {
				filt.from = g->hit[i].val;
				filt.to = month_last(g->hit[i].val);
				filt.preset = PERIOD_CUSTOM;
			}
			app_data_changed();
			ledger_open();
			return;
		}
	}
}

static void graph_refresh(WIN *w)
{
	char f[90];
	f[0] = ' ';
	filter_describe(f + 1);
	win_set_info(w, f);
}

static void graph_destroy(WIN *w)
{
	free(w->data);
	w->data = NULL;
}

void graph_open(int type)
{
	static const char *titles[] = { " Pie Chart ", " Category Bars ", " Monthly Trend " };
	static const int icons[] = { IC_PIE, IC_BARS, IC_TREND };
	int k = type == WT_PIE ? 0 : type == WT_BARS ? 1 : 2;
	short ww, wh;
	WIN *w;

	if (win_bring(type))
		return;
	ww = (short)(cw * (type == WT_TREND ? 64 : 58));
	wh = (short)(ch * 22);
	if (ww > desk.g_w - 40)
		ww = desk.g_w - 40;
	if (wh > desk.g_h - 50)
		wh = desk.g_h - 50;
	w = win_create(type, NAME | CLOSER | FULLER | MOVER | INFO | SIZER, titles[k], ww, wh);
	if (!w)
		return;
	w->data = calloc(1, sizeof(GDATA));
	if (!w->data) {
		win_close(w);
		return;
	}
	w->icon = (short)icons[k];
	w->draw = graph_draw;
	w->click = graph_click;
	w->refresh = graph_refresh;
	w->destroy = graph_destroy;
	graph_refresh(w);
	win_open(w, NULL);
}
