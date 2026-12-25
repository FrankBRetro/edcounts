/* EdCounts: the accounts' window, menus and files.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "EDCOUNTS.H"
#include <tos.h>

char book_path[140];
int chosen = -1;
static TRANS undone;                            /* the one that was deleted last */
static int can_undo, failed, icons_on;

/* ---- the list ---- */

/* what a category looks like here and in the charts */
void cat_look(int c, short *color, short *pattern)
{
    chart_color(c >= 0 && c < ncats ? cats[c].hue : 0, color, pattern);
}

/* the lines of a combo box; free it */
char *cat_names(int all)
{
    char *t = malloc((long)(ncats + 2) * (CATLEN + 2) + 20);
    int i;
    if (t)
    {
        strcpy(t, all ? "All categories" : "");
        for (i = 0; i < ncats; i++)
        {
            strcat(t, all || i ? "\n" : "");
            strcat(t, cats[i].name);
        }
    }
    return t;
}

long shown_amount(const TRANS *t)
{
    return t->flags & TF_INCOME ? t->amount : -t->amount;
}

void choose(int n)
{
    chosen = n;
    menu_enable(&menu_m_change, n >= 0);
    menu_enable(&menu_m_delete, n >= 0);
    toolbar_enable(&main_bar, 1, n >= 0);
    toolbar_enable(&main_bar, 2, n >= 0);
}

static void show_list(void)
{
    int i, row = -1, down, by = table_sorted(&main_list, &down);
    char b[140], d[16], m[24], c[60], t[130];
    long spent, income;
    char *names;
    short color, pattern;
    data_rebuild_view();
    table_clear(&main_list);
    for (i = 0; i < nview; i++)
    {
        TRANS *e = &trans[view[i]];
        fmt_date(e->date, d);
        fmt_money(shown_amount(e), m);
        cat_look(e->cat, &color, &pattern);
        strcpy(table_swatch(c, color, pattern), cats[e->cat].name);
        sprintf(b, "%s\t%s\t%s\t%s\t%s", d, c, e->item, m, e->note);
        if (table_add(&main_list, b, e->flags & TF_INCOME ? DARK_GREEN : BLACK, view[i]) < 0)
        {
            app_say("There is not enough memory to show all entries. Choose a shorter period.");
            break;
        }
    }
    if (by >= 0)
    {
        table_sort(&main_list, by, down);
    }
    for (i = 0; chosen >= 0 && row < 0 && i < table_rows(&main_list); i++)
    {
        row = table_tag(&main_list, i) == chosen ? i : -1;
    }
    if (row >= 0)
    {
        ctl_set(&main_list, row);
    }
    else
    {
        choose(-1);
    }
    ctl_redraw(&main_list);
    view_totals(&spent, &income);
    fmt_money(spent, m);
    fmt_money(income, d);
    sprintf(t, "%d of %d    Spent %s    Income %s    ", nview, ntrans, m, d);
    fmt_money(income - spent, m);
    sprintf(t + strlen(t), income < spent ? "Overspent %s" : "Left %s", m + (income < spent));
    ctl_set_text(&main_line, ntrans ? t : "No entries yet. New... writes the first one, and File has sample data to try.");
    names = cat_names(1);
    if (names)
    {
        ctl_set_text(&main_cat, names);
        free(names);
    }
    ctl_set(&main_cat, filt.cat + 1);
    ctl_set(&main_period, filt.preset == PERIOD_CUSTOM || (filt.preset == PERIOD_ALL && filt.from) ? PERIOD_CUSTOM : filt.preset);
    ctl_set(&main_exp, filt.show_exp);
    ctl_set(&main_inc, filt.show_inc);
    if (strcmp(ctl_text(&main_look), filt.text))
    {
        ctl_set_text(&main_look, filt.text);
    }
}

void show_all(void)
{
    show_list();
    chart_again();
    summary_again();
}

int store(void)
{
    long size;
    char *t;
    int ok;
    if (!dirty)
    {
        return 1;
    }
    graf_mouse(BUSYBEE, NULL);
    t = data_text(&size);
    ok = t && file_write(book_path, t, size);
    free(t);
    graf_mouse(ARROW, NULL);
    if (ok)
    {
        dirty = 0;
        failed = 0;
    }
    return ok;
}

static void store_or_say(void)
{
    if (!store() && !failed)                    /* once is enough, until it works again */
    {
        failed = 1;
        app_say("The accounts can't be written. Is the disk full or write-protected? They are still in memory: File > Save now tries again.");
    }
}

