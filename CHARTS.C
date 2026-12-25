/* EdCounts: the charts and the summary. They show what the filter of the list lets through.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "EDCOUNTS.H"
#include <meta.h>

static CHART chart;                             /* where things are, for clicks */
static CHARTITEM items[MAXCATS];
static int item_cat[MAXCATS], nitems, kind, months;
static long first_month, *cells, *incomes;      /* cells: a line of months for each item */
static long spent[MAXCATS], income[MAXCATS];
enum { MOST_MONTHS = 36 };

static char *money(long v, int brief, char *b)
{
    if (brief)
    {
        fmt_money_short(v, b);
    }
    else
    {
        fmt_money(v, b);
    }
    return b;
}

static int by_value(const void *a, const void *b)
{
    const CHARTITEM *x = &items[*(const int *)a], *y = &items[*(const int *)b];
    return x->value < y->value ? 1 : x->value > y->value ? -1 : 0;
}

/* what is shown: the biggest one first */
static void gather(int k)
{
    static CHARTITEM sorted[MAXCATS];
    int order[MAXCATS], cat[MAXCATS], c, i, n, incoming = !filt.show_exp;
    long from, to;
    data_rebuild_view();
    view_cat_totals(spent, income);
    view_period(&from, &to);
    n = months_spanned(from, to);
    n = n < 1 ? 1 : n;
    nitems = 0;
    for (c = 0; c < ncats; c++)
    {
        long v = incoming ? income[c] : spent[c];
        if (v > 0 || (k == C_BARS && cats[c].budget && !incoming && (filt.cat < 0 || filt.cat == c)))
        {
            CHARTITEM *t = &items[nitems];
            t->name = cats[c].name;
            t->value = v;
            t->mark = incoming ? 0 : cats[c].budget * n;
            cat_look(c, &t->color, &t->pattern);
            item_cat[nitems] = c;
            order[nitems] = nitems;
            nitems++;
        }
    }
    qsort(order, nitems, sizeof *order, by_value);
    for (i = 0; i < nitems; i++)
    {
        sorted[i] = items[order[i]];
        cat[i] = item_cat[order[i]];
    }
    for (i = 0; i < nitems && app_colours < 16; i++)     /* few patterns: those beside each other differ, whatever the category's colour is */
    {
        chart_color(i, &sorted[i].color, &sorted[i].pattern);
    }
    memcpy(items, sorted, nitems * sizeof *items);
    memcpy(item_cat, cat, nitems * sizeof *cat);
    if (k != C_MONTHS)
    {
        return;
    }
    months = n > MOST_MONTHS ? MOST_MONTHS : n;     /* the last ones */
    first_month = month_add(to, 1 - months);
    free(cells);
    free(incomes);
    cells = calloc((long)MAXCATS * MOST_MONTHS, sizeof *cells);
    incomes = calloc(MOST_MONTHS, sizeof *incomes);
    if (!cells || !incomes)
    {
        nitems = 0;
        return;
    }
    for (i = 0; i < nview; i++)
    {
        const TRANS *t = &trans[view[i]];
        int m = t->date < first_month ? -1 : months_spanned(first_month, t->date) - 1;
        if (m < 0 || m >= months)
        {
            continue;
        }
        if (t->flags & TF_INCOME)
        {
            incomes[m] += t->amount;
        }
        if (!(t->flags & TF_INCOME) == !incoming)
        {
            cells[(long)t->cat * MOST_MONTHS + m] += t->amount;
        }
    }
}

static long cell_of(int item, int m)
{
    return cells[(long)item_cat[item] * MOST_MONTHS + m];
}

static char *month_label(int m, char *b)
{
    long d = month_add(first_month, m);
    if (months > 12)
    {
        sprintf(b, "%.3s %02ld", month_name((int)(d / 100 % 100)), d / 10000 % 100);
    }
    else
    {
        sprintf(b, "%.3s", month_name((int)(d / 100 % 100)));
    }
    return b;
}

static void title(char *b)
{
    static const char *const what[] = { "spent", "spent and budget", "month by month" };
    filter_describe(b);
    sprintf(b + strlen(b), ": %s", !filt.show_exp ? "income" : what[kind]);
}

