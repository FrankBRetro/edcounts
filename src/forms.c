/*
 * EdCounts - dialog windows: entry editor, categories, filter, about.
 * All are non-modal; several can be open alongside the ledger and
 * graphs, and each updates the others as soon as something changes.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "edcounts.h"

#define DATE_T  "__/__/____"
#define DATE_V  "9"
#define LONG_T  "______________________________"   /* 30 */

static void sanitize_alert(char *s)
{
	char *p;
	while ((p = strpbrk(s, "[]|")) != NULL)
		*p = ' ';
}

static short root_h(int rows)
{
	return (short)(RY(rows - 1) + gl_hchar + gl_hchar / 2 + 6);
}

/* ================================================================== */
/* Entry window                                                        */
/* ================================================================== */

static struct {
	DLG   d;
	int   idx;                /* trans index being edited, -1 = new */
	int   cat;
	int   cat_touched;
	short o_date, o_today, o_item, o_amount, o_exp, o_inc;
	short o_prev, o_cat, o_next, o_swatch, o_note, o_del, o_new, o_save;
	long  last_date;
} E;

static void entry_show_cat(void)
{
	if (E.cat < 0 || E.cat >= ncats)
		E.cat = 0;
	dlg_set_text(&E.d, E.o_cat, ncats ? cats[E.cat].name : "");
	dlg_redraw_obj(&E.d, E.o_swatch);
}

static void entry_postdraw(DLG *d, const GRECT *clip)
{
	GRECT r;
	(void)clip;
	if (E.cat < 0 || E.cat >= ncats)
		return;
	dlg_obj_screen(d, E.o_swatch, &r);
	vdi_swatch(r.g_x, r.g_y, r.g_w, r.g_h, cats[E.cat].hue);
}

static void entry_set_type(int income)
{
	dlg_set_state(&E.d, E.o_exp, OS_SELECTED, !income, 1);
	dlg_set_state(&E.d, E.o_inc, OS_SELECTED, income, 1);
}

static void entry_load(int idx)
{
	char buf[16];
	E.idx = idx;
	E.cat_touched = 0;
	if (idx >= 0 && idx < ntrans) {
		TRANS *t = &trans[idx];
		date_to_field(t->date, buf);
		dlg_set_text(&E.d, E.o_date, buf);
		dlg_set_text(&E.d, E.o_item, t->item);
		sprintf(buf, "%ld.%02ld", t->amount / 100, t->amount % 100);
		dlg_set_text(&E.d, E.o_amount, buf);
		dlg_set_text(&E.d, E.o_note, t->note);
		E.cat = t->cat;
		entry_set_type(t->flags & TF_INCOME);
		dlg_set_state(&E.d, E.o_del, OS_DISABLED, 0, 1);
		win_set_title(E.d.w, " Edit Entry ");
		win_set_info(E.d.w, " Change the details and press Save.");
	} else {
		E.idx = -1;
		date_to_field(E.last_date ? E.last_date : today(), buf);
		dlg_set_text(&E.d, E.o_date, buf);
		dlg_set_text(&E.d, E.o_item, "");
		dlg_set_text(&E.d, E.o_amount, "");
		dlg_set_text(&E.d, E.o_note, "");
		entry_set_type(0);
		dlg_set_state(&E.d, E.o_del, OS_DISABLED, 1, 1);
		win_set_title(E.d.w, " New Entry ");
		win_set_info(E.d.w, " Type the details and press Return.");
	}
	entry_show_cat();
	dlg_set_focus(&E.d, E.o_item);
}