static void on_time(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    app_every(0, NULL);
    store_or_say();
}

void changed(void)
{
    dirty = 1;
    app_every(1500, on_time);                   /* several changes in a row are written once */
    show_all();
    entry_again();
    cats_again();
}

/* ---- what is shown ---- */

void choose_category(int c)
{
    filt.cat = c;
    show_all();
    form_show(&frm_main);
}

void choose_period(int preset)
{
    filter_preset(preset);
    show_all();
}

void choose_dates(long from, long to)
{
    if (from && to && from > to)
    {
        long d = from;
        from = to;
        to = d;
    }
    filt.from = from;
    filt.to = to;
    filt.preset = PERIOD_CUSTOM;
    show_all();
}

void look_for(const char *text)
{
    str_copy(filt.text, text, ITEMLEN);
    show_all();
}

void on_period(FORM *f, CONTROL *c)
{
    int n = (int)ctl_value(c);
    (void)f;
    if (n != PERIOD_CUSTOM)
    {
        choose_period(n);
        return;
    }
    {
        long from, to;
        view_period(&from, &to);
        ctl_set(&dates_from, to_day(from));
        ctl_set(&dates_to, to_day(to));
    }
    if (form_modal(&frm_dates))
    {
        choose_dates(from_day(ctl_value(&dates_from)), from_day(ctl_value(&dates_to)));
    }
    else
    {
        show_list();                            /* the box shows the old one again */
    }
}

void on_cat(FORM *f, CONTROL *c)
{
    (void)f;
    filt.cat = (int)ctl_value(c) - 1;
    show_all();
}

/* at least one of them */
void on_kind(FORM *f, CONTROL *c)
{
    (void)f;
    filt.show_exp = (short)ctl_value(&main_exp);
    filt.show_inc = (short)ctl_value(&main_inc);
    if (!filt.show_exp && !filt.show_inc)
    {
        filt.show_exp = c == &main_inc;
        filt.show_inc = c == &main_exp;
    }
    show_all();
}

void on_look(FORM *f, CONTROL *c)
{
    (void)f;
    str_copy(filt.text, ctl_text(c), ITEMLEN);
    show_all();
}

void on_list(FORM *f, CONTROL *c)
{
    long i = ctl_value(c);
    (void)f;
    choose(i < 0 ? -1 : (int)table_tag(c, (int)i));
}

void on_list_open(FORM *f, CONTROL *c)
{
    on_list(f, c);
    m_change(f, c);
}

void on_main_key(FORM *f, CONTROL *c)
{
    int scan = f->keycode >> 8 & 255, k = f->keycode & 255;
    long i = ctl_value(&main_list), n = table_rows(&main_list);
    (void)c;
    if ((scan == 0x48 || scan == 0x50) && n)    /* the arrows walk through the list while one types what to find */
    {
        i = i < 0 ? 0 : i + (scan == 0x48 ? -1 : 1);
        ctl_set(&main_list, i < 0 ? 0 : i >= n ? n - 1 : i);
        ctl_redraw(&main_list);
        on_list(f, &main_list);
        f->keycode = 0;
    }
    else if (k == 13 && chosen >= 0)
    {
        entry_show(chosen);
        f->keycode = 0;
    }
    else if (k == 127 && !*ctl_text(&main_look))
    {
        delete_entry(chosen);
        f->keycode = 0;
    }
    else if (k == 27)
    {
        look_for("");
        f->keycode = 0;
    }
}

void on_bar(FORM *f, CONTROL *c)
{
    static const HANDLER does[] = { m_new, m_change, m_delete, NULL, m_cats, NULL, m_pie, m_bars, m_months, m_summary };
    int i = (int)ctl_value(c);
    if (i >= 0 && i < 10 && does[i])
    {
        does[i](f, c);
    }
}

/* ---- the menus and the icons ---- */

void m_new(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    entry_show(-1);
}

void m_change(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (chosen >= 0)
    {
        entry_show(chosen);
    }
}

/* without a question: it can be undone */
void delete_entry(int n)
{
    if (n < 0 || n >= ntrans)
    {
        return;
    }
    undone = trans[n];
    can_undo = 1;
    menu_enable(&menu_m_undelete, 1);
    data_delete(n);
    entry_gone(n);
    choose(chosen > n ? chosen - 1 : chosen == n ? -1 : chosen);
    changed();
}

