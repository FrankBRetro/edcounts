/*
 * EdCounts - menu bar, built at run time in standard GEM layout.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdlib.h>
#include <string.h>
#include "edcounts.h"

typedef struct {
	char kind;          /* 'T' title, 'I' item, '-' separator, 'A' acc slot */
	const char *text;
	int  cmd;
	char key;           /* Control+key shortcut, 0 = none */
} MDEF;

static const MDEF mdef[] = {
	{ 'T', "Desk", 0, 0 },
	{ 'I', "About EdCounts...", CMD_ABOUT, 0 },
	{ '-', 0, 0, 0 },
	{ 'A', 0, 0, 0 }, { 'A', 0, 0, 0 }, { 'A', 0, 0, 0 },
	{ 'A', 0, 0, 0 }, { 'A', 0, 0, 0 }, { 'A', 0, 0, 0 },

	{ 'T', "File", 0, 0 },
	{ 'I', "New", CMD_NEW, 0 },
	{ 'I', "Open...", CMD_OPEN, 'O' },
	{ 'I', "Save", CMD_SAVE, 'S' },
	{ 'I', "Save As...", CMD_SAVEAS, 'M' },
	{ '-', 0, 0, 0 },
	{ 'I', "Export CSV...", CMD_EXPORT, 'X' },
	{ 'I', "Load Sample Data", CMD_SAMPLE, 0 },
	{ '-', 0, 0, 0 },
	{ 'I', "Quit", CMD_QUIT, 'Q' },

	{ 'T', "Entry", 0, 0 },
	{ 'I', "New Entry...", CMD_ENTRY, 'N' },
	{ 'I', "Edit Selected...", CMD_EDIT, 'E' },
	{ 'I', "Delete Selected", CMD_DELETE, 'D' },
	{ '-', 0, 0, 0 },
	{ 'I', "Categories...", CMD_CATS, 'K' },

	{ 'T', "View", 0, 0 },
	{ 'I', "Ledger", CMD_LEDGER, 'L' },
	{ 'I', "Summary", CMD_SUMMARY, 'Y' },
	{ '-', 0, 0, 0 },
	{ 'I', "Pie Chart", CMD_PIE, 'P' },
	{ 'I', "Category Bars", CMD_BARS, 'B' },
	{ 'I', "Monthly Trend", CMD_TREND, 'T' },
	{ '-', 0, 0, 0 },
	{ 'I', "Filter...", CMD_FILTER, 'F' },

	{ 'T', "Period", 0, 0 },
	{ 'I', "This Month", CMD_P_MONTH, '1' },
	{ 'I', "Last Month", CMD_P_LASTMONTH, '2' },
	{ 'I', "Last 3 Months", CMD_P_3MONTHS, '3' },
	{ 'I', "This Year", CMD_P_YEAR, '4' },
	{ 'I', "Last 12 Months", CMD_P_12MONTHS, '5' },
	{ 'I', "All Dates", CMD_P_ALL, '6' },

	{ 'T', "Window", 0, 0 },
	{ 'I', "Cycle", CMD_CYCLE, 'W' },
	{ 'I', "Close", CMD_CLOSEWIN, 'U' },
	{ 'I', "Tile", CMD_TILE, 0 },
	{ 'I', "Close All", CMD_CLOSEALL, 0 },
	{ 0, 0, 0, 0 }
};

static short *cmd_of;            /* object -> command   */
static short obj_of[CMD_COUNT];  /* command -> object   */
static int   nobj;

static int count_kind(char k)
{
	int i, n = 0;
	for (i = 0; mdef[i].kind; i++)
		if (mdef[i].kind == k || (k == 'I' && (mdef[i].kind == '-' || mdef[i].kind == 'A')))
			n++;
	return n;
}