static void entry_save(void)
{
	TRANS t;
	long d, amt;
	char msg[120], m[24];

	memset(&t, 0, sizeof(t));
	d = field_to_date(dlg_text(&E.d, E.o_date));
	if (!d) {
		form_alert(1, "[1][Please enter a valid date|as DD/MM/YYYY.][ OK ]");
		dlg_set_focus(&E.d, E.o_date);
		return;
	}
	if (!parse_money(dlg_text(&E.d, E.o_amount), &amt) || amt <= 0) {
		form_alert(1, "[1][Please enter an amount,|for example 12.50][ OK ]");
		dlg_set_focus(&E.d, E.o_amount);
		return;
	}
	if (ncats == 0)
		cat_add("Other", 13, 0);
	t.date = d;
	t.amount = amt;
	t.cat = (short)E.cat;
	t.flags = dlg_selected(&E.d, E.o_inc) ? TF_INCOME : 0;
	str_copy(t.item, dlg_text(&E.d, E.o_item), ITEMLEN);
	str_copy(t.note, dlg_text(&E.d, E.o_note), NOTELEN);
	E.last_date = d;
	fmt_money(amt, m);
	if (E.idx >= 0) {
		data_update(E.idx, &t);
		sprintf(msg, " Updated: %s %s", t.item, m);
		win_set_info(E.d.w, msg);
	} else {
		data_add(&t);
		sprintf(msg, " Added: %s %s to %s", t.item, m, cats[t.cat].name);
		dlg_set_text(&E.d, E.o_item, "");
		dlg_set_text(&E.d, E.o_amount, "");
		dlg_set_text(&E.d, E.o_note, "");
		dlg_set_focus(&E.d, E.o_item);
		E.cat_touched = 0;
		win_set_info(E.d.w, msg);
	}
	app_data_changed();
}

/* when typing a new item we already know, pick its usual category */
static void entry_guess_category(void)
{
	const char *s = dlg_text(&E.d, E.o_item);
	int i;
	if (E.idx >= 0 || E.cat_touched || !s[0])
		return;
	for (i = ntrans - 1; i >= 0; i--) {
		const char *a = trans[i].item, *b = s;
		while (*a && *b && (*a | 0x20) == (*b | 0x20))
			a++, b++;
		if (!*a && !*b) {
			if (trans[i].cat != E.cat) {
				E.cat = trans[i].cat;
				entry_show_cat();
			}
			if (!(trans[i].flags & TF_INCOME) != !dlg_selected(&E.d, E.o_inc))
				entry_set_type(trans[i].flags & TF_INCOME);
			return;
		}
	}
}

static void entry_changed(DLG *d, short obj)
{
	(void)d;
	if (obj == E.o_item)
		entry_guess_category();
	else if (obj == E.o_inc && E.idx < 0 && !E.cat_touched) {
		int c = cat_find("Income");
		if (c >= 0) {
			E.cat = c;
			entry_show_cat();
		}
	}
}

static void entry_button(DLG *d, short obj, short clicks)
{
	(void)clicks;
	if (obj == E.o_save)
		entry_save();
	else if (obj == E.o_new)
		entry_load(-1);
	else if (obj == E.o_today) {
		char buf[16];
		date_to_field(today(), buf);
		dlg_set_text(d, E.o_date, buf);
	} else if (obj == E.o_del) {
		if (E.idx >= 0) {
			char msg[100], item[24];
			str_copy(item, trans[E.idx].item, 20);
			sanitize_alert(item);
			sprintf(msg, "[2][Delete '%s'?][Delete|Cancel]", item);
			if (form_alert(2, msg) == 1) {
				int idx = E.idx;
				data_delete(idx);
				entry_on_delete(idx);
				app_data_changed();
				win_set_info(E.d.w, " Entry deleted.");
			}
		}
	} else if (obj == E.o_prev || obj == E.o_next) {
		if (ncats) {
			E.cat = (E.cat + (obj == E.o_next ? 1 : ncats - 1)) % ncats;
			E.cat_touched = 1;
			entry_show_cat();
		}
	} else if (obj == E.o_cat) {
		int c = cat_popup(d, E.o_cat, E.cat, 0);
		if (c >= 0) {
			E.cat = c;
			E.cat_touched = 1;
			entry_show_cat();
		}
	}
}

static void entry_refresh(WIN *w)
{
	(void)w;
	if (E.idx >= ntrans)
		E.idx = -1;
	if (E.cat >= ncats)
		E.cat = 0;
	if (ncats && strcmp(dlg_text(&E.d, E.o_cat), cats[E.cat].name) != 0)
		entry_show_cat();
	else
		dlg_redraw_obj(&E.d, E.o_swatch);
}

