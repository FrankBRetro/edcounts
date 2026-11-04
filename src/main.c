/*
 * EdCounts - home accounts for GEM and MultiTOS.
 * Start-up, event loop, menu commands and file handling.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <osbind.h>
#include "edcounts.h"

short ap_id, vdi_h, aes_ver;
short gl_wchar, gl_hchar, cw, ch;
short ncolours, nplanes, pix_w, pix_h;
short has_iconify, has_popup, has_3d;
GRECT desk;
OBJECT *menu_tree;

static int  quit;
static char inf_path[256];
static char fs_path[256];

/* ------------------------------------------------------------------ */
/* Settings file: remembers the last accounts file and period          */
/* ------------------------------------------------------------------ */

static void cur_dir(char *buf)
{
	int drv = Dgetdrv();
	buf[0] = (char)('A' + drv);
	buf[1] = ':';
	Dgetpath(buf + 2, 0);
	if (!buf[2] || buf[strlen(buf) - 1] != '\\')
		strcat(buf, "\\");
}

static void inf_save(void)
{
	FILE *f = fopen(inf_path, "w");
	if (!f)
		return;
	fprintf(f, "FILE=%s\nPERIOD=%d\nSORT=%d %d\n", doc_path, filt.preset, sort_key, sort_rev);
	fclose(f);
}

static void inf_load(char *file)
{
	FILE *f = fopen(inf_path, "r");
	char line[300];
	file[0] = 0;
	if (!f)
		return;
	while (fgets(line, sizeof(line), f)) {
		int n = (int)strlen(line);
		while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
			line[--n] = 0;
		if (!strncmp(line, "FILE=", 5))
			str_copy(file, line + 5, 255);
		else if (!strncmp(line, "PERIOD=", 7)) {
			int p = atoi(line + 7);
			if (p >= PERIOD_MONTH && p <= PERIOD_ALL)
				filter_preset(p);
		} else if (!strncmp(line, "SORT=", 5))
			sscanf(line + 5, "%d %d", &sort_key, &sort_rev);
	}
	fclose(f);
}

/* ------------------------------------------------------------------ */
/* File selector                                                       */
/* ------------------------------------------------------------------ */

static const char *base_name(const char *p)
{
	const char *b = strrchr(p, '\\');
	if (!b)
		b = strrchr(p, '/');
	return b ? b + 1 : p;
}

static int choose_file(char *out, const char *ext, const char *title, int saving)
{
	static char name[64];
	char *p;
	short button = 0, ok;

	if (!fs_path[0]) {
		if (doc_path[0]) {
			str_copy(fs_path, doc_path, 200);
			p = strrchr(fs_path, '\\');
			if (p)
				p[1] = 0;
		} else
			cur_dir(fs_path);
	}
	p = strrchr(fs_path, '\\');
	if (p)
		p[1] = 0;
	else
		strcat(fs_path, "\\");
	strcat(fs_path, "*.");
	strcat(fs_path, ext);

	if (saving) {
		const char *b = doc_path[0] ? base_name(doc_path) : "HOME.EDC";
		str_copy(name, b, 12);
		p = strrchr(name, '.');
		if (p)
			*p = 0;
		strcat(name, ".");
		strcat(name, ext);
	} else
		name[0] = 0;

	if (aes_ver >= 0x0140)
		ok = fsel_exinput(fs_path, name, &button, (char *)title);
	else
		ok = fsel_input(fs_path, name, &button);
	if (!ok || button != 1 || !name[0])
		return 0;
	strcpy(out, fs_path);
	p = strrchr(out, '\\');
	if (p)
		p[1] = 0;
	else
		out[0] = 0;
	strcat(out, name);
	if (!strchr(name, '.')) {
		strcat(out, ".");
		strcat(out, ext);
	}
	return 1;
}

static int save_as(void)
{
	char path[256];
	if (!choose_file(path, DEF_EXT, "Save accounts as", 1))
		return 0;
	graf_mouse(BUSYBEE, NULL);
	if (!data_save(path)) {
		graf_mouse(ARROW, NULL);
		form_alert(1, "[3][Could not save the file.|Is the disk full or|write protected?][ OK ]");
		return 0;
	}
	graf_mouse(ARROW, NULL);
	inf_save();
	app_update_titles();
	return 1;
}

static int save(void)
{
	if (!doc_path[0])
		return save_as();
	graf_mouse(BUSYBEE, NULL);
	if (!data_save(doc_path)) {
		graf_mouse(ARROW, NULL);
		form_alert(1, "[3][Could not save the file.|Is the disk full or|write protected?][ OK ]");
		return 0;
	}
	graf_mouse(ARROW, NULL);
	inf_save();
	app_update_titles();
	return 1;
}

/* ask about unsaved changes; returns 0 if the user cancels */
static int confirm_discard(void)
{
	char msg[160], name[16];
	if (!dirty)
		return 1;
	str_copy(name, doc_path[0] ? base_name(doc_path) : "Untitled", 12);
	sprintf(msg, "[2][Save changes to %s|before continuing?][Save|Discard|Cancel]", name);
	switch (form_alert(1, msg)) {
	case 1:
		return save();
	case 2:
		return 1;
	default:
		return 0;
	}
}

