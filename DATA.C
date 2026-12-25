/* EdCounts: the accounts. Entries, categories, the filter, and files. Nothing here draws.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "EDCOUNTS.H"

TRANS *trans;
int ntrans;
static int trans_cap;
CATEGORY cats[MAXCATS];
int ncats;
FILTER filt;
int *view;
int nview;
static int view_cap;
int sort_key = SORT_DATE, sort_rev = 1;
int dirty;
char currency[4] = "\x9c"; /* pound sign in the Atari charset */

static const char *mnames[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

/* ---- string helpers ---- */

void str_copy(char *dst, const char *src, int max)
{
    int i;
    for (i = 0; i < max && src[i]; i++)
    {
        dst[i] = src[i];
    }
    dst[i] = 0;
}

int str_icontains(const char *hay, const char *needle)
{
    int i, j;
    if (!needle[0])
    {
        return 1;
    }
    for (i = 0; hay[i]; i++)
    {
        for (j = 0; needle[j] && hay[i + j]; j++)
        {
            if (tolower((unsigned char)hay[i + j]) != tolower((unsigned char)needle[j]))
            {
                break;
            }
        }
        if (!needle[j])
        {
            return 1;
        }
    }
    return 0;
}

static void str_trim(char *s)
{
    int n = (int)strlen(s), i = 0;
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '_'))
    {
        s[--n] = 0;
    }
    while (s[i] == ' ')
    {
        i++;
    }
    if (i)
    {
        memmove(s, s + i, strlen(s + i) + 1);
    }
}

/* ---- money and dates ---- */

void fmt_money(long pence, char *buf)
{
    char digits[24], *p = buf;
    unsigned long v;
    int n, i, lead;

    if (pence < 0)
    {
        *p++ = '-';
        v = (unsigned long)(-pence);
    }
    else
    {
        v = (unsigned long)pence;
    }
    strcpy(p, currency);
    p += strlen(currency);
    sprintf(digits, "%lu", v / 100);
    n = (int)strlen(digits);
    lead = n % 3;
    if (lead == 0)
    {
        lead = 3;
    }
    for (i = 0; i < n; i++)
    {
        if (i && (i - lead) % 3 == 0 && i >= lead)
        {
            *p++ = ',';
        }
        *p++ = digits[i];
    }
    sprintf(p, ".%02lu", v % 100);
}

void fmt_money_short(long pence, char *buf)
{
    long pounds = pence / 100;
    char *p = buf;
    if (pounds < 0)
    {
        *p++ = '-';
        pounds = -pounds;
    }
    if (pounds >= 100000L)
    {
        sprintf(p, "%s%ldk", currency, pounds / 1000);
    }
    else if (pounds >= 10000L)
    {
        sprintf(p, "%s%ld.%ldk", currency, pounds / 1000, (pounds % 1000) / 100);
    }
    else
    {
        sprintf(p, "%s%ld", currency, pounds);
    }
}

int parse_money(const char *s, long *pence)
{
    long whole = 0, frac = 0;
    int nd = 0, nf = 0, dot = 0;

    while (*s == ' ' || (unsigned char)*s == 0x9c || (unsigned char)*s == 0xa3 || (unsigned char)*s == 0xc2 || *s == '$' || *s == '+' || (*currency && strchr(currency, *s) && *s))
    {
        s++;
    }
    for (; *s; s++)
    {
        if (*s >= '0' && *s <= '9')
        {
            if (dot)
            {
                if (nf < 2)
                {
                    frac = frac * 10 + (*s - '0');
                    nf++;
                }
            }
            else
            {
                if (whole > 1999999L)
                {
                    return 0;
                }
                whole = whole * 10 + (*s - '0');
                nd++;
            }
        }
        else if ((*s == '.' || (*s == ',' && isdigit(s[1]) && (!s[2] || (isdigit(s[2]) && !s[3])))) && !dot)      /* 12,50 as others write it */
        {
            dot = 1;
        }
        else if (*s == ',' && !dot)
            ;
        else if (*s == ' ' || *s == '_')
            ;
        else
        {
            return 0;
        }
    }
    if (!nd && !nf)
    {
        return 0;
    }
    if (nf == 1)
    {
        frac *= 10;
    }
    *pence = whole * 100 + frac;
    return 1;
}