static void picture(CHART *t, int w, int h)
{
    if (!nitems)
    {
        draw_color(BLACK);
        draw_text(8, 8, "There is nothing to show in this period.");
        if (t)
        {
            t->n = 0;
        }
    }
    else if (kind == C_PIE)
    {
        chart_pie(t, w, h, items, nitems, money);
    }
    else if (kind == C_BARS)
    {
        chart_bars(t, w, h, items, nitems, money);
    }
    else
    {
        chart_columns(t, w, h, items, nitems, months, cell_of, month_label, filt.show_inc && filt.show_exp ? incomes : NULL, "Income", money);
    }
}

void on_chart_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    (void)f;
    ctl_rect(c, &r);
    picture(&chart, r.w, r.h);
}

static void refresh(void)
{
    char b[130];
    gather(kind);
    title(b);
    ctl_set_text(&chart_line, b);
    ctl_set(&chart_bar, kind);
    ctl_redraw(&chart_picture);
}

void chart_show(int k)
{
    kind = k;
    refresh();
    form_show(&frm_chart);
}

void chart_again(void)
{
    if (frm_chart.win)
    {
        refresh();
    }
}

/* a double click shows what is behind it in the list */
void on_chart_click(FORM *f, CONTROL *c)
{
    int i;
    (void)c;
    if (f->clicks < 2 || !nitems)
    {
        return;
    }
    i = chart_at(&chart, (int)f->x, (int)f->y);
    if (i < 0)
    {
        return;
    }
    if (kind == C_MONTHS)
    {
        long d = month_add(first_month, i);
        choose_dates(month_first(d), month_last(d));
        form_show(&frm_main);
    }
    else
    {
        choose_category(item_cat[i]);
    }
}

int chart_file(int k, const char *path)
{
    int was = kind, ok = 0;
    kind = k;
    gather(k);
    if (nitems && meta_begin(path, 480, 270))
    {
        char b[130];
        title(b);
        draw_color(BLACK);
        draw_text(4, 0, b);
        picture(NULL, 480, 270);
        ok = meta_end();
    }
    kind = was;
    if (frm_chart.win)
    {
        gather(kind);
    }
    return ok;
}

void on_chart_bar(FORM *f, CONTROL *c)
{
    char p[140] = "CHART.GEM";
    int i = (int)ctl_value(c);
    (void)f;
    if (i < 3)
    {
        kind = i;
        refresh();
        return;
    }
    if (!nitems)
    {
        app_say("There is nothing to show in this period.");
    }
    else if (i == 4)
    {
        if (!clip_clear() || !chart_file(kind, clip_path("GEM", p)))
        {
            app_say("The clipboard can't be written.");
        }
    }
    else if (i == 5 && file_pick(p, "Save the chart as a GEM drawing", "*.GEM") && *file_name(p) && (!file_exists(p) || app_yes("This file is there already. Replace it?")))
    {
        if (chart_file(kind, p))
        {
            share_changed(p);
        }
        else
        {
            app_say("The file can't be written.");
        }
    }
}

/* ---- the summary ---- */

typedef struct SUM
{
    long key;                                   /* the category, an entry with this item, or the month */
    long n, out, in;
} SUM;
static SUM *sums;
static int nsums;

/* by item: entries with the same one beside each other */
static int by_item(const void *a, const void *b)
{
    return stricmp(trans[*(const int *)a].item, trans[*(const int *)b].item);
}

static void count(SUM *s, const TRANS *t)
{
    s->n++;
    if (t->flags & TF_INCOME)
    {
        s->in += t->amount;
    }
    else
    {
        s->out += t->amount;
    }
}