static void entry_destroy(WIN *w)
{
	(void)w;
	free(E.d.tree);
	E.d.tree = NULL;
	E.d.w = NULL;
}

void entry_on_delete(int idx)
{
	if (!E.d.w)
		return;
	if (E.idx == idx)
		entry_load(-1);
	else if (E.idx > idx)
		E.idx--;
}

void entry_open(int idx)
{
	TB tb;
	int root, g;
	WIN *w;

	if (E.d.w) {
		entry_load(idx);
		win_bring(WT_ENTRY);
		return;
	}
	tb_init(&tb, 32);
	root = tb_root(&tb, CX(46), root_h(6));
	tb_string(&tb, root, CX(2), RY(0), "Date:");
	E.o_date = tb_edit(&tb, root, CX(12), RY(0), DATE_T, DATE_V, 8);
	E.o_today = tb_button(&tb, root, CX(25), RY(0), 8, "Today", OF_EXIT);
	tb_string(&tb, root, CX(2), RY(1), "Item:");
	E.o_item = tb_edit(&tb, root, CX(12), RY(1), LONG_T, "X", ITEMLEN);
	tb_string(&tb, root, CX(2), RY(2), "Amount:");
	E.o_amount = tb_edit(&tb, root, CX(12), RY(2), "__________", "X", 10);
	g = tb_ibox(&tb, root, CX(25), RY(2), CX(19), gl_hchar);
	E.o_exp = tb_button(&tb, g, 0, 0, 9, "Spent", OF_RBUTTON);
	E.o_inc = tb_button(&tb, g, CX(10), 0, 9, "Income", OF_RBUTTON);
	tb_string(&tb, root, CX(2), RY(3), "Category:");
	E.o_prev = tb_button(&tb, root, CX(12), RY(3), 3, "\004", OF_TOUCHEXIT);
	E.o_cat = tb_boxtext(&tb, root, CX(16), RY(3), CATLEN + 2, "", OF_TOUCHEXIT);
	E.o_next = tb_button(&tb, root, CX(35), RY(3), 3, "\003", OF_TOUCHEXIT);
	E.o_swatch = tb_ibox(&tb, root, CX(40), RY(3), CX(4), gl_hchar);
	tb_string(&tb, root, CX(2), RY(4), "Note:");
	E.o_note = tb_edit(&tb, root, CX(12), RY(4), LONG_T, "X", NOTELEN);
	E.o_del = tb_button(&tb, root, CX(2), RY(5) + 2, 10, "Delete", OF_EXIT);
	E.o_new = tb_button(&tb, root, CX(14), RY(5) + 2, 10, "New", OF_EXIT);
	E.o_save = tb_button(&tb, root, CX(34), RY(5) + 2, 10, "Save", OF_EXIT | OF_DEFAULT);
	memset(&E.d, 0, sizeof(E.d));
	E.d.tree = tb_finish(&tb);
	if (!E.d.tree)
		return;
	E.d.button = entry_button;
	E.d.changed = entry_changed;
	E.d.postdraw = entry_postdraw;
	E.d.tree[E.o_exp].ob_state |= OS_SELECTED;
	w = dlg_window(&E.d, WT_ENTRY, " New Entry ", 1);
	if (!w) {
		free(E.d.tree);
		E.d.tree = NULL;
		return;
	}
	w->icon = IC_ENTRY;
	w->refresh = entry_refresh;
	w->destroy = entry_destroy;
	E.d.edit = E.o_item;
	entry_load(idx);
	win_open(w, NULL);
}

/* ================================================================== */
/* Categories window                                                   */
/* ================================================================== */

static struct {
	DLG   d;
	int   cur, hue;
	short o_prev, o_sel, o_next, o_name, o_hprev, o_swatch, o_hnext;
	short o_budget, o_usage, o_new, o_del, o_apply;
} C;