int days_in_month(int y, int m)
{
    return date_month_length(y, m);
}

int valid_date(long d)
{
    int y = (int)(d / 10000), m = (int)((d / 100) % 100), dd = (int)(d % 100);
    return y >= 1900 && y <= 2199 && m >= 1 && m <= 12 && dd >= 1 && dd <= days_in_month(y, m);
}

void fmt_date(long d, char *buf)
{
    if (d)
    {
        sprintf(buf, "%04ld-%02ld-%02ld", d / 10000, d / 100 % 100, d % 100);
    }
    else
    {
        strcpy(buf, "-");
    }
}


long to_day(long d)
{
    return date_make((int)(d / 10000), (int)(d / 100 % 100), (int)(d % 100));
}

long from_day(long day)
{
    int y, m, d;
    date_split(day, &y, &m, &d);
    return y * 10000L + m * 100L + d;
}

long date_of(const char *s)
{
    long d = date_parse(s);
    return d == DATE_NONE ? 0 : from_day(d);
}

long today(void)
{
    return from_day(date_today());
}

long month_first(long d)
{
    return (d / 100) * 100 + 1;
}

long month_last(long d)
{
    return (d / 100) * 100 + days_in_month((int)(d / 10000), (int)((d / 100) % 100));
}

long month_add(long d, int n)
{
    long idx = (d / 10000) * 12 + ((d / 100) % 100) - 1 + n;
    return (idx / 12) * 10000L + (idx % 12 + 1) * 100L + 1;
}

int months_spanned(long from, long to)
{
    long a = (from / 10000) * 12 + (from / 100) % 100;
    long b = (to / 10000) * 12 + (to / 100) % 100;
    return (int)(b - a + 1);
}

const char *month_name(int m)
{
    return (m >= 1 && m <= 12) ? mnames[m - 1] : "???";
}

/* ---- categories ---- */

int cat_find(const char *name)
{
    int i;
    for (i = 0; i < ncats; i++)
    {
        const char *a = cats[i].name, *b = name;
        while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b))
        {
            a++, b++;
        }
        if (!*a && !*b)
        {
            return i;
        }
    }
    return -1;
}

int cat_add(const char *name, int hue, long budget)
{
    if (ncats >= MAXCATS)
    {
        return -1;
    }
    str_copy(cats[ncats].name, name, CATLEN);
    str_trim(cats[ncats].name);
    if (!cats[ncats].name[0])
    {
        strcpy(cats[ncats].name, "Unnamed");
    }
    cats[ncats].hue = (short)(hue % NHUES);
    cats[ncats].budget = budget;
    dirty = 1;
    return ncats++;
}

void cat_delete(int c, int moveto)
{
    int i;
    if (c < 0 || c >= ncats)
    {
        return;
    }
    for (i = 0; i < ntrans; i++)
    {
        if (trans[i].cat == c)
        {
            trans[i].cat = (short)moveto;
        }
    }
    for (i = 0; i < ntrans; i++)
    {
        if (trans[i].cat > c)
        {
            trans[i].cat--;
        }
    }
    memmove(&cats[c], &cats[c + 1], (ncats - c - 1) * sizeof(CATEGORY));
    ncats--;
    if (filt.cat == c)
    {
        filt.cat = -1;
    }
    else if (filt.cat > c)
    {
        filt.cat--;
    }
    dirty = 1;
}

int cat_usage(int c, long *total)
{
    int i, n = 0;
    long t = 0;
    for (i = 0; i < ntrans; i++)
    {
        if (trans[i].cat == c)
        {
            n++;
            t += (trans[i].flags & TF_INCOME) ? -trans[i].amount : trans[i].amount;
        }
    }
    if (total)
    {
        *total = t;
    }
    return n;
}

/* ---- transactions and the filtered/sorted view ---- */

static int grow_trans(int need)
{
    if (need > trans_cap)
    {
        int ncap = trans_cap ? trans_cap * 2 : 256;
        TRANS *nt;
        while (ncap < need)
        {
            ncap *= 2;
        }
        nt = realloc(trans, ncap * sizeof(TRANS));
        if (!nt)
        {
            return 0;
        }
        trans = nt;
        trans_cap = ncap;
    }
    return 1;
}

