/*
 * EdCounts - home accounts for GEM / MultiTOS
 * Common definitions.
 *
 * Build with m68k-atari-mint-gcc + mintlib + gemlib (see Makefile).
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#ifndef EDCOUNTS_H
#define EDCOUNTS_H

#include <gem.h>

#define APP_NAME     "EdCounts"
#define APP_VERSION  "1.0"
#define FILE_MAGIC   "EDCOUNTS 1"
#define DEF_EXT      "EDC"

/* ------------------------------------------------------------------ */
/* Data model                                                          */
/* ------------------------------------------------------------------ */

#define ITEMLEN   30
#define NOTELEN   30
#define CATLEN    16
#define MAXCATS   40
#define NHUES     15

#define TF_INCOME 0x0001

typedef struct {
	long  date;                 /* yyyymmdd                          */
	long  amount;               /* pence, always positive            */
	short cat;                  /* index into cats[]                 */
	short flags;                /* TF_INCOME                         */
	char  item[ITEMLEN + 1];
	char  note[NOTELEN + 1];
} TRANS;

typedef struct {
	char  name[CATLEN + 1];
	short hue;                  /* 0..NHUES-1, mapped to colour/fill */
	long  budget;               /* monthly budget, pence (0 = none)  */
} CATEGORY;

typedef struct {
	long  from, to;             /* yyyymmdd, 0 = open                */
	short cat;                  /* -1 = all categories               */
	short show_exp, show_inc;
	short preset;               /* PERIOD_xxx last applied           */
	char  text[ITEMLEN + 1];    /* item/note contains (no case)      */
} FILTER;

enum { PERIOD_CUSTOM, PERIOD_MONTH, PERIOD_LASTMONTH, PERIOD_3MONTHS,
       PERIOD_YEAR, PERIOD_12MONTHS, PERIOD_ALL };

enum { SORT_DATE, SORT_CAT, SORT_ITEM, SORT_AMOUNT };

extern TRANS    *trans;
extern int       ntrans;
extern CATEGORY  cats[MAXCATS];
extern int       ncats;
extern FILTER    filt;
extern int      *view;          /* filtered + sorted indices into trans */
extern int       nview;
extern int       sort_key, sort_rev;
extern int       dirty;
extern char      doc_path[256];
extern char      currency[4];

void  data_init(void);
void  data_new(void);
void  data_sample(void);
int   data_load(const char *path);
int   data_save(const char *path);
int   data_export_csv(const char *path);
void  data_rebuild_view(void);
int   data_add(const TRANS *t);
void  data_update(int idx, const TRANS *t);
void  data_delete(int idx);
int   trans_matches(const TRANS *t);

int   cat_add(const char *name, int hue, long budget);
void  cat_delete(int c, int moveto);
int   cat_find(const char *name);
int   cat_usage(int c, long *total);

void  filter_reset(void);
void  filter_preset(int preset);
void  filter_describe(char *buf);          /* human readable, < 80 chars */

/* totals over the current view */
void  view_totals(long *spent, long *income);
void  view_cat_totals(long spent[MAXCATS], long income[MAXCATS]);

/* helpers */
void  fmt_money(long pence, char *buf);
void  fmt_money_short(long pence, char *buf);
int   parse_money(const char *s, long *pence);
void  fmt_date(long d, char *buf);           /* dd/mm/yyyy        */
void  date_to_field(long d, char *buf);      /* ddmmyyyy (8 digits)*/
long  field_to_date(const char *s);          /* 0 if invalid      */
long  today(void);
int   valid_date(long d);
int   days_in_month(int y, int m);
long  month_first(long d);
long  month_last(long d);
long  month_add(long d, int n);              /* first of month +n */
int   months_spanned(long from, long to);
const char *month_name(int m);               /* 1..12 -> "Jan"    */
int   str_icontains(const char *hay, const char *needle);
void  str_copy(char *dst, const char *src, int max);

/* ------------------------------------------------------------------ */
/* GEM side                                                            */
/* ------------------------------------------------------------------ */