static void cats_load(int c)
{
	char buf[64], m[24];
	long total;
	int n;
	if (ncats == 0)
		return;
	if (c < 0)
		c = 0;
	if (c >= ncats)
		c = ncats - 1;
	C.cur = c;
	C.hue = cats[c].hue;
	dlg_set_text(&C.d, C.o_sel, cats[c].name);
	dlg_set_text(&C.d, C.o_name, cats[c].name);
	if (cats[c].budget)
		sprintf(buf, "%ld.%02ld", cats[c].budget / 100, cats[c].budget % 100);
	else
		buf[0] = 0;
	dlg_set_text(&C.d, C.o_budget, buf);
	n = cat_usage(c, &total);
	fmt_money(total < 0 ? -total : total, m);
	sprintf(buf, "%d entr%s, %s %s", n, n == 1 ? "y" : "ies", total < 0 ? "in" : "out", m);
	dlg_set_text(&C.d, C.o_usage, buf);
	dlg_redraw_obj(&C.d, C.o_swatch);
	if (C.d.w) {
		sprintf(buf, " Category %d of %d", c + 1, ncats);
		win_set_info(C.d.w, buf);
	}
}

static void cats_postdraw(DLG *d, const GRECT *clip)
{
	GRECT r;
	(void)clip;
	dlg_obj_screen(d, C.o_swatch, &r);
	vdi_swatch(r.g_x, r.g_y, r.g_w, r.g_h, C.hue);
}

static void cats_apply(void)
{
	char name[CATLEN + 1];
	long budget = 0;
	int other;
	str_copy(name, dlg_text(&C.d, C.o_name), CATLEN);
	while (name[0] == ' ')
		memmove(name, name + 1, strlen(name));
	if (!name[0]) {
		form_alert(1, "[1][Please give the category|a name.][ OK ]");
		dlg_set_focus(&C.d, C.o_name);
		return;
	}
	other = cat_find(name);
	if (other >= 0 && other != C.cur) {
		form_alert(1, "[1][There is already a category|with that name.][ OK ]");
		dlg_set_focus(&C.d, C.o_name);
		return;
	}
	if (dlg_text(&C.d, C.o_budget)[0] && !parse_money(dlg_text(&C.d, C.o_budget), &budget)) {
		form_alert(1, "[1][The budget should be an|amount, e.g. 150.00,|or left empty.][ OK ]");
		dlg_set_focus(&C.d, C.o_budget);
		return;
	}
	strcpy(cats[C.cur].name, name);
	cats[C.cur].hue = (short)C.hue;
	cats[C.cur].budget = budget;
	dirty = 1;
	app_data_changed();
	win_set_info(C.d.w, " Changes applied.");
}

static void cats_button(DLG *d, short obj, short clicks)
{
	(void)clicks;
	if (obj == C.o_prev || obj == C.o_next) {
		if (ncats)
			cats_load((C.cur + (obj == C.o_next ? 1 : ncats - 1)) % ncats);
	} else if (obj == C.o_sel) {
		int c = cat_popup(d, C.o_sel, C.cur, 0);
		if (c >= 0)
			cats_load(c);
	} else if (obj == C.o_hprev || obj == C.o_hnext) {
		C.hue = (C.hue + (obj == C.o_hnext ? 1 : NHUES - 1)) % NHUES;
		dlg_redraw_obj(d, C.o_swatch);
	} else if (obj == C.o_apply) {
		cats_apply();
	} else if (obj == C.o_new) {
		int c;
		if (ncats >= MAXCATS) {
			form_alert(1, "[1][No room for more categories.][ OK ]");
			return;
		}
		c = cat_add("New category", ncats % NHUES, 0);
		app_data_changed();
		cats_load(c);
		dlg_set_focus(d, C.o_name);
		win_set_info(C.d.w, " Name it, then press Apply.");
	} else if (obj == C.o_del) {
		char msg[160], name[CATLEN + 1];
		long tot;
		int n = cat_usage(C.cur, &tot), target;
		if (ncats <= 1) {
			form_alert(1, "[1][You need at least one category.][ OK ]");
			return;
		}
		target = cat_find("Other");
		if (target < 0 || target == C.cur)
			target = C.cur == 0 ? 1 : 0;
		strcpy(name, cats[C.cur].name);
		sanitize_alert(name);
		if (n)
			sprintf(msg, "[2][Delete '%s'?|Its %d entries move to|'%s'.][Delete|Cancel]",
			        name, n, cats[target].name);
		else
			sprintf(msg, "[2][Delete '%s'?][Delete|Cancel]", name);
		if (form_alert(2, msg) != 1)
			return;
		cat_delete(C.cur, target);
		app_data_changed();
		cats_load(C.cur >= ncats ? ncats - 1 : C.cur);
	}
}