int app_quit_ok(void)
{
	return confirm_discard();
}

static void open_file(const char *path)
{
	int r;
	graf_mouse(BUSYBEE, NULL);
	r = data_load(path);
	graf_mouse(ARROW, NULL);
	if (r == 1) {
		inf_save();
	} else {
		form_alert(1, r < 0 ? "[3][That is not an EdCounts file.][ OK ]"
		                    : "[3][Could not open the file.][ OK ]");
		data_new();
	}
	app_data_changed();
}

/* ------------------------------------------------------------------ */
/* Shared notifications                                                */
/* ------------------------------------------------------------------ */

void app_update_titles(void)
{
	WIN *w = win_by_type(WT_LEDGER);
	char t[80];
	sprintf(t, " Ledger - %s%s ", doc_path[0] ? base_name(doc_path) : "Untitled",
	        dirty ? " *" : "");
	if (w && !w->iconified && strcmp(t, w->title))
		win_set_title(w, t);
	else if (w)
		str_copy(w->title, t, 79);
}

void app_data_changed(void)
{
	data_rebuild_view();
	win_refresh_all();
	menu_update_checks();
	app_update_titles();
}

/* ------------------------------------------------------------------ */
/* Commands                                                            */
/* ------------------------------------------------------------------ */

void do_command(int cmd)
{
	char path[256];
	WIN *w;

	switch (cmd) {
	case CMD_ABOUT:     about_open(); break;
	case CMD_NEW:
		if (confirm_discard()) {
			data_new();
			filter_reset();
			app_data_changed();
		}
		break;
	case CMD_OPEN:
		if (confirm_discard() && choose_file(path, DEF_EXT, "Open accounts", 0))
			open_file(path);
		break;
	case CMD_SAVE:      save(); break;
	case CMD_SAVEAS:    save_as(); break;
	case CMD_EXPORT:
		if (choose_file(path, "CSV", "Export entries to CSV", 1)) {
			graf_mouse(BUSYBEE, NULL);
			if (!data_export_csv(path)) {
				graf_mouse(ARROW, NULL);
				form_alert(1, "[3][Could not write the CSV file.][ OK ]");
			}
			graf_mouse(ARROW, NULL);
		}
		break;
	case CMD_SAMPLE:
		if (ntrans && form_alert(2, "[2][Replace the current entries|with a year of sample data?][Replace|Cancel]") != 1)
			break;
		if (!confirm_discard())
			break;
		data_sample();
		app_data_changed();
		break;
	case CMD_QUIT:
		if (app_quit_ok())
			quit = 1;
		break;
	case CMD_ENTRY:     entry_open(-1); break;
	case CMD_EDIT:
		if (ledger_selected() >= 0)
			entry_open(ledger_selected());
		break;
	case CMD_DELETE:    ledger_delete_selected(); break;
	case CMD_CATS:      cats_open(-1); break;
	case CMD_LEDGER:    ledger_open(); break;
	case CMD_SUMMARY:   summary_open(); break;
	case CMD_PIE:       graph_open(WT_PIE); break;
	case CMD_BARS:      graph_open(WT_BARS); break;
	case CMD_TREND:     graph_open(WT_TREND); break;
	case CMD_FILTER:    filter_open(); break;
	case CMD_P_MONTH:     filter_preset(PERIOD_MONTH); app_data_changed(); break;
	case CMD_P_LASTMONTH: filter_preset(PERIOD_LASTMONTH); app_data_changed(); break;
	case CMD_P_3MONTHS:   filter_preset(PERIOD_3MONTHS); app_data_changed(); break;
	case CMD_P_YEAR:      filter_preset(PERIOD_YEAR); app_data_changed(); break;
	case CMD_P_12MONTHS:  filter_preset(PERIOD_12MONTHS); app_data_changed(); break;
	case CMD_P_ALL:       filter_preset(PERIOD_ALL); app_data_changed(); break;
	case CMD_CYCLE:     win_cycle(); break;
	case CMD_CLOSEWIN:
		w = win_top();
		if (w && (!w->closing || w->closing(w)))
			win_close(w);
		break;
	case CMD_TILE:      win_tile(); break;
	case CMD_CLOSEALL:  win_close_all(); break;
	}
}

/* ------------------------------------------------------------------ */
/* Events                                                              */
/* ------------------------------------------------------------------ */

static void handle_message(short msg[8])
{
	switch (msg[0]) {
	case MN_SELECTED: {
		int cmd = menu_cmd_of(msg[4]);
		menu_tnormal(menu_tree, msg[3], 1);
		do_command(cmd);
		break;
	}
	case AP_TERM:
		if (app_quit_ok())
			quit = 1;
		else {
			short reply[8];
			memset(reply, 0, sizeof(reply));
			reply[0] = AP_TFAIL;
			reply[1] = 0;
			shel_write(SWM_AESMSG, 0, 0, (char *)reply, NULL);
		}
		break;
	default:
		win_message(msg);
		break;
	}
}

