/* EdCounts: the window in which entries are written, which stays open for the next one, and the one for the categories.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "EDCOUNTS.H"

static int at = -1;                             /* which entry is in the window; -1: a new one */
static int cat_chosen;                          /* by the user: then it is not guessed any more */
static int hue;                                 /* in the window of categories */

/* ---- an entry ---- */

static void say(const char *s)
{
    ctl_set_text(&entry_said, s);
}

static void entry_cats(int c)
{
    char *names = cat_names(0);
    if (names)
    {
        ctl_set_text(&entry_cat, names);
        free(names);
    }
    ctl_set(&entry_cat, c < 0 || c >= ncats ? cat_find("Other") >= 0 ? cat_find("Other") : 0 : c);
    ctl_redraw(&entry_colour);
}

static void kind(int income)
{
    ctl_set(income ? &entry_income : &entry_spent, 1);
}

static void fill(int n)
{
    const TRANS *t = n >= 0 ? &trans[n] : NULL;
    char b[24];
    at = t ? n : -1;
    cat_chosen = t != NULL;
    form_title(&frm_entry, t ? "Change entry" : "New entry");
    if (t)
    {
        ctl_set(&entry_day, to_day(t->date));
        sprintf(b, "%ld.%02ld", t->amount / 100, t->amount % 100);
    }
    ctl_set_text(&entry_item, t ? t->item : "");
    ctl_set_text(&entry_amount, t ? b : "");
    ctl_set_text(&entry_note, t ? t->note : "");
    kind(t && t->flags & TF_INCOME);
    entry_cats(t ? t->cat : -1);
    ctl_enable(&entry_delete, t != NULL);
    ctl_focus(&entry_item);
}

void entry_show(int n)
{
    if (!frm_entry.win)
    {
        ctl_set(&entry_day, date_today());
    }
    fill(n);
    say(n < 0 ? "Return saves it, then comes the next one." : "");
    form_show(&frm_entry);
}

/* the categories have changed */
void entry_again(void)
{
    if (frm_entry.win)
    {
        entry_cats((int)ctl_value(&entry_cat));
    }
}

void entry_gone(int n)
{
    if (n < 0 || at == n)
    {
        if (frm_entry.win && at >= 0)
        {
            fill(-1);
            say("");
        }
        at = -1;
    }
    else if (at > n)
    {
        at--;
    }
}

/* the category and kind that this item, or one that begins like it, had the last time */
void on_item(FORM *f, CONTROL *c)
{
    const char *s = ctl_text(c);
    int n = strlen(s), i, best = -1, exact = 0;
    (void)f;
    if (cat_chosen || at >= 0 || n < 2)
    {
        return;
    }
    for (i = 0; i < ntrans; i++)
    {
        if (!strnicmp(trans[i].item, s, n))
        {
            int e = !trans[i].item[n];
            if (e > exact || (e == exact && (best < 0 || trans[i].date >= trans[best].date)))
            {
                best = i;
                exact = e;
            }
        }
    }
    if (best >= 0)
    {
        ctl_set(&entry_cat, trans[best].cat);
        kind(trans[best].flags & TF_INCOME);
        ctl_redraw(&entry_colour);
    }
}

void on_entry_cat(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    cat_chosen = 1;
    ctl_redraw(&entry_colour);
}

void on_spent(FORM *f, CONTROL *c)
{
    int i = cat_find("Income");
    (void)f;
    if (!cat_chosen && i >= 0 && c == &entry_income)
    {
        ctl_set(&entry_cat, i);
        ctl_redraw(&entry_colour);
    }
}

void on_colour_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    short color, pattern;
    (void)f;
    ctl_rect(c, &r);
    cat_look((int)ctl_value(&entry_cat), &color, &pattern);
    chart_swatch(2, 2, r.w - 4, r.h - 4, color, pattern);
}