static void cats_refresh(WIN *w)
{
	(void)w;
	if (C.cur >= ncats)
		C.cur = ncats - 1;
	if (ncats && strcmp(dlg_text(&C.d, C.o_sel), cats[C.cur].name) != 0)
		dlg_set_text(&C.d, C.o_sel, cats[C.cur].name);
}

static void cats_destroy(WIN *w)
{
	(void)w;
	free(C.d.tree);
	C.d.tree = NULL;
	C.d.w = NULL;
}

void cats_open(int c)
{
	TB tb;
	int root;
	WIN *w;
	if (C.d.w) {
		cats_load(c < 0 ? C.cur : c);
		win_bring(WT_CATS);
		return;
	}
	tb_init(&tb, 24);
	root = tb_root(&tb, CX(46), root_h(6));
	tb_string(&tb, root, CX(2), RY(0), "Category:");
	C.o_prev = tb_button(&tb, root, CX(16), RY(0), 3, "\004", OF_TOUCHEXIT);
	C.o_sel = tb_boxtext(&tb, root, CX(20), RY(0), CATLEN + 2, "", OF_TOUCHEXIT);
	C.o_next = tb_button(&tb, root, CX(39), RY(0), 3, "\003", OF_TOUCHEXIT);
	tb_string(&tb, root, CX(2), RY(1), "Name:");
	C.o_name = tb_edit(&tb, root, CX(16), RY(1), "________________", "X", CATLEN);
	tb_string(&tb, root, CX(2), RY(2), "Colour:");
	C.o_hprev = tb_button(&tb, root, CX(16), RY(2), 3, "\004", OF_TOUCHEXIT);
	C.o_swatch = tb_ibox(&tb, root, CX(20), RY(2), CX(8), gl_hchar);
	C.o_hnext = tb_button(&tb, root, CX(29), RY(2), 3, "\003", OF_TOUCHEXIT);
	tb_string(&tb, root, CX(2), RY(3), "Budget/month:");
	C.o_budget = tb_edit(&tb, root, CX(16), RY(3), "__________", "X", 10);
	C.o_usage = tb_label(&tb, root, CX(2), RY(4), 40, "", col_grid());
	C.o_new = tb_button(&tb, root, CX(2), RY(5) + 2, 10, "New", OF_EXIT);
	C.o_del = tb_button(&tb, root, CX(14), RY(5) + 2, 10, "Delete", OF_EXIT);
	C.o_apply = tb_button(&tb, root, CX(34), RY(5) + 2, 10, "Apply", OF_EXIT | OF_DEFAULT);
	memset(&C.d, 0, sizeof(C.d));
	C.d.tree = tb_finish(&tb);
	if (!C.d.tree)
		return;
	C.d.button = cats_button;
	C.d.postdraw = cats_postdraw;
	w = dlg_window(&C.d, WT_CATS, " Categories ", 1);
	if (!w) {
		free(C.d.tree);
		C.d.tree = NULL;
		return;
	}
	w->icon = IC_CATS;
	w->refresh = cats_refresh;
	w->destroy = cats_destroy;
	C.d.edit = C.o_name;
	cats_load(c < 0 ? 0 : c);
	C.d.cpos = (short)strlen(dlg_text(&C.d, C.o_name));
	win_open(w, NULL);
}

/* ================================================================== */
/* Filter window                                                       */
/* ================================================================== */

static struct {
	DLG   d;
	int   cat;
	short o_from, o_to, o_p[6], o_prev, o_cat, o_next, o_text, o_exp, o_inc;
	short o_reset, o_apply;
} F;

static const int presets[6] = { PERIOD_MONTH, PERIOD_LASTMONTH, PERIOD_3MONTHS,
                                PERIOD_YEAR, PERIOD_12MONTHS, PERIOD_ALL };
