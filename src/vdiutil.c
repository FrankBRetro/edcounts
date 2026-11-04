/*
 * EdCounts - small VDI helpers and the colour scheme.
 * Works in mono, 4 colours (ST medium) and 16+ colours; on displays
 * with few colours, fill patterns keep categories distinguishable.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <string.h>
#include "edcounts.h"

void vdi_clip(const GRECT *r)
{
	short pxy[4];
	pxy[0] = r->g_x;
	pxy[1] = r->g_y;
	pxy[2] = r->g_x + r->g_w - 1;
	pxy[3] = r->g_y + r->g_h - 1;
	vs_clip(vdi_h, 1, pxy);
}

void vdi_noclip(void)
{
	short pxy[4] = { 0, 0, 0, 0 };
	vs_clip(vdi_h, 0, pxy);
}

void vdi_fill_pattern(const GRECT *r, short interior, short style, short colour)
{
	short pxy[4];
	if (r->g_w <= 0 || r->g_h <= 0)
		return;
	pxy[0] = r->g_x;
	pxy[1] = r->g_y;
	pxy[2] = r->g_x + r->g_w - 1;
	pxy[3] = r->g_y + r->g_h - 1;
	vswr_mode(vdi_h, MD_REPLACE);
	vsf_interior(vdi_h, interior);
	vsf_style(vdi_h, style);
	vsf_color(vdi_h, colour);
	vsf_perimeter(vdi_h, 0);
	vr_recfl(vdi_h, pxy);
}

void vdi_fill(const GRECT *r, short colour)
{
	vdi_fill_pattern(r, FIS_SOLID, 1, colour);
}

void vdi_line(short x1, short y1, short x2, short y2, short colour)
{
	short pxy[4];
	pxy[0] = x1;
	pxy[1] = y1;
	pxy[2] = x2;
	pxy[3] = y2;
	vswr_mode(vdi_h, MD_REPLACE);
	vsl_color(vdi_h, colour);
	vsl_type(vdi_h, 1);
	vsl_width(vdi_h, 1);
	v_pline(vdi_h, 2, pxy);
}

void vdi_frame(short x, short y, short w, short h, short colour)
{
	short pxy[10];
	pxy[0] = x;          pxy[1] = y;
	pxy[2] = x + w - 1;  pxy[3] = y;
	pxy[4] = x + w - 1;  pxy[5] = y + h - 1;
	pxy[6] = x;          pxy[7] = y + h - 1;
	pxy[8] = x;          pxy[9] = y;
	vswr_mode(vdi_h, MD_REPLACE);
	vsl_color(vdi_h, colour);
	vsl_type(vdi_h, 1);
	vsl_width(vdi_h, 1);
	v_pline(vdi_h, 5, pxy);
}

void vdi_text(short x, short y, const char *s, short colour)
{
	vswr_mode(vdi_h, MD_TRANS);
	vst_color(vdi_h, colour);
	v_gtext(vdi_h, x, y, (char *)s);
}

void vdi_text_right(short x, short y, const char *s, short colour)
{
	vdi_text(x - (short)strlen(s) * cw, y, s, colour);
}

/* draw text truncated to maxw pixels */
void vdi_text_fit(short x, short y, short maxw, const char *s, short colour)
{
	char buf[128];
	int n = maxw / cw;
	if (n <= 0)
		return;
	if (n > 127)
		n = 127;
	str_copy(buf, s, n);
	vdi_text(x, y, buf, colour);
}

void vdi_bold(int on)
{
	vst_effects(vdi_h, on ? 1 : 0);
}

/* ------------------------------------------------------------------ */
/* Colour scheme                                                       */
/* ------------------------------------------------------------------ */

/* VDI colour index per hue on 16+ colour displays (system palette) */
static const short hue16[NHUES] = { 2, 4, 3, 6, 5, 7, 10, 12, 11, 14, 13, 15, 9, 8, 1 };

/* fills used where colour is scarce */
static const short lo_int[5]   = { FIS_SOLID, FIS_PATTERN, FIS_HATCH, FIS_HATCH, FIS_PATTERN };
static const short lo_style[5] = { 1, 4, 1, 3, 2 };
static const short mono_int[NHUES] = {
	FIS_SOLID, FIS_PATTERN, FIS_HATCH, FIS_PATTERN, FIS_HATCH, FIS_HATCH,
	FIS_PATTERN, FIS_HATCH, FIS_PATTERN, FIS_HATCH, FIS_PATTERN, FIS_HATCH,
	FIS_PATTERN, FIS_HATCH, FIS_PATTERN
};
static const short mono_style[NHUES] = {
	1, 4, 1, 2, 3, 6, 6, 2, 8, 9, 3, 5, 10, 11, 12
};

void hue_fill(int hue, short *interior, short *style, short *colour)
{
	hue = ((hue % NHUES) + NHUES) % NHUES;
	if (ncolours >= 16) {
		*interior = FIS_SOLID;
		*style = 1;
		*colour = hue16[hue];
	} else if (ncolours >= 4) {
		static const short c4[3] = { 2, 3, 1 };
		*colour = c4[hue % 3];
		*interior = lo_int[(hue / 3) % 5];
		*style = lo_style[(hue / 3) % 5];
	} else {
		*colour = 1;
		*interior = mono_int[hue];
		*style = mono_style[hue];
	}
}

void vdi_swatch(short x, short y, short w, short h, int hue)
{
	GRECT r;
	short in, st, co;
	hue_fill(hue, &in, &st, &co);
	r.g_x = x;
	r.g_y = y;
	r.g_w = w;
	r.g_h = h;
	vdi_fill(&r, 0);
	vdi_fill_pattern(&r, in, st, co);
	vdi_frame(x, y, w, h, 1);
}

short col_text(void)        { return 1; }
short col_header(void)      { return ncolours >= 16 ? 8 : 0; }
short col_select(void)      { return ncolours >= 16 ? 4 : 1; }
short col_select_text(void) { return 0; }
short col_income(void)      { return ncolours >= 4 ? 3 : 1; }
short col_alert(void)       { return ncolours >= 4 ? 2 : 1; }
short col_grid(void)        { return ncolours >= 16 ? 9 : 1; }

void vdi_header_fill(const GRECT *r)
{
	if (ncolours >= 16)
		vdi_fill(r, 8);
	else {
		vdi_fill(r, 0);
		vdi_fill_pattern(r, FIS_PATTERN, 1, 1);
	}
}