extern short ap_id, vdi_h, aes_ver;
extern short gl_wchar, gl_hchar;     /* AES character cell         */
extern short cw, ch;                 /* VDI text cell              */
extern short ncolours, nplanes;
extern short pix_w, pix_h;           /* pixel size in microns      */
extern short has_iconify, has_popup, has_3d;
extern GRECT desk;
extern OBJECT *menu_tree;

/* commands (menu items, desktop icons, shortcuts) */
enum {
	CMD_NONE, CMD_ABOUT,
	CMD_NEW, CMD_OPEN, CMD_SAVE, CMD_SAVEAS, CMD_EXPORT, CMD_SAMPLE, CMD_QUIT,
	CMD_ENTRY, CMD_EDIT, CMD_DELETE, CMD_CATS,
	CMD_LEDGER, CMD_SUMMARY, CMD_PIE, CMD_BARS, CMD_TREND, CMD_FILTER,
	CMD_P_MONTH, CMD_P_LASTMONTH, CMD_P_3MONTHS, CMD_P_YEAR, CMD_P_12MONTHS,
	CMD_P_ALL,
	CMD_CYCLE, CMD_CLOSEWIN, CMD_TILE, CMD_CLOSEALL,
	CMD_COUNT
};

void  do_command(int cmd);
void  app_data_changed(void);         /* data or filter changed      */
void  app_update_titles(void);
int   app_quit_ok(void);

/* menu.c */
OBJECT *menu_create(void);
int   menu_cmd_of(int obj);
int   menu_shortcut(int ascii_ctrl_letter);
void  menu_update_checks(void);

/* window.c */
enum { WT_LEDGER = 1, WT_ENTRY, WT_CATS, WT_FILTER, WT_PIE, WT_BARS,
       WT_TREND, WT_SUMMARY, WT_ABOUT };

typedef struct win WIN;
struct win {
	WIN   *next;
	short  handle, type, kind;
	short  iconified;
	short  opened;
	short  icon;                     /* desktop icon used when iconified */
	GRECT  saved;                    /* outer rect before iconify       */
	char   title[80];
	char   info[128];
	/* line-based vertical scrolling (if line_h > 0) */
	long   top_line, total_lines;
	short  line_h, header_h;
	void (*draw)(WIN *w, const GRECT *work, const GRECT *clip);
	void (*click)(WIN *w, short mx, short my, short clicks, short kstate);
	int  (*key)(WIN *w, short kr, short ks);
	void (*refresh)(WIN *w);         /* data changed                    */
	void (*resized)(WIN *w);
	void (*topped)(WIN *w, int on);
	int  (*closing)(WIN *w);         /* return 0 to keep window open    */
	void (*destroy)(WIN *w);         /* window has been closed          */
	void  *data;
};

WIN  *win_create(int type, int kind, const char *title, short ww, short wh);
int   win_open(WIN *w, const GRECT *where);
void  win_close(WIN *w);
void  win_close_all(void);
WIN  *win_by_handle(short h);
WIN  *win_by_type(int type);
WIN  *win_top(void);
int   win_bring(int type);               /* top existing, 1 if found   */
void  win_work(WIN *w, GRECT *r);
void  win_redraw(WIN *w, const GRECT *area);
void  win_redraw_work(WIN *w);
void  win_set_title(WIN *w, const char *t);
void  win_set_info(WIN *w, const char *t);
void  win_set_lines(WIN *w, long total);
void  win_scroll_to(WIN *w, long line);
int   win_visible_lines(WIN *w);
void  win_refresh_all(void);
int   win_message(short msg[8]);
void  win_cycle(void);
void  win_tile(void);
void  win_default_place(GRECT *outer, short w, short h);

/* dialog.c : non-modal dialogs living in windows */
typedef struct {
	OBJECT *tree;
	int     n, max;
	char   *arena;      /* strings/TEDINFOs live after the objects, */
	int     aused, asize;   /* so one free(tree) releases the lot   */
} TB;

