/* The port for scripts and other programs, "EDCOUNTS". Money is written 12.50, days 2026-12-25; a category is its name.
 *   ADD date|item|amount[|category[|note]]         spent; the answer is its number. date may be empty: today. Without a category the item's last one is taken
 *   INCOME date|item|amount[|category[|note]]      the same for what comes in
 *   LIST            what the window shows, a line each: number|date|category|item|amount|note         COUNT: how many
 *   GET n           one of them         DELETE n
 *   TOTAL [category]       what was spent of what is shown, or of it in one category          EARNED: the income          LEFT: income less spent
 *   PERIOD month|lastmonth|3months|year|12months|all, or two days         CATEGORY [name]         SEARCH [text]         EVERYTHING: no filter
 *   CATEGORIES      name|budget, a line each        BUDGET name|amount: for a month; makes the category if need be
 *   CHART pie|bars|months path                      writes a GEM drawing               SHOW pie|bars|months|summary: opens the window
 *   OPEN path       IMPORT path       EXPORT path        SAVE
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "EDCOUNTS.H"
#include <strex.h>

static char *out;
static long used, room;

static void add(const char *s)
{
    long n = strlen(s);
    if (used + n + 2 > room)
    {
        char *q = realloc(out, room = (room + n) * 3 / 2 + 400);
        if (!q)
        {
            return;
        }
        out = q;
    }
    if (used)
    {
        out[used++] = '\n';
    }
    strcpy(out + used, s);
    used += n;
}

static long given(void)
{
    strex_result(out ? out : "");
    free(out);
    out = NULL;
    used = room = 0;
    return STREX_OK;
}

static int is(const char *a, const char *b)
{
    return !stricmp(a, b);
}

static long number(long n)
{
    char b[16];
    sprintf(b, "%ld", n);
    strex_result(b);
    return STREX_OK;
}

static long amount(long pence)
{
    char b[24];
    sprintf(b, "%s%ld.%02ld", pence < 0 ? "-" : "", labs(pence) / 100, labs(pence) % 100);
    strex_result(b);
    return STREX_OK;
}

/* the next part of a text with bars */
static char *part(char **s)
{
    char *p = *s, *e = strchr(p, '|');
    if (e)
    {
        *e = 0;
        *s = e + 1;
    }
    else
    {
        *s = p + strlen(p);
    }
    p += strspn(p, " ");
    e = p + strlen(p);
    while (e > p && e[-1] == ' ')
    {
        *--e = 0;
    }
    return p;
}

static void line_of(int i, char *b)
{
    const TRANS *t = &trans[i];
    long a = shown_amount(t);
    char d[16];
    fmt_date(t->date, d);
    sprintf(b, "%d|%s|%s|%s|%s%ld.%02ld|%s", i + 1, d, cats[t->cat].name, t->item, a < 0 ? "-" : "", labs(a) / 100, labs(a) % 100, t->note);
}

static long new_entry(char *arg, int income)
{
    TRANS t;
    char *s;
    int i;
    memset(&t, 0, sizeof t);
    s = part(&arg);
    t.date = *s ? date_of(s) : today();
    if (!t.date)
    {
        return strex_fail("The first part is not a day.");
    }
    str_copy(t.item, part(&arg), ITEMLEN);
    if (!parse_money(part(&arg), &t.amount) || !t.amount)
    {
        return strex_fail("The third part is not an amount.");
    }
    t.flags = income ? TF_INCOME : 0;
    s = part(&arg);
    t.cat = cat_find(*s ? s : income ? "Income" : "Other");
    if (*s && t.cat < 0)
    {
        return strex_fail("There is no such category.");
    }
    if (!*s)
    {
        for (i = 0; i < ntrans; i++)
        {
            if (!stricmp(trans[i].item, t.item) && (trans[i].flags & TF_INCOME) == t.flags)
            {
                t.cat = trans[i].cat;
            }
        }
    }
    t.cat = t.cat < 0 ? ncats - 1 : t.cat;
    str_copy(t.note, part(&arg), NOTELEN);
    i = data_add(&t);
    if (i < 0)
    {
        return strex_fail("There is not enough memory.");
    }
    choose(i);
    changed();
    return number(i + 1);
}

static int chart_kind(char **arg)
{
    static const char *const names[] = { "pie", "bars", "months", "summary" };
    int i, n = strcspn(*arg, " ");
    for (i = 0; i < 4; i++)
    {
        if (n && !strnicmp(names[i], *arg, n) && strlen(names[i]) == n)
        {
            *arg += n;
            *arg += strspn(*arg, " ");
            return i;
        }
    }
    return -1;
}