int data_add(const TRANS *t)
{
    if (!grow_trans(ntrans + 1))
    {
        return -1;
    }
    trans[ntrans] = *t;
    dirty = 1;
    return ntrans++;
}

void data_update(int idx, const TRANS *t)
{
    if (idx >= 0 && idx < ntrans)
    {
        trans[idx] = *t;
        dirty = 1;
    }
}

void data_delete(int idx)
{
    if (idx < 0 || idx >= ntrans)
    {
        return;
    }
    memmove(&trans[idx], &trans[idx + 1], (ntrans - idx - 1) * sizeof(TRANS));
    ntrans--;
    dirty = 1;
}

int trans_matches(const TRANS *t)
{
    if (filt.from && t->date < filt.from)
    {
        return 0;
    }
    if (filt.to && t->date > filt.to)
    {
        return 0;
    }
    if (filt.cat >= 0 && t->cat != filt.cat)
    {
        return 0;
    }
    if ((t->flags & TF_INCOME) ? !filt.show_inc : !filt.show_exp)
    {
        return 0;
    }
    if (filt.text[0] && !str_icontains(t->item, filt.text) && !str_icontains(t->note, filt.text))
    {
        return 0;
    }
    return 1;
}

static int cmp_view(const void *a, const void *b)
{
    const TRANS *x = &trans[*(const int *)a], *y = &trans[*(const int *)b];
    long r = 0;
    switch (sort_key)
    {
        case SORT_CAT: r = strcmp(cats[x->cat].name, cats[y->cat].name); break;
        case SORT_ITEM: r = strcmp(x->item, y->item); break;
        case SORT_AMOUNT:
        {
            long ax = (x->flags & TF_INCOME) ? -x->amount : x->amount;
            long ay = (y->flags & TF_INCOME) ? -y->amount : y->amount;
            r = (ax > ay) - (ax < ay);
            break;
        }
    }
    if (r == 0)
    {
        r = (x->date > y->date) - (x->date < y->date);
    }
    if (r == 0)
    {
        r = *(const int *)a - *(const int *)b;
    }
    if (sort_rev)
    {
        r = -r;
    }
    return r < 0 ? -1 : (r > 0);
}

void data_rebuild_view(void)
{
    int i;
    if (ntrans > view_cap)
    {
        int *nv = realloc(view, (ntrans + 64) * sizeof(int));
        if (!nv)
        {
            nview = 0;
            return;
        }
        view = nv;
        view_cap = ntrans + 64;
    }
    nview = 0;
    for (i = 0; i < ntrans; i++)
    {
        if (trans[i].cat >= 0 && trans[i].cat < ncats && trans_matches(&trans[i]))
        {
            view[nview++] = i;
        }
    }
    if (nview > 1)
    {
        qsort(view, nview, sizeof(int), cmp_view);
    }
}

void view_totals(long *spent, long *income)
{
    int i;
    *spent = *income = 0;
    for (i = 0; i < nview; i++)
    {
        TRANS *t = &trans[view[i]];
        if (t->flags & TF_INCOME)
        {
            *income += t->amount;
        }
        else
        {
            *spent += t->amount;
        }
    }
}

void view_cat_totals(long *spent, long *income)
{
    int i;
    for (i = 0; i < MAXCATS; i++)
    {
        spent[i] = income[i] = 0;
    }
    for (i = 0; i < nview; i++)
    {
        TRANS *t = &trans[view[i]];
        if (t->flags & TF_INCOME)
        {
            income[t->cat] += t->amount;
        }
        else
        {
            spent[t->cat] += t->amount;
        }
    }
}

/* ---- filter ---- */

void filter_reset(void)
{
    filt.from = filt.to = 0;
    filt.cat = -1;
    filt.show_exp = filt.show_inc = 1;
    filt.text[0] = 0;
    filt.preset = PERIOD_ALL;
}

void filter_preset(int preset)
{
    long t = today();
    switch (preset)
    {
        case PERIOD_MONTH:
            filt.from = month_first(t);
            filt.to = month_last(t);
            break;
        case PERIOD_LASTMONTH:
            filt.from = month_add(t, -1);
            filt.to = month_last(filt.from);
            break;
        case PERIOD_3MONTHS:
            filt.from = month_add(t, -2);
            filt.to = month_last(t);
            break;
        case PERIOD_YEAR:
            filt.from = (t / 10000) * 10000 + 101;
            filt.to = (t / 10000) * 10000 + 1231;
            break;
        case PERIOD_12MONTHS:
            filt.from = month_add(t, -11);
            filt.to = month_last(t);
            break;
        case PERIOD_ALL: filt.from = filt.to = 0; break;
    }
    filt.preset = (short)preset;
}