void on_save(FORM *f, CONTROL *c)
{
    TRANS t;
    char b[80], m[24];
    long day = date_parse(ctl_text(&entry_day));
    int n = at;
    (void)f;
    (void)c;
    memset(&t, 0, sizeof t);
    if (day == DATE_NONE)
    {
        say("That is not a date.");
        ctl_focus(&entry_day);
        return;
    }
    if (!parse_money(ctl_text(&entry_amount), &t.amount) || !t.amount)
    {
        say(*ctl_text(&entry_amount) ? "The amount is not a number, such as 12.50." : "How much was it?");
        ctl_focus(&entry_amount);
        return;
    }
    t.date = from_day(day);
    t.cat = (short)ctl_value(&entry_cat);
    t.cat = t.cat < 0 ? 0 : t.cat;
    t.flags = ctl_value(&entry_income) ? TF_INCOME : 0;
    str_copy(t.item, *ctl_text(&entry_item) ? ctl_text(&entry_item) : cats[t.cat].name, ITEMLEN);
    str_copy(t.note, ctl_text(&entry_note), NOTELEN);
    if (n >= 0)
    {
        data_update(n, &t);
    }
    else if ((n = data_add(&t)) < 0)
    {
        say("There is not enough memory.");
        return;
    }
    choose(n);
    fmt_money(t.amount, m);
    sprintf(b, "Saved: %.30s, %s", t.item, m);
    fill(-1);                                   /* the date stays, for the next receipt of that day */
    changed();
    say(b);
    cat_chosen = 0;
}

void on_another(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    fill(-1);
    say("");
}

void on_delete(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (at >= 0)
    {
        delete_entry(at);
        say("Deleted. Undo delete in the menu brings it back.");
    }
}

void on_done(FORM *f, CONTROL *c)
{
    (void)c;
    form_close(f);
}

void on_entry_key(FORM *f, CONTROL *c)
{
    int scan = f->keycode >> 8 & 255;
    (void)c;
    if ((f->keycode & 255) == 0 && (scan == 0x49 || scan == 0x51))    /* Page up and down: the day before and after */
    {
        ctl_set(&entry_day, ctl_value(&entry_day) + (scan == 0x49 ? -1 : 1));
        ctl_redraw(&entry_day);
        f->keycode = 0;
    }
}

/* ---- the categories ---- */

static void cat_to_boxes(int c)
{
    char b[24] = "", t[90];
    int n;
    long total;
    if (c < 0 || c >= ncats)
    {
        return;
    }
    if (cats[c].budget)
    {
        sprintf(b, "%ld.%02ld", cats[c].budget / 100, cats[c].budget % 100);
    }
    ctl_set_text(&cats_name, cats[c].name);
    ctl_set_text(&cats_budget, b);
    hue = cats[c].hue;
    ctl_redraw(&cats_colours);
    n = cat_usage(c, &total);
    fmt_money(labs(total), b);
    sprintf(t, n ? n == 1 ? "One entry, %s" : "%d entries, %s" : "No entries", n, b);
    if (n == 1)
    {
        sprintf(t, "One entry, %s", b);
    }
    ctl_set_text(&cats_used, t);
    ctl_enable(&cats_delete, ncats > 1);
}

static void cats_fill(int row)
{
    char b[60], m[24];
    short color, pattern;
    int i;
    table_clear(&cats_list);
    for (i = 0; i < ncats; i++)
    {
        cat_look(i, &color, &pattern);
        strcpy(m, "");
        if (cats[i].budget)
        {
            fmt_money(cats[i].budget, m);
        }
        sprintf(table_swatch(b, color, pattern), "%s\t%s", cats[i].name, m);
        table_add(&cats_list, b, BLACK, i);
    }
    row = row < 0 ? 0 : row >= ncats ? ncats - 1 : row;
    ctl_set(&cats_list, row);
    ctl_redraw(&cats_list);
    cat_to_boxes(row);
}

/* the number of the one that is picked: the table may be sorted */
static int cat_now(void)
{
    long row = ctl_value(&cats_list);
    return row < 0 ? -1 : (int)table_tag(&cats_list, (int)row);
}