void undo_category(int c, int moveto)
{
    undone.cat = undone.cat == c ? moveto : undone.cat;
    undone.cat -= undone.cat > c;
}

void m_delete(FORM *f, CONTROL *c)
{
    long row = ctl_value(&main_list), n;
    (void)f;
    (void)c;
    delete_entry(chosen);
    n = table_rows(&main_list);
    if (chosen < 0 && n)                        /* the next one, to go on */
    {
        ctl_set(&main_list, row >= n ? n - 1 : row < 0 ? 0 : row);
        ctl_redraw(&main_list);
        on_list(&frm_main, &main_list);
    }
}

void m_undelete(FORM *f, CONTROL *c)
{
    int n;
    (void)f;
    (void)c;
    if (can_undo && (n = data_add(&undone)) >= 0)
    {
        if (undone.cat >= ncats)
        {
            trans[n].cat = ncats - 1;
        }
        can_undo = 0;
        menu_enable(&menu_m_undelete, 0);
        choose(n);
        changed();
    }
}

void m_cats(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    cats_show();
}

void m_ledger(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    form_show(&frm_main);
}

void m_pie(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    chart_show(C_PIE);
}

void m_bars(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    chart_show(C_BARS);
}

void m_months(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    chart_show(C_MONTHS);
}

void m_summary(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    summary_show();
}

void m_find(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    form_show(&frm_main);
    ctl_focus(&main_look);
}

void m_everything(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    filter_reset();
    show_all();
}

void on_icon(FORM *f, CONTROL *c)
{
    static const HANDLER does[] = { m_new, m_ledger, m_cats, m_pie, m_bars, m_months, m_summary, m_open };
    does[c->tag & 7](f, c);
}

void m_desk(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    icons_on = !icons_on;
    set_setting_number("icons", icons_on);
    menu_check(&menu_m_desk, icons_on);
    if (icons_on)
    {
        form_show(&frm_desk);
    }
    else
    {
        form_close(&frm_desk);
        form_show(&frm_main);                   /* something has to be left */
    }
}

/* ---- files ---- */

static void name_book(const char *path)
{
    char b[70];
    sprintf(book_path, "%.139s", path);
    sprintf(b, "EdCounts - %.50s", file_name(path));
    form_title(&frm_main, b);
    set_setting_text("book", book_path);
}

static void other_book(void)
{
    choose(-1);
    can_undo = 0;
    menu_enable(&menu_m_undelete, 0);
    entry_gone(-1);
    show_all();
    cats_again();
}

/* the accounts that are open are written first; 0: that failed, and they stay */
static int leave_book(void)
{
    return store() || app_yes("The accounts can't be written. Go on, and lose what was changed?");
}

int bring(const char *path, int say)
{
    char b[200], *t;
    const char *e = strrchr(path, '.');
    int n;
    if (!e || stricmp(e, ".CSV"))
    {
        if (say && !leave_book())
        {
            return -1;
        }
        if (!say && !store())
        {
            return -1;
        }
        n = data_load(path);
        if (n > 0)
        {
            name_book(path);
            other_book();
        }
        else if (say)
        {
            sprintf(b, n ? "%.40s has no accounts of EdCounts in it." : "%.40s can't be read.", file_name(path));
            app_say(b);
        }
        return n > 0 ? ntrans : -1;
    }
    graf_mouse(BUSYBEE, NULL);
    t = file_read(path, NULL);
    n = t ? data_import(t) : -1;
    free(t);
    graf_mouse(ARROW, NULL);
    if (n > 0)
    {
        changed();
    }
    if (say)
    {
        sprintf(b, n < 0 ? "%.40s has no first line with names such as Date, Item and Amount, or can't be read." : "%.40s: ", file_name(path));
        if (n >= 0)
        {
            sprintf(b + strlen(b), n == 1 ? "one entry was added." : n ? "%d entries were added." : "there was nothing new in it.", n);
        }
        app_say(b);
    }
    return n;
}

int export_to(const char *path)
{
    long size;
    char *b = data_csv(&size);
    int ok = b && file_write(path, b, size);
    free(b);
    if (ok)
    {
        share_changed(path);
    }
    return ok;
}

static void given(const char *path)
{
    if (stricmp(path, book_path) && (strchr(path, '\\') || stricmp(path, file_name(book_path))))
    {
        bring(path, 1);
    }
}