void filter_describe(char *buf)
{
    char a[16], b[16];
    long t = today();
    switch (filt.preset)
    {
        case PERIOD_MONTH: sprintf(buf, "This month (%s %ld)", month_name((int)((t / 100) % 100)), t / 10000); break;
        case PERIOD_LASTMONTH: sprintf(buf, "Last month (%s %ld)", month_name((int)((filt.from / 100) % 100)), filt.from / 10000); break;
        case PERIOD_3MONTHS: strcpy(buf, "Last 3 months"); break;
        case PERIOD_YEAR: sprintf(buf, "Year %ld", t / 10000); break;
        case PERIOD_12MONTHS: strcpy(buf, "Last 12 months"); break;
        case PERIOD_ALL:
            if (!filt.from && !filt.to)
            {
                strcpy(buf, "All dates");
                break;
            }
            /* fall through */
        default:
            if (filt.from)
            {
                fmt_date(filt.from, a);
            }
            else
            {
                strcpy(a, "start");
            }
            if (filt.to)
            {
                fmt_date(filt.to, b);
            }
            else
            {
                strcpy(b, "end");
            }
            sprintf(buf, "%s to %s", a, b);
            break;
    }
    if (filt.cat >= 0 && filt.cat < ncats)
    {
        strcat(buf, ", ");
        strcat(buf, cats[filt.cat].name);
    }
    if (filt.text[0])
    {
        strcat(buf, ", \"");
        strncat(buf, filt.text, 16);
        strcat(buf, "\"");
    }
    if (!filt.show_exp)
    {
        strcat(buf, ", income only");
    }
    else if (!filt.show_inc)
    {
        strcat(buf, ", spending only");
    }
}

/* ---- new document, defaults and sample data ---- */

static void free_all(void)
{
    ntrans = 0;
    ncats = 0;
    nview = 0;
}

void data_init(void)
{
    filter_reset();
    data_new();
}

void data_new(void)
{
    free_all();
    cat_add("Housing", 0, 75000L);
    cat_add("Utilities", 1, 18000L);
    cat_add("Groceries", 2, 35000L);
    cat_add("Transport", 3, 12000L);
    cat_add("Eating Out", 4, 8000L);
    cat_add("Entertainment", 5, 6000L);
    cat_add("Clothing", 6, 5000L);
    cat_add("Health", 7, 3000L);
    cat_add("Insurance", 8, 4500L);
    cat_add("Gifts", 9, 3000L);
    cat_add("Holidays", 10, 10000L);
    cat_add("Household", 11, 4000L);
    cat_add("Income", 12, 0L);
    cat_add("Other", 13, 0L);
    dirty = 0;
    data_rebuild_view();
}

static unsigned long seed;
static int rnd(int n)
{
    seed = seed * 1103515245UL + 12345UL;
    return (int)((seed >> 16) % (unsigned long)n);
}

static void add_sample(long date, const char *cat, const char *item, long pence, int income)
{
    TRANS t;
    int c = cat_find(cat);
    memset(&t, 0, sizeof(t));
    t.date = date;
    t.cat = (short)(c < 0 ? 0 : c);
    t.amount = pence;
    t.flags = income ? TF_INCOME : 0;
    str_copy(t.item, item, ITEMLEN);
    data_add(&t);
}