static void cat_pick(int c)
{
    int i;
    for (i = 0; i < table_rows(&cats_list); i++)
    {
        if (table_tag(&cats_list, i) == c)
        {
            ctl_set(&cats_list, i);
        }
    }
    cat_to_boxes(c);
}

void cats_show(void)
{
    cats_fill(0);
    form_show(&frm_cats);
}

void cats_again(void)
{
    if (frm_cats.win)
    {
        int c = cat_now();
        cats_fill(0);
        cat_pick(c < 0 || c >= ncats ? 0 : c);
    }
}

void on_cats_list(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    cat_to_boxes(cat_now());
}

/* two rows of colours, the one that is chosen in a frame */
void on_hues_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    int i, w, h;
    short color, pattern;
    (void)f;
    ctl_rect(c, &r);
    w = r.w / 5;
    h = r.h / 3;
    for (i = 0; i < NHUES; i++)
    {
        int x = i % 5 * w, y = i / 5 * h;
        chart_color(i, &color, &pattern);
        chart_swatch(x + 3, y + 3, w - 6, h - 6, color, pattern);
        if (i == hue)
        {
            draw_color(BLACK);
            draw_width(1);
            draw_frame(x, y, w, h);
            draw_frame(x + 1, y + 1, w - 2, h - 2);
        }
    }
}

void on_hues_click(FORM *f, CONTROL *c)
{
    GRECT r;
    int i;
    ctl_rect(c, &r);
    i = (int)f->y / (r.h / 3) * 5 + (int)f->x / (r.w / 5);
    if (i >= 0 && i < NHUES)
    {
        hue = i;
        ctl_redraw(c);
    }
}

/* what the boxes say; 0: something is wrong with them */
static int boxes(char *name, long *budget, int but)
{
    int other;
    str_copy(name, ctl_text(&cats_name), CATLEN);
    *budget = 0;
    if (!*name)
    {
        app_say("The category needs a name.");
        ctl_focus(&cats_name);
        return 0;
    }
    other = cat_find(name);
    if (other >= 0 && other != but)
    {
        app_say("There is a category with this name already.");
        ctl_focus(&cats_name);
        return 0;
    }
    if (*ctl_text(&cats_budget) && !parse_money(ctl_text(&cats_budget), budget))
    {
        app_say("The budget is not a number, such as 120 or 12.50.");
        ctl_focus(&cats_budget);
        return 0;
    }
    return 1;
}

void on_keep(FORM *f, CONTROL *c)
{
    char name[CATLEN + 1];
    long budget;
    int n = cat_now();
    (void)f;
    (void)c;
    if (n >= 0 && boxes(name, &budget, n))
    {
        strcpy(cats[n].name, name);
        cats[n].budget = budget;
        cats[n].hue = hue;
        changed();
    }
}

void on_cat_add(FORM *f, CONTROL *c)
{
    char b[CATLEN + 1];
    int n, i;
    (void)f;
    (void)c;
    strcpy(b, "New category");
    for (i = 2; cat_find(b) >= 0; i++)
    {
        sprintf(b, "New category %d", i);
    }
    n = cat_add(b, ncats, 0);
    if (n < 0)
    {
        app_say("There are 40 categories already, and that is the most.");
        return;
    }
    changed();
    cat_pick(n);
    ctl_redraw(&cats_list);
    ctl_focus(&cats_name);
}

void on_cat_delete(FORM *f, CONTROL *c)
{
    char b[160];
    int n = cat_now(), to = cat_find("Other"), used;
    (void)f;
    (void)c;
    if (n < 0 || ncats < 2)
    {
        return;
    }
    if (to < 0 || to == n)
    {
        to = n ? 0 : 1;
    }
    used = cat_usage(n, NULL);
    if (used)
    {
        sprintf(b, "Delete %s? What is in it goes to %s.", cats[n].name, cats[to].name);
        if (!app_yes(b))
        {
            return;
        }
    }
    cat_delete(n, to);
    undo_category(n, to);
    changed();
}