static long command(char *cmd, char *arg)
{
    char b[140];
    long spent, income;
    int i, n;
    if (is(cmd, "ADD") || is(cmd, "INCOME"))
    {
        return new_entry(arg, cmd[0] == 'I');
    }
    if (is(cmd, "LIST"))
    {
        for (i = 0; i < nview; i++)
        {
            line_of(view[i], b);
            add(b);
        }
        return given();
    }
    if (is(cmd, "COUNT"))
    {
        return number(nview);
    }
    if (is(cmd, "GET") || is(cmd, "DELETE"))
    {
        n = atoi(arg);
        if (n < 1 || n > ntrans)
        {
            return strex_fail("There is no such entry.");
        }
        if (cmd[0] == 'D')
        {
            delete_entry(n - 1);
            return STREX_OK;
        }
        line_of(n - 1, b);
        strex_result(b);
        return STREX_OK;
    }
    view_totals(&spent, &income);
    if (is(cmd, "TOTAL"))
    {
        if (*arg)
        {
            long out_[MAXCATS], in_[MAXCATS];
            n = cat_find(arg);
            if (n < 0)
            {
                return strex_fail("There is no such category.");
            }
            view_cat_totals(out_, in_);
            spent = out_[n];
        }
        return amount(spent);
    }
    if (is(cmd, "EARNED"))
    {
        return amount(income);
    }
    if (is(cmd, "LEFT"))
    {
        return amount(income - spent);
    }
    if (is(cmd, "PERIOD"))
    {
        static const char *const names[] = { "month", "lastmonth", "3months", "year", "12months", "all" };
        char *s = strchr(arg, ' ');
        for (i = 0; i < 6; i++)
        {
            if (is(arg, names[i]))
            {
                choose_period(i);
                return STREX_OK;
            }
        }
        if (s)
        {
            long from, to;
            *s++ = 0;
            from = date_of(arg);
            to = date_of(s + strspn(s, " "));
            if (from && to)
            {
                choose_dates(from, to);
                return STREX_OK;
            }
        }
        return strex_fail("month, lastmonth, 3months, year, 12months, all or two days are expected.");
    }
    if (is(cmd, "CATEGORY"))
    {
        n = *arg ? cat_find(arg) : -1;
        if (*arg && n < 0)
        {
            return strex_fail("There is no such category.");
        }
        choose_category(n);
        return STREX_OK;
    }
    if (is(cmd, "SEARCH"))
    {
        look_for(arg);
        return STREX_OK;
    }
    if (is(cmd, "EVERYTHING"))
    {
        m_everything(NULL, NULL);
        return STREX_OK;
    }
    if (is(cmd, "CATEGORIES"))
    {
        for (i = 0; i < ncats; i++)
        {
            sprintf(b, "%s|%ld.%02ld", cats[i].name, cats[i].budget / 100, cats[i].budget % 100);
            add(b);
        }
        return given();
    }
    if (is(cmd, "BUDGET"))
    {
        char *name = part(&arg);
        long v = 0;
        if (!*name || !parse_money(part(&arg), &v))
        {
            return strex_fail("A name, a bar and an amount are expected.");
        }
        n = cat_find(name);
        n = n < 0 ? cat_add(name, ncats, v) : n;
        if (n < 0)
        {
            return strex_fail("There are too many categories.");
        }
        cats[n].budget = v;
        changed();
        return STREX_OK;
    }
    if (is(cmd, "CHART"))
    {
        n = chart_kind(&arg);
        if (n < 0 || n > 2 || !*arg)
        {
            return strex_fail("pie, bars or months and a path are expected.");
        }
        return chart_file(n, arg) ? STREX_OK : strex_fail("There is nothing to show, or the file can't be written.");
    }
    if (is(cmd, "SHOW"))
    {
        n = chart_kind(&arg);
        if (n < 0)
        {
            return strex_fail("pie, bars, months or summary is expected.");
        }
        if (n == 3)
        {
            summary_show();
        }
        else
        {
            chart_show(n);
        }
        return STREX_OK;
    }
    if (is(cmd, "SAVE"))
    {
        return store() ? STREX_OK : strex_fail("The accounts can't be written.");
    }
    if (is(cmd, "EXPORT"))
    {
        return export_to(arg) ? STREX_OK : strex_fail("The file can't be written.");
    }
    if (is(cmd, "IMPORT") || is(cmd, "OPEN"))
    {
        n = bring(arg, 0);
        return n < 0 ? strex_fail("The file can't be read, or is something else.") : number(n);
    }
    return STREX_UNKNOWN;
}

void port_open(void)
{
    strex_open("EDCOUNTS", command);
}