void data_sample(void)
{
    static const char *shops[] = {"Tesco", "Co-op", "Lidl", "Morrisons", "Farmers market"};
    static const char *eats[] = {"Pizza", "Curry house", "Fish and chips", "Cafe lunch", "Pub meal"};
    static const char *fun[] = {"Cinema", "Concert tickets", "Books", "Games", "Football"};
    static const char *house[] = {"Light bulbs", "Cleaning stuff", "Kettle", "Bedding", "Paint"};
    long start = month_add(today(), -12), m, last = today();
    int i, k, mo;

    data_new();
    seed = 1985;
    for (i = 0; i <= 12; i++)
    {
        m = month_add(start, i);
        mo = (int)((m / 100) % 100);
        add_sample(m + 24, "Income", "Salary", 245000L + rnd(5) * 1000L, 1);
        add_sample(m, "Housing", "Rent", 72500L, 0);
        add_sample(m + 4, "Utilities", "Electricity", 6500L + rnd(4000), 0);
        add_sample(m + 4, "Utilities", "Gas", 4500L + (mo <= 3 || mo >= 11 ? 4000L : 0) + rnd(2000), 0);
        add_sample(m + 9, "Utilities", "Broadband", 3200L, 0);
        add_sample(m + 9, "Utilities", "Water rates", 3800L, 0);
        add_sample(m + 14, "Insurance", "Home insurance", 2100L, 0);
        add_sample(m + 14, "Insurance", "Car insurance", 3900L, 0);
        for (k = 0; k < 4; k++)
        {
            add_sample(m + 1 + k * 7 + rnd(3), "Groceries", shops[rnd(5)], 4500L + rnd(6000), 0);
        }
        for (k = 0; k < 3; k++)
        {
            add_sample(m + 2 + rnd(26), "Transport", rnd(2) ? "Petrol" : "Bus pass", 1800L + rnd(4500), 0);
        }
        for (k = 0; k < 2 + rnd(3); k++)
        {
            add_sample(m + 1 + rnd(27), "Eating Out", eats[rnd(5)], 1200L + rnd(3500), 0);
        }
        for (k = 0; k < 1 + rnd(3); k++)
        {
            add_sample(m + 1 + rnd(27), "Entertainment", fun[rnd(5)], 800L + rnd(4000), 0);
        }
        if (rnd(3) == 0)
        {
            add_sample(m + 1 + rnd(27), "Clothing", rnd(2) ? "Shoes" : "Jumper", 2500L + rnd(6000), 0);
        }
        if (rnd(4) == 0)
        {
            add_sample(m + 1 + rnd(27), "Health", "Prescription", 990L, 0);
        }
        if (rnd(2) == 0)
        {
            add_sample(m + 1 + rnd(27), "Household", house[rnd(5)], 500L + rnd(3000), 0);
        }
        if (rnd(5) == 0)
        {
            add_sample(m + 1 + rnd(27), "Gifts", "Birthday present", 1500L + rnd(3000), 0);
        }
        if (mo == 8)
        {
            add_sample(m + 3, "Holidays", "Summer holiday", 85000L, 0);
        }
        if (mo == 12)
        {
            add_sample(m + 18, "Gifts", "Christmas presents", 32000L, 0);
        }
    }
    /* drop anything dated after today */
    for (i = ntrans - 1; i >= 0; i--)
    {
        if (trans[i].date > last)
        {
            data_delete(i);
        }
    }
    dirty = 1;
    data_rebuild_view();
}

/* ---- files ---- */

typedef struct OUT
{
    char *b;
    long n, room;
    int bad;
} OUT;

static void put(OUT *o, const char *s)
{
    long n = strlen(s);
    if (o->bad)
    {
        return;
    }
    if (o->n + n + 1 > o->room)
    {
        char *q = realloc(o->b, o->room = (o->n + n) * 3 / 2 + 2000);
        if (!q)
        {
            o->bad = 1;
            return;
        }
        o->b = q;
    }
    strcpy(o->b + o->n, s);
    o->n += n;
}

static char *all_of(OUT *o, long *size)
{
    if (o->bad)
    {
        free(o->b);
        return NULL;
    }
    *size = o->n;
    return o->b;
}

/* no lines and bars in it */
static char *clean(char *d, const char *s)
{
    int i;
    for (i = 0; s[i]; i++)
    {
        d[i] = s[i] == '|' || s[i] == '\n' || s[i] == '\r' ? '/' : s[i];
    }
    d[i] = 0;
    return d;
}