static void handle_key(short kr, short ks)
{
	int asc = kr & 0xff, scan = (kr >> 8) & 0xff;
	WIN *w;

	if (ks & K_CTRL) {
		int letter = 0, cmd;
		if (asc >= 1 && asc <= 26)
			letter = 'A' + asc - 1;
		else if (scan >= 0x02 && scan <= 0x0a)
			letter = '1' + scan - 0x02;
		else if (asc >= 'a' && asc <= 'z')
			letter = asc - 32;
		else if (asc >= 'A' && asc <= 'Z')
			letter = asc;
		cmd = menu_shortcut(letter);
		if (cmd != CMD_NONE) {
			do_command(cmd);
			return;
		}
	}
	w = win_top();
	if (w && !w->iconified && w->key && w->key(w, kr, ks))
		return;
	if (scan == 0x62)               /* Help */
		about_open();
}

static void handle_button(short mx, short my, short clicks, short ks)
{
	short wh = wind_find(mx, my);
	WIN *w;
	if (wh == 0) {
		desk_click(mx, my, clicks, ks);
		return;
	}
	w = win_by_handle(wh);
	if (!w || w->iconified || !w->click)
		return;
	if (win_top() != w) {
		wind_set(w->handle, WF_TOP, 0, 0, 0, 0);
		return;
	}
	w->click(w, mx, my, clicks, ks);
}

/* ------------------------------------------------------------------ */
/* Start-up and shut-down                                              */
/* ------------------------------------------------------------------ */

static void init_vdi(void)
{
	short work_in[11], work_out[57], ext[57], d, i, fh = 0;
	short wb, hb, cw0, ch0;

	vdi_h = graf_handle(&gl_wchar, &gl_hchar, &wb, &hb);
	for (i = 0; i < 10; i++)
		work_in[i] = 1;
	work_in[10] = 2;
	v_opnvwk(work_in, &vdi_h, work_out);
	ncolours = work_out[13];
	pix_w = work_out[3] > 0 ? work_out[3] : 1;
	pix_h = work_out[4] > 0 ? work_out[4] : 1;
	vq_extnd(vdi_h, 1, ext);
	nplanes = ext[4];
	if (nplanes > 8)
		ncolours = 256;

	if (aes_ver >= 0x0400 || appl_find("?AGI") >= 0) {
		short o1, o2, o3, o4;
		if (appl_getinfo(0, &o1, &o2, &o3, &o4))
			fh = o1;
		if (appl_getinfo(AES_WINDOW, &o1, &o2, &o3, &o4))
			has_iconify = (o3 & 1) || (o1 & 0x80);
		if (appl_getinfo(9, &o1, &o2, &o3, &o4))
			has_popup = o2 != 0;
	}
	if (aes_ver >= 0x0330)
		has_popup = 1;
	has_3d = aes_ver >= 0x0340;
	if (fh <= 0)
		fh = gl_hchar >= 16 ? 13 : 6;
	vst_height(vdi_h, fh, &cw0, &ch0, &cw, &ch);
	if (cw <= 0)
		cw = gl_wchar;
	if (ch <= 0)
		ch = gl_hchar;
	vst_alignment(vdi_h, 0, 5, &d, &d);      /* left, top */
	vst_font(vdi_h, 1);
	vsl_ends(vdi_h, 0, 0);
}

int main(int argc, char *argv[])
{
	short msg[8], mx, my, mb, ks, kr, clicks, ev;
	char last[256];

	ap_id = appl_init();
	if (ap_id < 0)
		return 1;
	aes_ver = aes_global[0];
	init_vdi();
	wind_get_grect(0, WF_WORKXYWH, &desk);
	graf_mouse(BUSYBEE, NULL);

	if (aes_ver >= 0x0400) {
		menu_register(ap_id, "  EdCounts ");
		shel_write(SWM_NEWMSG, 1, 0, NULL, NULL);   /* we understand AP_TERM */
	}

	cur_dir(inf_path);
	strcat(inf_path, "EDCOUNTS.INF");
	data_init();
	inf_load(last);
	if (argc > 1)
		str_copy(last, argv[1], 255);
	if (last[0]) {
		FILE *f = fopen(last, "r");
		if (f) {
			fclose(f);
			if (data_load(last) != 1)
				data_new();
		}
	}
	data_rebuild_view();

	menu_tree = menu_create();
	if (menu_tree)
		menu_bar(menu_tree, MENU_INSTALL);
	desk_init();
	graf_mouse(ARROW, NULL);
	ledger_open();
	app_data_changed();

	while (!quit) {
		ev = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD, 2, 1, 1,
		                0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		                msg, 0L, &mx, &my, &mb, &ks, &kr, &clicks);
		if (ev & MU_MESAG)
			handle_message(msg);
		if (ev & MU_KEYBD)
			handle_key(kr, ks);
		if (ev & MU_BUTTON)
			handle_button(mx, my, clicks, ks);
	}

	inf_save();
	win_close_all();
	desk_exit();
	if (menu_tree)
		menu_bar(menu_tree, MENU_REMOVE);
	v_clsvwk(vdi_h);
	appl_exit();
	return 0;
}