static const char *pnames[6] = { "This Month", "Last Month", "3 Months",
                                 "This Year", "12 Months", "All Dates" };

static void filter_show_cat(void)
{
	if (F.cat >= ncats)
		F.cat = -1;
	dlg_set_text(&F.d, F.o_cat, F.cat < 0 ? "All categories" : cats[F.cat].name);
}

static void filter_load(void)
{
	char buf[16];
	date_to_field(filt.from, buf);
	dlg_set_text(&F.d, F.o_from, buf);
	date_to_field(filt.to, buf);
	dlg_set_text(&F.d, F.o_to, buf);
	F.cat = filt.cat;
	filter_show_cat();
	dlg_set_text(&F.d, F.o_text, filt.text);
	dlg_set_state(&F.d, F.o_exp, OS_SELECTED, filt.show_exp, 1);
	dlg_set_state(&F.d, F.o_inc, OS_SELECTED, filt.show_inc, 1);
	if (F.d.w) {
		char f[90];
		f[0] = ' ';
		filter_describe(f + 1);
		win_set_info(F.d.w, f);
	}
}

static int date_field(short obj, long *d)
{
	const char *s = dlg_text(&F.d, obj);
	if (!s[0]) {
		*d = 0;
		return 1;
	}
	*d = field_to_date(s);
	return *d != 0;
}

static void filter_apply(void)
{
	long from, to;
	if (!date_field(F.o_from, &from) || !date_field(F.o_to, &to)) {
		form_alert(1, "[1][Dates should be DD/MM/YYYY,|or left empty for no limit.][ OK ]");
		return;
	}
	if (from && to && from > to) {
		long t = from;
		from = to;
		to = t;
	}
	if (!dlg_selected(&F.d, F.o_exp) && !dlg_selected(&F.d, F.o_inc)) {
		form_alert(1, "[1][Show spending, income|or both.][ OK ]");
		return;
	}
	if (from != filt.from || to != filt.to)
		filt.preset = (from || to) ? PERIOD_CUSTOM : PERIOD_ALL;
	filt.from = from;
	filt.to = to;
	filt.cat = (short)F.cat;
	str_copy(filt.text, dlg_text(&F.d, F.o_text), ITEMLEN);
	filt.show_exp = (short)dlg_selected(&F.d, F.o_exp);
	filt.show_inc = (short)dlg_selected(&F.d, F.o_inc);
	app_data_changed();
}

static void filter_button(DLG *d, short obj, short clicks)
{
	int i;
	(void)clicks;
	for (i = 0; i < 6; i++)
		if (obj == F.o_p[i]) {
			filter_preset(presets[i]);
			app_data_changed();
			return;
		}
	if (obj == F.o_apply)
		filter_apply();
	else if (obj == F.o_reset) {
		filter_reset();
		app_data_changed();
	} else if (obj == F.o_prev) {
		F.cat = F.cat <= -1 ? ncats - 1 : F.cat - 1;
		filter_show_cat();
	} else if (obj == F.o_next) {
		F.cat = F.cat >= ncats - 1 ? -1 : F.cat + 1;
		filter_show_cat();
	} else if (obj == F.o_cat) {
		int c = cat_popup(d, F.o_cat, F.cat, 1);
		if (c >= -1) {
			F.cat = c;
			filter_show_cat();
		}
	}
}

static void filter_refresh(WIN *w)
{
	(void)w;
	filter_load();
}

static void filter_destroy(WIN *w)
{
	(void)w;
	free(F.d.tree);
	F.d.tree = NULL;
	F.d.w = NULL;
}