OBJECT *menu_create(void)
{
	TB tb;
	int ntitles = count_kind('T'), nitems = count_kind('I');
	int max = 4 + ntitles * 2 + nitems + 1;
	int root, bar, active, screen, i, t, tx, first_title;
	short scr_w = desk.g_x + desk.g_w, scr_h = desk.g_y + desk.g_h;
	short th = gl_hchar + 3;
	int title_obj[16], start[16];
	char buf[64];

	tb_init(&tb, max);
	cmd_of = calloc(max, sizeof(short));
	if (!tb.tree || !cmd_of)
		return NULL;

	root = tb_add(&tb, -1, G_IBOX, 0, 0, 0L, 0, 0, scr_w, scr_h);
	bar = tb_add(&tb, root, G_BOX, 0, 0, 0x00001100L, 0, 0, scr_w, (short)(gl_hchar + 2));
	active = tb_add(&tb, bar, G_IBOX, 0, 0, 0L, CX(2), 0, 0, th);

	/* titles */
	tx = 0;
	t = 0;
	first_title = tb.n;
	for (i = 0; mdef[i].kind; i++)
		if (mdef[i].kind == 'T') {
			int o;
			buf[0] = ' ';
			strcpy(buf + 1, mdef[i].text);
			strcat(buf, " ");
			o = tb_add(&tb, active, G_TITLE, 0, 0, 0L, (short)tx, 0,
			           CX(strlen(buf)), th);
			tb.tree[o].ob_spec.free_string = tb_strdup(&tb, buf, 0);
			title_obj[t] = o;
			start[t++] = i;
			tx += CX(strlen(buf));
		}
	tb.tree[active].ob_width = (short)tx;
	(void)first_title;

	screen = tb_add(&tb, root, G_IBOX, 0, 0, 0L, 0, th, scr_w, (short)(scr_h - th));

	/* drop-downs */
	for (t = 0; t < ntitles; t++) {
		int width = 0, nrows = 0, dd, x;
		for (i = start[t] + 1; mdef[i].kind && mdef[i].kind != 'T'; i++) {
			int len = mdef[i].kind == 'I' ? (int)strlen(mdef[i].text) + (mdef[i].key ? 4 : 0) : 14;
			if (len > width)
				width = len;
			nrows++;
		}
		width += 5;
		x = tb.tree[active].ob_x + tb.tree[title_obj[t]].ob_x;
		if (x + CX(width) > scr_w)
			x = scr_w - CX(width) - 2;
		dd = tb_add(&tb, screen, G_BOX, 0, 0, 0x00FF1100L, (short)x, 0,
		            CX(width), (short)(nrows * gl_hchar));
		nrows = 0;
		for (i = start[t] + 1; mdef[i].kind && mdef[i].kind != 'T'; i++) {
			int o;
			if (mdef[i].kind == '-') {
				memset(buf, '-', width);
				buf[width] = 0;
			} else if (mdef[i].kind == 'A') {
				strcpy(buf, "  Desk Accessory ");
			} else {
				int len;
				strcpy(buf, "  ");
				strcat(buf, mdef[i].text);
				len = (int)strlen(buf);
				while (len < width - 3)
					buf[len++] = ' ';
				buf[len] = 0;
				if (mdef[i].key) {
					buf[width - 4] = '^';
					buf[width - 3] = mdef[i].key;
					buf[width - 2] = ' ';
					buf[width - 1] = 0;
				}
			}
			o = tb_add(&tb, dd, G_STRING, 0, mdef[i].kind == '-' ? OS_DISABLED : 0, 0L,
			           0, (short)(nrows * gl_hchar), CX(width), gl_hchar);
			tb.tree[o].ob_spec.free_string = tb_strdup(&tb, buf, 0);
			if (mdef[i].kind == 'I') {
				cmd_of[o] = (short)mdef[i].cmd;
				obj_of[mdef[i].cmd] = (short)o;
			}
			nrows++;
		}
	}
	nobj = tb.n;
	return tb_finish(&tb);
}

int menu_cmd_of(int obj)
{
	return (obj >= 0 && obj < nobj && cmd_of) ? cmd_of[obj] : CMD_NONE;
}

int menu_shortcut(int letter)
{
	int i;
	for (i = 0; mdef[i].kind; i++)
		if (mdef[i].kind == 'I' && mdef[i].key == letter)
			return mdef[i].cmd;
	return CMD_NONE;
}

void menu_update_checks(void)
{
	static const int pc[] = { CMD_P_MONTH, CMD_P_LASTMONTH, CMD_P_3MONTHS,
	                          CMD_P_YEAR, CMD_P_12MONTHS, CMD_P_ALL };
	static const int pp[] = { PERIOD_MONTH, PERIOD_LASTMONTH, PERIOD_3MONTHS,
	                          PERIOD_YEAR, PERIOD_12MONTHS, PERIOD_ALL };
	int i, sel;
	if (!menu_tree)
		return;
	for (i = 0; i < 6; i++)
		if (obj_of[pc[i]])
			menu_icheck(menu_tree, obj_of[pc[i]], filt.preset == pp[i]);
	sel = ledger_selected() >= 0;
	if (obj_of[CMD_EDIT])
		menu_ienable(menu_tree, obj_of[CMD_EDIT], sel);
	if (obj_of[CMD_DELETE])
		menu_ienable(menu_tree, obj_of[CMD_DELETE], sel);
}
