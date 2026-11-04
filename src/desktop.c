/*
 * EdCounts - its own desktop with icons for common functions.
 * Icons are drawn procedurally at start-up into 32x32 bitmaps, and
 * the mask is computed by flood-filling the outside, so each icon
 * gets a clean white silhouette with a coloured foreground.
 * Double-click an icon to use it; drag it to move it.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <string.h>
#include <math.h>
#include "edcounts.h"

#define IW 32
#define IH 32
#define OBW 72
#define OBH 42

static short   idata[IC_COUNT][IH * 2];
static short   imask[IC_COUNT][IH * 2];
static ICONBLK iblk[IC_COUNT];
static OBJECT  dtree[IC_COUNT + 1];
static OBJECT  wicon[2];               /* tree for iconified windows */
static int     installed;

static const char *labels[IC_COUNT] = {
	"New Entry", "Ledger", "Categories", "Pie Chart", "Bar Chart",
	"Trend", "Summary", "Filter", "Save", "Open"
};
static const int cmds[IC_COUNT] = {
	CMD_ENTRY, CMD_LEDGER, CMD_CATS, CMD_PIE, CMD_BARS,
	CMD_TREND, CMD_SUMMARY, CMD_FILTER, CMD_SAVE, CMD_OPEN
};
/* foreground colours on 16-colour and 4-colour screens */
static const short fg16[IC_COUNT] = { 4, 2, 7, 3, 4, 2, 1, 7, 4, 3 };
static const short fg4[IC_COUNT]  = { 2, 1, 3, 3, 2, 2, 1, 3, 1, 3 };

/* ------------------------------------------------------------------ */
/* 32x32 bitmap drawing                                                */
/* ------------------------------------------------------------------ */

static short *bm;

static void pset(int x, int y)
{
	if (x >= 0 && x < IW && y >= 0 && y < IH)
		bm[y * 2 + (x >> 4)] |= (short)(0x8000U >> (x & 15));
}

static void pclr(int x, int y)
{
	if (x >= 0 && x < IW && y >= 0 && y < IH)
		bm[y * 2 + (x >> 4)] &= (short)~(0x8000U >> (x & 15));
}

static int pget(short *b, int x, int y)
{
	return (b[y * 2 + (x >> 4)] & (short)(0x8000U >> (x & 15))) != 0;
}

