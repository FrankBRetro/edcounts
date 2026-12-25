/* EdCounts, home accounts for the Atari. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef EDCOUNTS_H
#define EDCOUNTS_H
#include "FORMS.H"
#include <formlow.h>
#include <chart.h>
#include <date.h>
#include <draw.h>
#include <drag.h>
#include <easy.h>
#include <folder.h>
#include <share.h>
#include <table.h>
#include <toolbar.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the accounts: DATA.C. It draws nothing ---- */
enum { ITEMLEN = 30, NOTELEN = 30, CATLEN = 16, MAXCATS = 40, NHUES = 15 };
enum { TF_INCOME = 1 };
typedef struct TRANS
{
    long date;                                  /* yyyymmdd */
    long amount;                                /* pence, always positive */
    short cat;                                  /* which of cats[] */
    short flags;                                /* TF_INCOME */
    char item[ITEMLEN + 1];
    char note[NOTELEN + 1];
} TRANS;
typedef struct CATEGORY
{
    char name[CATLEN + 1];
    short hue;                                  /* 0 to NHUES - 1 */
    long budget;                                /* pence for a month; 0: none */
} CATEGORY;
typedef struct FILTER
{
    long from, to;                              /* yyyymmdd; 0: open */
    short cat;                                  /* -1: all */
    short show_exp, show_inc;
    short preset;                               /* the period that was chosen */
    char text[ITEMLEN + 1];                     /* the item or note has it */
} FILTER;
enum { PERIOD_MONTH, PERIOD_LASTMONTH, PERIOD_3MONTHS, PERIOD_YEAR, PERIOD_12MONTHS, PERIOD_ALL, PERIOD_CUSTOM };          /* as the lines of the box in the window */
enum { SORT_DATE, SORT_CAT, SORT_ITEM, SORT_AMOUNT };

extern TRANS *trans;
extern int ntrans;
extern CATEGORY cats[MAXCATS];
extern int ncats;
extern FILTER filt;
extern int *view;                               /* the entries that the filter lets through, sorted */
extern int nview, sort_key, sort_rev, dirty;
extern char currency[4];

void data_init(void);
void data_new(void);
void data_sample(void);
int  data_load(const char *path);               /* 0: it can't be read; -1: it is something else. Then what was there stays */
char *data_text(long *size);                    /* the file */
char *data_csv(long *size);                     /* the view */
int  data_import(char *text);                   /* from such a table: how many, or -1. The text is changed */
void data_rebuild_view(void);
int  data_add(const TRANS *t);                  /* its number, or -1 */
void data_update(int n, const TRANS *t);
void data_delete(int n);
int  cat_add(const char *name, int hue, long budget);         /* -1: there are too many */
void cat_delete(int c, int moveto);
int  cat_find(const char *name);
int  cat_usage(int c, long *total);
void filter_reset(void);
void filter_preset(int preset);
void filter_describe(char *buf);                /* less than 100 letters */
void view_totals(long *spent, long *income);
void view_cat_totals(long *spent, long *income);        /* MAXCATS each */
void view_period(long *from, long *to);         /* the filter's, or from the first entry to the last one */

void fmt_money(long pence, char *buf);
void fmt_money_short(long pence, char *buf);
int  parse_money(const char *s, long *pence);
void fmt_date(long d, char *buf);               /* 2026-12-25 */
long date_of(const char *s);                    /* the other way round, and 25.12.2026 or 25/12/2026; 0: it is none */
long today(void);
long to_day(long d);                            /* as DATE.H counts days */
long from_day(long day);
long month_first(long d);
long month_last(long d);
long month_add(long d, int n);
int  months_spanned(long from, long to);
const char *month_name(int m);
int  str_icontains(const char *hay, const char *needle);
void str_copy(char *dst, const char *src, int max);

/* ---- MAIN.C ---- */
extern char book_path[140];
void changed(void);                             /* the entries or categories are others: everything is shown again, and saved in a moment */
void show_all(void);                            /* only the filter is another */
int  store(void);                               /* 0: it can't be written */
void choose_category(int c);                    /* the filter, and the list comes to the front */
void choose_period(int preset);
void choose_dates(long from, long to);
void look_for(const char *text);
int  bring(const char *path, int say);
int  export_to(const char *path);
char *cat_names(int all);                       /* the lines of a combo box; free it */
void cat_look(int c, short *color, short *pattern);

extern int chosen;                              /* the entry that is picked in the list, or -1 */
void choose(int n);
void delete_entry(int n);
void undo_category(int c, int moveto);          /* a category was deleted: also for the entry that can come back */
long shown_amount(const TRANS *t);              /* with a minus if it was spent */

/* ---- ENTRY.C: the window for an entry, and the categories ---- */
void entry_show(int n);                         /* -1: a new one */
void entry_again(void);                         /* the categories or the entry are others */
void entry_gone(int n);                         /* an entry was deleted */
void cats_show(void);
void cats_again(void);

/* ---- CHARTS.C ---- */
enum { C_PIE, C_BARS, C_MONTHS };
void chart_show(int kind);
void chart_again(void);                         /* if it is open */
int  chart_file(int kind, const char *path);    /* a GEM metafile */
void summary_show(void);
void summary_again(void);

/* ---- PORT.C ---- */
void port_open(void);
#endif