char *data_text(long *size)
{
    OUT o;
    char b[140], x[40], y[40];
    int i;
    memset(&o, 0, sizeof o);
    put(&o, "EDCOUNTS 1\r\n");
    sprintf(b, "S|%s\r\n", currency);
    put(&o, b);
    for (i = 0; i < ncats; i++)
    {
        sprintf(b, "C|%s|%d|%ld\r\n", clean(x, cats[i].name), cats[i].hue, cats[i].budget);
        put(&o, b);
    }
    for (i = 0; i < ntrans; i++)
    {
        TRANS *t = &trans[i];
        sprintf(b, "T|%ld|%d|%ld|%d|%s|%s\r\n", t->date, t->cat, t->amount, t->flags, clean(x, t->item), clean(y, t->note));
        put(&o, b);
    }
    return all_of(&o, size);
}

/* cuts a line at its bars; how many parts */
static int split(char *s, char **part, int most)
{
    int n = 0;
    part[n++] = s;
    for (; *s && n < most; s++)
    {
        if (*s == '|')
        {
            *s = 0;
            part[n++] = s + 1;
        }
    }
    return n;
}

int data_load(const char *path)
{
    char *text = file_read(path, NULL), *l, *next, *part[8];
    TRANS t;
    int n;
    if (!text)
    {
        return 0;
    }
    if (strncmp(text, "EDCOUNTS", 8))
    {
        free(text);
        return -1;
    }
    free_all();
    filt.cat = -1;
    for (l = text; *l; l = next)
    {
        next = l + strcspn(l, "\r\n");
        while (*next == '\r' || *next == '\n')
        {
            *next++ = 0;
        }
        n = split(l, part, 8);
        if (*l == 'S' && n >= 2)
        {
            str_copy(currency, part[1], 3);
        }
        else if (*l == 'C' && n >= 4 && ncats < MAXCATS)
        {
            str_copy(cats[ncats].name, part[1], CATLEN);
            cats[ncats].hue = atoi(part[2]) % NHUES;
            cats[ncats].hue = cats[ncats].hue < 0 ? 0 : cats[ncats].hue;
            cats[ncats++].budget = atol(part[3]);
        }
        else if (*l == 'T' && n >= 6 && valid_date(atol(part[1])))
        {
            memset(&t, 0, sizeof t);
            t.date = atol(part[1]);
            t.cat = atoi(part[2]);
            t.amount = labs(atol(part[3]));
            t.flags = atoi(part[4]) & TF_INCOME;
            str_copy(t.item, part[5], ITEMLEN);
            str_copy(t.note, n > 6 ? part[6] : "", NOTELEN);
            if (data_add(&t) < 0)
            {
                break;
            }
        }
    }
    free(text);
    if (!ncats)
    {
        cat_add("Other", 13, 0);
    }
    for (n = 0; n < ntrans; n++)
    {
        if (trans[n].cat < 0 || trans[n].cat >= ncats)
        {
            trans[n].cat = ncats - 1;
        }
    }
    dirty = 0;
    data_rebuild_view();
    return 1;
}

static void put_cell(OUT *o, const char *s)
{
    char b[2 * ITEMLEN + 4], *q = b;
    *q++ = '"';
    for (; *s; s++)
    {
        if (*s == '"')
        {
            *q++ = '"';
        }
        *q++ = *s;
    }
    strcpy(q, "\",");
    put(o, b);
}

char *data_csv(long *size)
{
    OUT o;
    char b[60], d[16];
    int i;
    memset(&o, 0, sizeof o);
    put(&o, "Date,Category,Item,Note,Type,Amount\r\n");
    for (i = 0; i < nview; i++)
    {
        TRANS *t = &trans[view[i]];
        int in = t->flags & TF_INCOME;
        fmt_date(t->date, d);
        sprintf(b, "%s,", d);
        put(&o, b);
        put_cell(&o, cats[t->cat].name);
        put_cell(&o, t->item);
        put_cell(&o, t->note);
        sprintf(b, "%s,%s%ld.%02ld\r\n", in ? "Income" : "Expense", in ? "" : "-", t->amount / 100, t->amount % 100);
        put(&o, b);
    }
    return all_of(&o, size);
}

/* the next cell of a line. 0: it was the last one */
static int cell(char **s, char *b, int size, int comma)
{
    char *p = *s;
    int n = 0, quoted = *p == '"';
    p += quoted;
    while (*p && (quoted || (*p != comma && *p != '\r' && *p != '\n')))
    {
        if (quoted && *p == '"')
        {
            if (p[1] != '"')
            {
                quoted = 0;
                p++;
                continue;
            }
            p++;
        }
        if (n < size - 1)
        {
            b[n++] = *p;
        }
        p++;
    }
    b[n] = 0;
    if (*p == comma)
    {
        *s = p + 1;
        return 1;
    }
    p += *p == '\r';
    p += *p == '\n';
    *s = p;
    return 0;
}