void on_drop(FORM *f, CONTROL *c)
{
    const char *s = drop_text();
    char p[140];
    (void)f;
    (void)c;
    if (*drop_kind() == '.')
    {
        char *t = strdup(s);
        if (t && data_import(t) > 0)
        {
            changed();
        }
        free(t);
        return;
    }
    while (*s)
    {
        int n = strcspn(s, "\n");
        if (n < 139)
        {
            sprintf(p, "%.*s", n, s);
            given(p);
        }
        s += n;
        s += *s == '\n';
    }
}

void m_open(FORM *f, CONTROL *c)
{
    char p[140];
    (void)f;
    (void)c;
    strcpy(p, book_path);
    if (!file_pick(p, "Other accounts: a file that is there, or a new name", "*.EDC") || !*file_name(p))
    {
        return;
    }
    if (!strchr(file_name(p), '.'))
    {
        strcat(p, ".EDC");
    }
    if (file_exists(p))
    {
        bring(p, 1);
    }
    else if (leave_book())
    {
        data_new();
        name_book(p);
        dirty = 1;
        store_or_say();
        other_book();
    }
}

void m_save(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    failed = 0;
    dirty = 1;
    store_or_say();
}

void m_import(FORM *f, CONTROL *c)
{
    static char p[140];
    (void)f;
    (void)c;
    if (file_pick(p, "Add the lines of a table, as banks give them", "*.CSV") && *file_name(p))
    {
        bring(p, 1);
    }
}

void m_export(FORM *f, CONTROL *c)
{
    char p[140] = "EDCOUNTS.CSV";
    (void)f;
    (void)c;
    if (file_pick(p, "Write what the list shows as a table", "*.CSV") && *file_name(p) && (!file_exists(p) || app_yes("This file is there already. Replace it?")) && !export_to(p))
    {
        app_say("The file can't be written.");
    }
}

void m_sheet(FORM *f, CONTROL *c)
{
    char p[150];
    (void)f;
    (void)c;
    clip_clear();
    if (!export_to(clip_path("CSV", p)))
    {
        app_say("There is no clipboard to put it in.");
    }
    else if (!share_open("FSHEET", p))
    {
        app_say("FSheet was not found in the folder of programs. The table is in the clipboard now.");
    }
}

/* beside the real ones, never in their place */
void m_sample(FORM *f, CONTROL *c)
{
    char p[150];
    (void)f;
    (void)c;
    if (!leave_book())
    {
        return;
    }
    strcpy(p, book_path);
    strcpy(file_name(p), "SAMPLE.EDC");
    data_sample();
    filter_preset(PERIOD_12MONTHS);
    name_book(p);
    dirty = 1;
    store_or_say();
    other_book();
}

void m_quit(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (leave_book())
    {
        dirty = 0;
        app_quit();
    }
}

/* with the icons there it is one of several windows; without them it is the program */
void on_main_close(FORM *f, CONTROL *c)
{
    if (icons_on)
    {
        form_close(f);
        return;
    }
    m_quit(f, c);
}

void on_main_done(FORM *f, CONTROL *c)          /* also when the system ends us */
{
    (void)f;
    (void)c;
    store();
}

/* ---- the start ---- */

void start(void)
{
    char p[140];
    sprintf(p, "%c:", 'A' + Dgetdrv());
    Dgetpath(p + 2, 0);
    if (p[strlen(p) - 1] != '\\')
    {
        strcat(p, "\\");
    }
    strcat(p, "ACCOUNTS.EDC");
    strcpy(p, setting_text("book", p));
    data_init();
    if (file_exists(p) && data_load(p) <= 0)
    {
        app_say("The accounts can't be read. Nothing was changed in the file: the program starts with empty ones beside it.");
        strcpy(file_name(p), "NEW.EDC");
        data_new();
    }
    filter_preset(PERIOD_MONTH);
    icons_on = (int)setting_number("icons", 1);
    if (!icons_on)
    {
        form_close(&frm_desk);
    }
    menu_check(&menu_m_desk, icons_on);
    if (!setting_text("window main", NULL))
    {
        GRECT r;
        wind_rect(0, WF_WORKXYWH, &r);
        form_place(&frm_main, r.x, r.y, r.w > 640 ? 640 : r.w, r.h > 400 ? 340 : r.h);
    }
    form_show(&frm_main);
    name_book(p);
    show_list();
    ctl_focus(&main_look);
    share_files(given);
    port_open();
}