static void line(int x0, int y0, int x1, int y1)
{
	int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
	int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
	int err = dx + dy, e2;
	for (;;) {
		pset(x0, y0);
		if (x0 == x1 && y0 == y1)
			break;
		e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
}

static void frame(int x0, int y0, int x1, int y1)
{
	line(x0, y0, x1, y0);
	line(x1, y0, x1, y1);
	line(x1, y1, x0, y1);
	line(x0, y1, x0, y0);
}

static void box(int x0, int y0, int x1, int y1)
{
	int x, y;
	for (y = y0; y <= y1; y++)
		for (x = x0; x <= x1; x++)
			pset(x, y);
}

static void checker(int x0, int y0, int x1, int y1)
{
	int x, y;
	for (y = y0; y <= y1; y++)
		for (x = x0; x <= x1; x++)
			if ((x + y) & 1)
				pset(x, y);
}

static void circle(int cx, int cy, int r)
{
	int x, y;
	for (y = -r - 1; y <= r + 1; y++)
		for (x = -r - 1; x <= r + 1; x++) {
			int d = x * x + y * y;
			if (d <= r * r + r && d >= r * r - r)
				pset(cx + x, cy + y);
		}
}

/* fill sector a0..a1 (degrees, counter-clockwise from 3 o'clock) */
static void sector(int cx, int cy, int r, double a0, double a1, int pattern)
{
	int x, y;
	for (y = -r; y <= r; y++)
		for (x = -r; x <= r; x++) {
			double a;
			if (x * x + y * y > r * r)
				continue;
			a = atan2((double)-y, (double)x) * 180.0 / 3.14159265;
			if (a < 0)
				a += 360.0;
			if (a >= a0 && a < a1 && (pattern == 0 || ((x + y) & 1)))
				pset(cx + x, cy + y);
		}
}

/* mask = everything not reachable from the border through clear pixels */
static void make_mask(short *data, short *mask)
{
	static unsigned char out[IH][IW];
	int x, y, changed = 1;
	memset(out, 0, sizeof(out));
	for (y = 0; y < IH; y++)
		for (x = 0; x < IW; x++)
			if ((x == 0 || y == 0 || x == IW - 1 || y == IH - 1) && !pget(data, x, y))
				out[y][x] = 1;
	while (changed) {
		changed = 0;
		for (y = 1; y < IH - 1; y++)
			for (x = 1; x < IW - 1; x++)
				if (!out[y][x] && !pget(data, x, y) &&
				    (out[y - 1][x] || out[y + 1][x] || out[y][x - 1] || out[y][x + 1])) {
					out[y][x] = 1;
					changed = 1;
				}
	}
	bm = mask;
	memset(mask, 0, IH * 2 * sizeof(short));
	for (y = 0; y < IH; y++)
		for (x = 0; x < IW; x++)
			if (!out[y][x])
				pset(x, y);
}

static void draw_icon(int i)
{
	int k;
	bm = idata[i];
	memset(bm, 0, sizeof(idata[i]));
	switch (i) {
	case IC_ENTRY:                 /* page with lines and a plus */
		frame(5, 2, 24, 29);
		line(19, 2, 24, 7);
		for (k = 0; k < 5; k++)
			line(8, 8 + k * 4, 19, 8 + k * 4);
		box(19, 18, 30, 29);
		for (k = 20; k <= 27; k++) {
			pclr(24, k);
			pclr(25, k);
			pclr(k + 1, 23);
			pclr(k + 1, 24);
		}
		break;
	case IC_LEDGER:                /* open book */
		frame(1, 5, 15, 27);
		frame(16, 5, 30, 27);
		line(1, 28, 30, 28);
		line(2, 29, 29, 29);
		for (k = 0; k < 5; k++) {
			line(4, 9 + k * 4, 12, 9 + k * 4);
			line(19, 9 + k * 4, 27, 9 + k * 4);
		}
		box(14, 3, 17, 7);
		break;
	case IC_CATS:                  /* three luggage tags */
		for (k = 0; k < 3; k++) {
			int x = 4 + k * 4, y = 3 + k * 9;
			frame(x + 4, y, x + 22, y + 8);
			line(x + 4, y, x, y + 4);
			line(x, y + 4, x + 4, y + 8);
			box(x + 3, y + 4, x + 4, y + 4);
			if (k == 1)
				checker(x + 8, y + 2, x + 20, y + 6);
			if (k == 2)
				box(x + 8, y + 2, x + 20, y + 6);
		}
		break;
	case IC_PIE:
		circle(14, 17, 12);
		sector(14, 17, 12, 0, 120, 0);
		sector(14, 17, 12, 200, 290, 1);
		line(14, 17, 26, 17);
		line(14, 17, 2, 17);
		sector(18, 13, 11, 300, 360, 0);  /* exploded slice */
		circle(14, 17, 12);
		break;
	case IC_BARS:
		line(3, 2, 3, 28);
		line(3, 28, 30, 28);
		box(6, 16, 10, 27);
		checker(12, 8, 16, 27);
		frame(12, 8, 16, 27);
		box(18, 12, 22, 27);
		checker(24, 4, 28, 27);
		frame(24, 4, 28, 27);
		break;
	case IC_TREND:
		line(3, 2, 3, 28);
		line(3, 28, 30, 28);
		for (k = 0; k < 2; k++) {
			line(5, 22 + k, 11, 16 + k);
			line(11, 16 + k, 16, 20 + k);
			line(16, 20 + k, 22, 9 + k);
			line(22, 9 + k, 29, 5 + k);
		}
		box(10, 15, 12, 17);
		box(15, 19, 17, 21);
		box(21, 8, 23, 10);
		for (k = 7; k < 28; k += 4)
			pset(2, k);
		break;
	case IC_SUMMARY:               /* table */
		frame(2, 4, 29, 27);
		box(2, 4, 29, 8);
		for (k = 13; k < 27; k += 5)
			line(2, k, 29, k);
		line(13, 4, 13, 27);
		line(22, 4, 22, 27);
		break;
	case IC_FILTER:                /* funnel */
		line(2, 4, 29, 4);
		line(2, 4, 13, 17);
		line(29, 4, 18, 17);
		line(13, 17, 13, 27);
		line(18, 17, 18, 29);
		line(13, 27, 18, 29);
		frame(2, 2, 29, 4);
		checker(6, 6, 25, 8);
		for (k = 10; k < 17; k++)
			line(2 + (k - 4) * 11 / 13, k, 29 - (k - 4) * 11 / 13, k);
		break;
	case IC_SAVE:                  /* floppy disk */
		line(3, 3, 25, 3);
		line(25, 3, 28, 6);
		line(28, 6, 28, 28);
		line(28, 28, 3, 28);
		line(3, 28, 3, 3);
		frame(9, 3, 22, 11);
		box(17, 5, 19, 9);
		frame(7, 16, 24, 28);
		for (k = 19; k < 27; k += 3)
			line(9, k, 22, k);
		break;
	case IC_OPEN:                  /* open folder */
		line(2, 8, 2, 27);
		line(2, 8, 10, 8);
		line(10, 8, 12, 10);
		line(12, 10, 26, 10);
		line(26, 10, 26, 14);
		line(2, 27, 25, 27);
		line(2, 27, 8, 15);
		line(8, 15, 30, 15);
		line(30, 15, 25, 27);
		checker(9, 17, 26, 25);
		break;
	}
	make_mask(idata[i], imask[i]);
}

/* ------------------------------------------------------------------ */
/* Desktop tree                                                        */
/* ------------------------------------------------------------------ */

static void layout_icons(void)
{
	int per = (desk.g_h - 8) / (OBH + 6), i, cols;
	if (per < 1)
		per = 1;
	if (per >= 5) {
		/* columns down the right-hand edge */
		for (i = 0; i < IC_COUNT; i++) {
			dtree[i + 1].ob_x = desk.g_w - (i / per + 1) * (OBW + 8);
			dtree[i + 1].ob_y = 6 + (i % per) * (OBH + 6);
		}
	} else {
		/* low resolutions: rows along the bottom */
		cols = desk.g_w / (OBW + 4);
		if (cols < 1)
			cols = 1;
		for (i = 0; i < IC_COUNT; i++) {
			dtree[i + 1].ob_x = 4 + (i % cols) * (OBW + 4);
			dtree[i + 1].ob_y = desk.g_h - (i / cols + 1) * (OBH + 4);
		}
	}
}

void desk_init(void)
{
	int i;
	short fg;
	long spec;

	if (ncolours >= 16)
		spec = 0x00001175L;              /* solid cyan               */
	else if (ncolours >= 4)
		spec = 0x00001143L;              /* green dither             */
	else
		spec = 0x00001141L;              /* grey dither              */

	memset(dtree, 0, sizeof(dtree));
	dtree[0].ob_next = -1;
	dtree[0].ob_head = 1;
	dtree[0].ob_tail = IC_COUNT;
	dtree[0].ob_type = G_BOX;
	dtree[0].ob_spec.index = spec;
	dtree[0].ob_x = desk.g_x;
	dtree[0].ob_y = desk.g_y;
	dtree[0].ob_width = desk.g_w;
	dtree[0].ob_height = desk.g_h;

	for (i = 0; i < IC_COUNT; i++) {
		draw_icon(i);
		fg = ncolours >= 16 ? fg16[i] : ncolours >= 4 ? fg4[i] : 1;
		iblk[i].ib_pmask = imask[i];
		iblk[i].ib_pdata = idata[i];
		iblk[i].ib_ptext = (char *)labels[i];
		iblk[i].ib_char = (short)((fg << 12) | (0 << 8));
		iblk[i].ib_xchar = 0;
		iblk[i].ib_ychar = 0;
		iblk[i].ib_xicon = (OBW - IW) / 2;
		iblk[i].ib_yicon = 0;
		iblk[i].ib_wicon = IW;
		iblk[i].ib_hicon = IH;
		iblk[i].ib_xtext = 0;
		iblk[i].ib_ytext = IH + 1;
		iblk[i].ib_wtext = OBW;
		iblk[i].ib_htext = 8;

		dtree[i + 1].ob_next = (short)(i + 1 < IC_COUNT ? i + 2 : 0);
		dtree[i + 1].ob_head = dtree[i + 1].ob_tail = -1;
		dtree[i + 1].ob_type = G_ICON;
		dtree[i + 1].ob_spec.iconblk = &iblk[i];
		dtree[i + 1].ob_width = OBW;
		dtree[i + 1].ob_height = OBH;
	}
	dtree[IC_COUNT].ob_flags |= OF_LASTOB;
	layout_icons();

	/* small tree used to draw an iconified window */
	memset(wicon, 0, sizeof(wicon));
	wicon[0].ob_next = -1;
	wicon[0].ob_head = wicon[0].ob_tail = 1;
	wicon[0].ob_type = G_BOX;
	wicon[0].ob_spec.index = 0x00001100L;
	wicon[1].ob_next = 0;
	wicon[1].ob_head = wicon[1].ob_tail = -1;
	wicon[1].ob_type = G_ICON;
	wicon[1].ob_flags = OF_LASTOB;
	wicon[1].ob_width = OBW;
	wicon[1].ob_height = OBH;

	wind_update(BEG_UPDATE);
	wind_set_ptr(0, WF_NEWDESK, dtree);
	installed = 1;
	wind_update(END_UPDATE);
	form_dial(FMD_FINISH, 0, 0, 0, 0, desk.g_x, desk.g_y, desk.g_w, desk.g_h);
}

void desk_exit(void)
{
	if (!installed)
		return;
	wind_update(BEG_UPDATE);
	wind_set(0, WF_NEWDESK, 0, 0, 0, 0);
	wind_update(END_UPDATE);
	installed = 0;
	form_dial(FMD_FINISH, 0, 0, 0, 0, desk.g_x, desk.g_y, desk.g_w, desk.g_h);
}

static void redraw_area(short x, short y, short w, short h)
{
	form_dial(FMD_FINISH, 0, 0, 0, 0, x - 2, y - 2, w + 4, h + 4);
}

static void icon_rect(int obj, GRECT *r)
{
	objc_offset(dtree, (short)obj, &r->g_x, &r->g_y);
	r->g_w = dtree[obj].ob_width;
	r->g_h = dtree[obj].ob_height;
}

static void deselect_all(int except)
{
	int i;
	GRECT r;
	for (i = 1; i <= IC_COUNT; i++)
		if (i != except && (dtree[i].ob_state & OS_SELECTED)) {
			dtree[i].ob_state &= ~OS_SELECTED;
			icon_rect(i, &r);
			redraw_area(r.g_x, r.g_y, r.g_w, r.g_h);
		}
}

int desk_click(short mx, short my, short clicks, short ks)
{
	short obj, bx, by, bs, kk, nx, ny;
	GRECT r;
	(void)ks;

	if (!installed || wind_find(mx, my) != 0)
		return 0;
	obj = objc_find(dtree, ROOT, 1, mx, my);
	if (obj <= 0) {
		deselect_all(-1);
		return 1;
	}
	if (clicks >= 2) {
		deselect_all(-1);
		do_command(cmds[obj - 1]);
		return 1;
	}
	deselect_all(obj);
	icon_rect(obj, &r);
	if (!(dtree[obj].ob_state & OS_SELECTED)) {
		dtree[obj].ob_state |= OS_SELECTED;
		redraw_area(r.g_x, r.g_y, r.g_w, r.g_h);
	}
	graf_mkstate(&bx, &by, &bs, &kk);
	if (bs & 1) {
		graf_mouse(FLAT_HAND, NULL);
		graf_dragbox(r.g_w, r.g_h, r.g_x, r.g_y, desk.g_x, desk.g_y,
		             desk.g_w, desk.g_h, &nx, &ny);
		graf_mouse(ARROW, NULL);
		if (wind_find(nx + r.g_w / 2, ny + r.g_h / 2) == 0 &&
		    (nx - r.g_x > 2 || r.g_x - nx > 2 || ny - r.g_y > 2 || r.g_y - ny > 2)) {
			dtree[obj].ob_x = nx - desk.g_x;
			dtree[obj].ob_y = ny - desk.g_y;
			redraw_area(r.g_x, r.g_y, r.g_w, r.g_h);
			redraw_area(nx, ny, r.g_w, r.g_h);
		}
	}
	return 1;
}

void desk_draw_icon(int icon, const GRECT *work, const GRECT *clip)
{
	if (icon < 0 || icon >= IC_COUNT)
		icon = IC_LEDGER;
	wicon[0].ob_x = work->g_x;
	wicon[0].ob_y = work->g_y;
	wicon[0].ob_width = work->g_w;
	wicon[0].ob_height = work->g_h;
	wicon[1].ob_spec.iconblk = &iblk[icon];
	wicon[1].ob_x = (work->g_w - OBW) / 2;
	wicon[1].ob_y = (work->g_h - OBH) / 2;
	if (wicon[1].ob_y < 0)
		wicon[1].ob_y = 0;
	objc_draw_grect(wicon, ROOT, 1, clip);
}