static void add_up(int how)
{
    int i, *order = NULL;
    free(sums);
    nsums = 0;
    sums = calloc((how ? nview : MAXCATS) + 1, sizeof *sums);
    if (how == 1)
    {
        order = malloc((nview + 1) * sizeof *order);
    }
    if (!sums || (how == 1 && !order))
    {
        free(order);
        return;
    }
    if (how == 0)
    {
        for (i = 0; i < nview; i++)
        {
            count(&sums[trans[view[i]].cat], &trans[view[i]]);
        }
        for (i = 0; i < ncats; i++)
        {
            if (sums[i].n)
            {
                sums[nsums] = sums[i];
                sums[nsums++].key = i;
            }
        }
    }
    else if (how == 1)
    {
        memcpy(order, view, nview * sizeof *order);
        qsort(order, nview, sizeof *order, by_item);
        for (i = 0; i < nview; i++)
        {
            if (!i || by_item(&order[i - 1], &order[i]))
            {
                sums[nsums++].key = order[i];
            }
            count(&sums[nsums - 1], &trans[order[i]]);
        }
    }
    else
    {
        for (i = 0; i < nview; i++)
        {
            const TRANS *t = &trans[view[i]];
            long m = month_first(t->date);
            int k = nsums;
            while (k && sums[k - 1].key > m)
            {
                k--;
            }
            if (!k || sums[k - 1].key != m)
            {
                memmove(&sums[k + 1], &sums[k], (nsums - k) * sizeof *sums);
                memset(&sums[k], 0, sizeof *sums);
                sums[k].key = m;
                nsums++;
                k++;
            }
            count(&sums[k - 1], t);
        }
    }
    free(order);
}

static void sum_row(char *b, const char *name, const SUM *s, long budget)
{
    char o[24] = "", i[24] = "", g[24] = "";
    if (s->out)
    {
        fmt_money(s->out, o);
    }
    if (s->in)
    {
        fmt_money(s->in, i);
    }
    if (budget)
    {
        fmt_money(budget, g);
    }
    sprintf(b, "%s\t%ld\t%s\t%s\t%s", name, s->n, o, i, g);
}

static void summary_fill(void)
{
    static const char *const heads[] = { "Category:18\nTimes:6>\nSpent:12>\nIncome:12>\nBudget:12>", "Item:24\nTimes:6>\nSpent:12>\nIncome:12>", "Month:12\nTimes:6>\nSpent:12>\nIncome:12>\nLeft:12>" };
    static int shown = -1;
    int how = (int)ctl_value(&summary_what), i, n, down, by;
    long from, to;
    char b[160], name[50];
    how = how < 0 ? 0 : how;
    add_up(how);
    view_period(&from, &to);
    n = months_spanned(from, to);
    if (how != shown)
    {
        table_columns(&summary_list, heads[how]);
        shown = how;
    }
    by = table_sorted(&summary_list, &down);
    table_clear(&summary_list);
    for (i = 0; i < nsums; i++)
    {
        const SUM *s = &sums[i];
        long last = 0;
        int color = BLACK;
        if (how == 0)
        {
            short c, p;
            cat_look((int)s->key, &c, &p);
            strcpy(table_swatch(name, c, p), cats[s->key].name);
            last = cats[s->key].budget * n;
            color = last && s->out > last ? RED : BLACK;
        }
        else if (how == 1)
        {
            strcpy(name, trans[s->key].item);
        }
        else
        {
            sprintf(name, "%04ld-%02ld", s->key / 10000, s->key / 100 % 100);
            last = s->in - s->out;
            color = last < 0 ? RED : BLACK;
        }
        sum_row(b, name, s, last);
        if (table_add(&summary_list, b, color, i) < 0)
        {
            break;
        }
    }
    if (by >= 0)
    {
        table_sort(&summary_list, by, down);
    }
    ctl_redraw(&summary_list);
    filter_describe(b);
    ctl_set_text(&summary_line, b);
}

void summary_show(void)
{
    summary_fill();
    form_show(&frm_summary);
}

void summary_again(void)
{
    if (frm_summary.win)
    {
        summary_fill();
    }
}

void on_summary_tab(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    summary_fill();
}

/* a double click: the entries that are counted there */
void on_summary_open(FORM *f, CONTROL *c)
{
    long row = ctl_value(c), i;
    int how = (int)ctl_value(&summary_what);
    (void)f;
    if (row < 0)
    {
        return;
    }
    i = table_tag(c, (int)row);
    if (i < 0 || i >= nsums)
    {
        return;
    }
    if (how == 1)
    {
        char b[ITEMLEN + 1];
        strcpy(b, trans[sums[i].key].item);
        look_for(b);
        form_show(&frm_main);
    }
    else if (how == 2)
    {
        long m = sums[i].key;
        choose_dates(m, month_last(m));
        form_show(&frm_main);
    }
    else
    {
        choose_category((int)sums[i].key);
    }
}