int data_import(char *s)
{
    static const struct { const char *name; int what; } known[] =
    {
        { "Date", 'd' }, { "Category", 'c' }, { "Item", 'i' }, { "Description", 'i' }, { "Payee", 'i' }, { "Details", 'i' }, { "Note", 'n' }, { "Notes", 'n' }, { "Memo", 'n' }, { "Type", 't' },
        { "Amount", 'a' }, { "Value", 'a' }, { "Paid out", 'o' }, { "Money out", 'o' }, { "Debit", 'o' }, { "Paid in", 'p' }, { "Money in", 'p' }, { "Credit", 'p' }, { NULL, 0 }
    };
    char what[30], b[120];
    int cols = 0, n = 0, i, go, comma, dates = 0, money = 0, before = ntrans;
    i = strcspn(s, "\r\n");
    comma = memchr(s, '\t', i) ? '\t' : memchr(s, ';', i) && !memchr(s, ',', i) ? ';' : ',';
    do
    {
        go = cell(&s, b, sizeof b, comma);
        for (i = 0; known[i].name && stricmp(known[i].name, b); i++)
        {
        }
        if (cols < 30)
        {
            what[cols++] = known[i].what;
            dates |= known[i].what == 'd';
            money |= known[i].what == 'a' || known[i].what == 'o' || known[i].what == 'p';
        }
    }
    while (go);
    if (!dates || !money)
    {
        return -1;
    }
    while (*s)
    {
        TRANS t;
        char cat[CATLEN + 1] = "";
        int typed = 0, income = 0;
        long v;
        memset(&t, 0, sizeof t);
        i = 0;
        do
        {
            char *p = b;
            go = cell(&s, b, sizeof b, comma);
            switch (i < cols && *b ? what[i] : 0)
            {
                case 'd': t.date = date_of(b); break;
                case 'c': str_copy(cat, b, CATLEN); break;
                case 'i': str_copy(t.item, b, ITEMLEN); break;
                case 'n': str_copy(t.note, b, NOTELEN); break;
                case 't': typed = 1; income = !stricmp(b, "Income") || !stricmp(b, "Credit"); break;
                case 'a':
                case 'o':
                case 'p':
                {
                    int minus;
                    while (*p == ' ' || *p == '+')
                    {
                        p++;
                    }
                    minus = *p == '-';
                    if (parse_money(p + minus, &v) && v)
                    {
                        t.amount = v;
                        if (!typed)
                        {
                            income = what[i] == 'p' || (what[i] == 'a' && !minus);
                        }
                    }
                }
            }
            i++;
        }
        while (go);
        if (!t.date || !t.amount)
        {
            continue;
        }
        t.flags = income ? TF_INCOME : 0;
        i = cat_find(*cat ? cat : income ? "Income" : "Other");
        if (i < 0)
        {
            i = cat_add(*cat ? cat : "Other", ncats % NHUES, 0);
        }
        t.cat = i < 0 ? ncats - 1 : i;
        for (i = 0; i < before; i++)            /* the same table twice does no harm */
        {
            if (trans[i].date == t.date && trans[i].amount == t.amount && trans[i].flags == t.flags && !stricmp(trans[i].item, t.item) && !strcmp(trans[i].note, t.note))
            {
                break;
            }
        }
        if (i == before)
        {
            if (data_add(&t) < 0)
            {
                break;
            }
            n++;
        }
    }
    data_rebuild_view();
    return n;
}

/* what the charts are about, if the filter leaves it open */
void view_period(long *from, long *to)
{
    int i;
    *from = filt.from;
    *to = filt.to;
    for (i = 0; i < nview && (!filt.from || !filt.to); i++)
    {
        long d = trans[view[i]].date;
        if (!filt.from && (!*from || d < *from))
        {
            *from = d;
        }
        if (!filt.to && d > *to)
        {
            *to = d;
        }
    }
    *from = *from ? *from : month_first(today());
    *to = *to ? *to : today();
}