void filter_open(void)
{
	TB tb;
	int root, i;
	WIN *w;
	if (win_bring(WT_FILTER))
		return;
	tb_init(&tb, 32);
	root = tb_root(&tb, CX(42), root_h(7));
	tb_string(&tb, root, CX(2), RY(0), "From:");
	F.o_from = tb_edit(&tb, root, CX(8), RY(0), DATE_T, DATE_V, 8);
	tb_string(&tb, root, CX(22), RY(0), "To:");
	F.o_to = tb_edit(&tb, root, CX(26), RY(0), DATE_T, DATE_V, 8);
	for (i = 0; i < 6; i++)
		F.o_p[i] = tb_button(&tb, root, CX(2 + (i % 3) * 13), RY(1 + i / 3), 12,
		                     pnames[i], OF_EXIT);
	tb_string(&tb, root, CX(2), RY(3), "Category:");
	F.o_prev = tb_button(&tb, root, CX(12), RY(3), 3, "\004", OF_TOUCHEXIT);
	F.o_cat = tb_boxtext(&tb, root, CX(16), RY(3), CATLEN + 2, "", OF_TOUCHEXIT);
	F.o_next = tb_button(&tb, root, CX(35), RY(3), 3, "\003", OF_TOUCHEXIT);
	tb_string(&tb, root, CX(2), RY(4), "Item has:");
	F.o_text = tb_edit(&tb, root, CX(12), RY(4), "____________________", "X", 20);
	tb_string(&tb, root, CX(2), RY(5), "Show:");
	F.o_exp = tb_button(&tb, root, CX(12), RY(5), 11, "Spending", 0);
	F.o_inc = tb_button(&tb, root, CX(25), RY(5), 11, "Income", 0);
	F.o_reset = tb_button(&tb, root, CX(2), RY(6) + 2, 10, "Reset", OF_EXIT);
	F.o_apply = tb_button(&tb, root, CX(28), RY(6) + 2, 11, "Apply", OF_EXIT | OF_DEFAULT);
	memset(&F.d, 0, sizeof(F.d));
	F.d.tree = tb_finish(&tb);
	if (!F.d.tree)
		return;
	F.d.button = filter_button;
	w = dlg_window(&F.d, WT_FILTER, " Filter ", 1);
	if (!w) {
		free(F.d.tree);
		F.d.tree = NULL;
		return;
	}
	w->icon = IC_FILTER;
	w->refresh = filter_refresh;
	w->destroy = filter_destroy;
	F.d.edit = F.o_from;
	filter_load();
	win_open(w, NULL);
	filter_load();
}

/* ================================================================== */
/* About window                                                        */
/* ================================================================== */

static DLG A;
static short a_ok;

static void about_button(DLG *d, short obj, short clicks)
{
	(void)clicks;
	if (obj == a_ok)
		win_close(d->w);
}

static void about_destroy(WIN *w)
{
	(void)w;
	free(A.tree);
	A.tree = NULL;
	A.w = NULL;
}

void about_open(void)
{
	TB tb;
	int root;
	char buf[64];
	WIN *w;
	if (win_bring(WT_ABOUT))
		return;
	tb_init(&tb, 12);
	root = tb_root(&tb, CX(40), root_h(8));
	tb_label(&tb, root, CX(2), RY(0), 36, APP_NAME " " APP_VERSION, col_select());
	tb_string(&tb, root, CX(2), RY(1), "Home accounts for GEM and MultiTOS.");
	tb_string(&tb, root, CX(2), RY(2), "Track spending by item, date and");
	tb_string(&tb, root, CX(2), RY(3), "category, and see where it goes.");
	sprintf(buf, "%d entries, %d categories", ntrans, ncats);
	tb_label(&tb, root, CX(2), RY(5), 36, buf, col_grid());
	sprintf(buf, "AES %x.%02x, %d colours", aes_ver >> 8, aes_ver & 0xff, ncolours);
	tb_label(&tb, root, CX(2), RY(6), 36, buf, col_grid());
	a_ok = (short)tb_button(&tb, root, CX(28), RY(7), 10, "OK", OF_EXIT | OF_DEFAULT);
	memset(&A, 0, sizeof(A));
	A.tree = tb_finish(&tb);
	if (!A.tree)
		return;
	A.button = about_button;
	w = dlg_window(&A, WT_ABOUT, " About EdCounts ", 0);
	if (!w) {
		free(A.tree);
		A.tree = NULL;
		return;
	}
	w->icon = IC_SUMMARY;
	w->destroy = about_destroy;
	win_open(w, NULL);
}