void   tb_init(TB *tb, int max);
void  *tb_alloc(TB *tb, int size);
char  *tb_strdup(TB *tb, const char *s, int room);
int    tb_root(TB *tb, short w, short h);
int    tb_add(TB *tb, int parent, short type, unsigned short flags,
              unsigned short state, long spec, short x, short y, short w, short h);
int    tb_string(TB *tb, int parent, short x, short y, const char *s);
int    tb_label(TB *tb, int parent, short x, short y, short w, const char *s, short colour);
int    tb_button(TB *tb, int parent, short x, short y, short w, const char *s,
                 unsigned short flags);
int    tb_edit(TB *tb, int parent, short x, short y, const char *tmplt,
               const char *valid, int len);
int    tb_ibox(TB *tb, int parent, short x, short y, short w, short h);
int    tb_framebox(TB *tb, int parent, short x, short y, short w, short h);
int    tb_boxtext(TB *tb, int parent, short x, short y, short w, const char *s,
                  unsigned short flags);
OBJECT *tb_finish(TB *tb);

/* dialog layout units */
#define CX(n)   ((short)((n) * gl_wchar))
#define ROWH    ((short)(gl_hchar + gl_hchar / 2 + 4))
#define RY(r)   ((short)(gl_hchar / 2 + 4 + (r) * ROWH))

typedef struct dlg DLG;
struct dlg {
	WIN    *w;
	OBJECT *tree;
	short   edit;       /* focused editable object, 0 = none */
	short   cpos;       /* cursor position in text           */
	void  (*button)(DLG *d, short obj, short clicks);
	void  (*changed)(DLG *d, short obj);
	void  (*postdraw)(DLG *d, const GRECT *clip);
	void   *user;
};

WIN   *dlg_window(DLG *d, int type, const char *title, int with_info);
void   dlg_set_focus(DLG *d, short obj);
void   dlg_redraw_obj(DLG *d, short obj);
char  *dlg_text(DLG *d, short obj);
void   dlg_set_text(DLG *d, short obj, const char *s);
void   dlg_set_state(DLG *d, short obj, unsigned short st, int on, int redraw);
int    dlg_selected(DLG *d, short obj);
void   dlg_obj_screen(DLG *d, short obj, GRECT *r);
int    cat_popup(DLG *d, short anchor_obj, int current, int allow_all);

/* desktop.c */
enum { IC_ENTRY, IC_LEDGER, IC_CATS, IC_PIE, IC_BARS, IC_TREND, IC_SUMMARY,
       IC_FILTER, IC_SAVE, IC_OPEN, IC_COUNT };
void  desk_init(void);
void  desk_exit(void);
int   desk_click(short mx, short my, short clicks, short kstate);
void  desk_draw_icon(int icon, const GRECT *work, const GRECT *clip);

/* vdiutil.c */
void  vdi_clip(const GRECT *r);
void  vdi_noclip(void);
void  vdi_fill(const GRECT *r, short colour);
void  vdi_fill_pattern(const GRECT *r, short interior, short style, short colour);
void  vdi_frame(short x, short y, short w, short h, short colour);
void  vdi_line(short x1, short y1, short x2, short y2, short colour);
void  vdi_text(short x, short y, const char *s, short colour);
void  vdi_text_right(short x, short y, const char *s, short colour);
void  vdi_text_fit(short x, short y, short maxw, const char *s, short colour);
void  vdi_bold(int on);
void  hue_fill(int hue, short *interior, short *style, short *colour);
void  vdi_swatch(short x, short y, short w, short h, int hue);
short col_text(void);
short col_header(void);
short col_select(void);
short col_select_text(void);
short col_income(void);
short col_alert(void);
short col_grid(void);
void  vdi_header_fill(const GRECT *r);

/* window modules */
void  ledger_open(void);
int   ledger_selected(void);         /* trans index or -1             */
void  ledger_delete_selected(void);
void  entry_open(int trans_idx);     /* -1 = new                      */
void  entry_on_delete(int idx);
void  cats_open(int c);
void  filter_open(void);
void  graph_open(int type);          /* WT_PIE, WT_BARS, WT_TREND     */
void  summary_open(void);
void  about_open(void);

#endif
