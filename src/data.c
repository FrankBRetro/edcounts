/*
 * EdCounts - data model: transactions, categories, filter, files.
 * Contains no AES/VDI calls, so it can be tested on any host.
 *
 * Copyright (c) 2026 Francis C Bullen
 * SPDX-License-Identifier: MIT
 * See the LICENSE file for the full licence text.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "edcounts.h"

TRANS    *trans;
int       ntrans;
static int trans_cap;
CATEGORY  cats[MAXCATS];
int       ncats;
FILTER    filt;
int      *view;
int       nview;
static int view_cap;
int       sort_key = SORT_DATE, sort_rev = 1;
int       dirty;
char      doc_path[256];
char      currency[4] = "\x9c";       /* pound sign in the Atari charset */

static const char *mnames[12] = {
	"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"
};

/* ------------------------------------------------------------------ */
/* String helpers                                                      */
/* ------------------------------------------------------------------ */

void str_copy(char *dst, const char *src, int max)
{
	int i;
	for (i = 0; i < max && src[i]; i++)
		dst[i] = src[i];
	dst[i] = 0;
}

int str_icontains(const char *hay, const char *needle)
{
	int i, j;
	if (!needle[0])
		return 1;
	for (i = 0; hay[i]; i++) {
		for (j = 0; needle[j] && hay[i + j]; j++)
			if (tolower((unsigned char)hay[i + j]) != tolower((unsigned char)needle[j]))
				break;
		if (!needle[j])
			return 1;
	}
	return 0;
}

static void str_trim(char *s)
{
	int n = (int)strlen(s), i = 0;
	while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '_'))
		s[--n] = 0;
	while (s[i] == ' ')
		i++;
	if (i)
		memmove(s, s + i, strlen(s + i) + 1);
}

/* ------------------------------------------------------------------ */
/* Money and dates                                                     */
/* ------------------------------------------------------------------ */

void fmt_money(long pence, char *buf)
{
	char digits[24], *p = buf;
	unsigned long v;
	int n, i, lead;

	if (pence < 0) {
		*p++ = '-';
		v = (unsigned long)(-pence);
	} else
		v = (unsigned long)pence;
	strcpy(p, currency);
	p += strlen(currency);
	sprintf(digits, "%lu", v / 100);
	n = (int)strlen(digits);
	lead = n % 3;
	if (lead == 0)
		lead = 3;
	for (i = 0; i < n; i++) {
		if (i && (i - lead) % 3 == 0 && i >= lead)
			*p++ = ',';
		*p++ = digits[i];
	}
	sprintf(p, ".%02lu", v % 100);
}

void fmt_money_short(long pence, char *buf)
{
	long pounds = pence / 100;
	char *p = buf;
	if (pounds < 0) {
		*p++ = '-';
		pounds = -pounds;
	}
	if (pounds >= 100000L)
		sprintf(p, "%s%ldk", currency, pounds / 1000);
	else if (pounds >= 10000L)
		sprintf(p, "%s%ld.%ldk", currency, pounds / 1000, (pounds % 1000) / 100);
	else
		sprintf(p, "%s%ld", currency, pounds);
}

int parse_money(const char *s, long *pence)
{
	long whole = 0, frac = 0;
	int nd = 0, nf = 0, dot = 0;

	while (*s == ' ' || (unsigned char)*s == 0x9c || *s == '$' || *s == '_')
		s++;
	for (; *s; s++) {
		if (*s >= '0' && *s <= '9') {
			if (dot) {
				if (nf < 2) {
					frac = frac * 10 + (*s - '0');
					nf++;
				}
			} else {
				if (whole > 9999999L)
					return 0;
				whole = whole * 10 + (*s - '0');
				nd++;
			}
		} else if (*s == '.' && !dot)
			dot = 1;
		else if (*s == ',' && !dot)
			;
		else if (*s == ' ' || *s == '_')
			;
		else
			return 0;
	}
	if (!nd && !nf)
		return 0;
	if (nf == 1)
		frac *= 10;
	*pence = whole * 100 + frac;
	return 1;
}

int days_in_month(int y, int m)
{
	static const char dm[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
	if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0))
		return 29;
	return (m >= 1 && m <= 12) ? dm[m - 1] : 30;
}

int valid_date(long d)
{
	int y = (int)(d / 10000), m = (int)((d / 100) % 100), dd = (int)(d % 100);
	return y >= 1900 && y <= 2199 && m >= 1 && m <= 12 &&
	       dd >= 1 && dd <= days_in_month(y, m);
}

void fmt_date(long d, char *buf)
{
	if (!d) {
		strcpy(buf, "--/--/----");
		return;
	}
	sprintf(buf, "%02d/%02d/%04d", (int)(d % 100), (int)((d / 100) % 100),
	        (int)(d / 10000));
}

void date_to_field(long d, char *buf)
{
	if (!d)
		buf[0] = 0;
	else
		sprintf(buf, "%02d%02d%04d", (int)(d % 100), (int)((d / 100) % 100),
		        (int)(d / 10000));
}

long field_to_date(const char *s)
{
	int i;
	long dd, mm, yy, d;
	for (i = 0; i < 8; i++)
		if (s[i] < '0' || s[i] > '9')
			return 0;
	dd = (s[0] - '0') * 10 + (s[1] - '0');
	mm = (s[2] - '0') * 10 + (s[3] - '0');
	yy = atol(s + 4);
	d = yy * 10000L + mm * 100 + dd;
	return valid_date(d) ? d : 0;
}

long today(void)
{
	time_t t = time(NULL);
	struct tm *tm = localtime(&t);
	if (!tm)
		return 20260101L;
	return (tm->tm_year + 1900L) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday;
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

/* ------------------------------------------------------------------ */
/* Categories                                                          */
/* ------------------------------------------------------------------ */

int cat_find(const char *name)
{
	int i;
	for (i = 0; i < ncats; i++) {
		const char *a = cats[i].name, *b = name;
		while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b))
			a++, b++;
		if (!*a && !*b)
			return i;
	}
	return -1;
}

int cat_add(const char *name, int hue, long budget)
{
	if (ncats >= MAXCATS)
		return -1;
	str_copy(cats[ncats].name, name, CATLEN);
	str_trim(cats[ncats].name);
	if (!cats[ncats].name[0])
		strcpy(cats[ncats].name, "Unnamed");
	cats[ncats].hue = (short)(hue % NHUES);
	cats[ncats].budget = budget;
	dirty = 1;
	return ncats++;
}

void cat_delete(int c, int moveto)
{
	int i;
	if (c < 0 || c >= ncats)
		return;
	for (i = 0; i < ntrans; i++) {
		if (trans[i].cat == c)
			trans[i].cat = (short)moveto;
	}
	for (i = 0; i < ntrans; i++)
		if (trans[i].cat > c)
			trans[i].cat--;
	memmove(&cats[c], &cats[c + 1], (ncats - c - 1) * sizeof(CATEGORY));
	ncats--;
	if (filt.cat == c)
		filt.cat = -1;
	else if (filt.cat > c)
		filt.cat--;
	dirty = 1;
}

int cat_usage(int c, long *total)
{
	int i, n = 0;
	long t = 0;
	for (i = 0; i < ntrans; i++)
		if (trans[i].cat == c) {
			n++;
			t += (trans[i].flags & TF_INCOME) ? -trans[i].amount : trans[i].amount;
		}
	if (total)
		*total = t;
	return n;
}

/* ------------------------------------------------------------------ */
/* Transactions and the filtered/sorted view                           */
/* ------------------------------------------------------------------ */

static int grow_trans(int need)
{
	if (need > trans_cap) {
		int ncap = trans_cap ? trans_cap * 2 : 256;
		TRANS *nt;
		while (ncap < need)
			ncap *= 2;
		nt = realloc(trans, ncap * sizeof(TRANS));
		if (!nt)
			return 0;
		trans = nt;
		trans_cap = ncap;
	}
	return 1;
}

int data_add(const TRANS *t)
{
	if (!grow_trans(ntrans + 1))
		return -1;
	trans[ntrans] = *t;
	dirty = 1;
	return ntrans++;
}

void data_update(int idx, const TRANS *t)
{
	if (idx >= 0 && idx < ntrans) {
		trans[idx] = *t;
		dirty = 1;
	}
}

void data_delete(int idx)
{
	if (idx < 0 || idx >= ntrans)
		return;
	memmove(&trans[idx], &trans[idx + 1], (ntrans - idx - 1) * sizeof(TRANS));
	ntrans--;
	dirty = 1;
}

int trans_matches(const TRANS *t)
{
	if (filt.from && t->date < filt.from)
		return 0;
	if (filt.to && t->date > filt.to)
		return 0;
	if (filt.cat >= 0 && t->cat != filt.cat)
		return 0;
	if ((t->flags & TF_INCOME) ? !filt.show_inc : !filt.show_exp)
		return 0;
	if (filt.text[0] && !str_icontains(t->item, filt.text) &&
	    !str_icontains(t->note, filt.text))
		return 0;
	return 1;
}

static int cmp_view(const void *a, const void *b)
{
	const TRANS *x = &trans[*(const int *)a], *y = &trans[*(const int *)b];
	long r = 0;
	switch (sort_key) {
	case SORT_CAT:
		r = strcmp(cats[x->cat].name, cats[y->cat].name);
		break;
	case SORT_ITEM:
		r = strcmp(x->item, y->item);
		break;
	case SORT_AMOUNT: {
		long ax = (x->flags & TF_INCOME) ? -x->amount : x->amount;
		long ay = (y->flags & TF_INCOME) ? -y->amount : y->amount;
		r = (ax > ay) - (ax < ay);
		break;
	}
	}
	if (r == 0)
		r = (x->date > y->date) - (x->date < y->date);
	if (r == 0)
		r = *(const int *)a - *(const int *)b;
	if (sort_rev)
		r = -r;
	return r < 0 ? -1 : (r > 0);
}

void data_rebuild_view(void)
{
	int i;
	if (ntrans > view_cap) {
		int *nv = realloc(view, (ntrans + 64) * sizeof(int));
		if (!nv) {
			nview = 0;
			return;
		}
		view = nv;
		view_cap = ntrans + 64;
	}
	nview = 0;
	for (i = 0; i < ntrans; i++)
		if (trans[i].cat >= 0 && trans[i].cat < ncats && trans_matches(&trans[i]))
			view[nview++] = i;
	if (nview > 1)
		qsort(view, nview, sizeof(int), cmp_view);
}

void view_totals(long *spent, long *income)
{
	int i;
	*spent = *income = 0;
	for (i = 0; i < nview; i++) {
		TRANS *t = &trans[view[i]];
		if (t->flags & TF_INCOME)
			*income += t->amount;
		else
			*spent += t->amount;
	}
}

void view_cat_totals(long spent[MAXCATS], long income[MAXCATS])
{
	int i;
	for (i = 0; i < MAXCATS; i++)
		spent[i] = income[i] = 0;
	for (i = 0; i < nview; i++) {
		TRANS *t = &trans[view[i]];
		if (t->flags & TF_INCOME)
			income[t->cat] += t->amount;
		else
			spent[t->cat] += t->amount;
	}
}

/* ------------------------------------------------------------------ */
/* Filter                                                              */
/* ------------------------------------------------------------------ */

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
	switch (preset) {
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
	case PERIOD_ALL:
		filt.from = filt.to = 0;
		break;
	}
	filt.preset = (short)preset;
}

void filter_describe(char *buf)
{
	char a[16], b[16];
	long t = today();
	switch (filt.preset) {
	case PERIOD_MONTH:
		sprintf(buf, "This month (%s %ld)", month_name((int)((t / 100) % 100)), t / 10000);
		break;
	case PERIOD_LASTMONTH:
		sprintf(buf, "Last month (%s %ld)", month_name((int)((filt.from / 100) % 100)),
		        filt.from / 10000);
		break;
	case PERIOD_3MONTHS:
		strcpy(buf, "Last 3 months");
		break;
	case PERIOD_YEAR:
		sprintf(buf, "Year %ld", t / 10000);
		break;
	case PERIOD_12MONTHS:
		strcpy(buf, "Last 12 months");
		break;
	case PERIOD_ALL:
		if (!filt.from && !filt.to) {
			strcpy(buf, "All dates");
			break;
		}
		/* fall through */
	default:
		if (filt.from) fmt_date(filt.from, a); else strcpy(a, "start");
		if (filt.to)   fmt_date(filt.to, b);   else strcpy(b, "end");
		sprintf(buf, "%s to %s", a, b);
		break;
	}
	if (filt.cat >= 0 && filt.cat < ncats) {
		strcat(buf, ", ");
		strcat(buf, cats[filt.cat].name);
	}
	if (filt.text[0]) {
		strcat(buf, ", \"");
		strncat(buf, filt.text, 16);
		strcat(buf, "\"");
	}
	if (!filt.show_exp)
		strcat(buf, ", income only");
	else if (!filt.show_inc)
		strcat(buf, ", spending only");
}

/* ------------------------------------------------------------------ */
/* New document, defaults and sample data                              */
/* ------------------------------------------------------------------ */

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
	cat_add("Housing",       0, 75000L);
	cat_add("Utilities",     1, 18000L);
	cat_add("Groceries",     2, 35000L);
	cat_add("Transport",     3, 12000L);
	cat_add("Eating Out",    4,  8000L);
	cat_add("Entertainment", 5,  6000L);
	cat_add("Clothing",      6,  5000L);
	cat_add("Health",        7,  3000L);
	cat_add("Insurance",     8,  4500L);
	cat_add("Gifts",         9,  3000L);
	cat_add("Holidays",     10, 10000L);
	cat_add("Household",    11,  4000L);
	cat_add("Income",       12,     0L);
	cat_add("Other",        13,     0L);
	doc_path[0] = 0;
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
	static const char *shops[] = { "Tesco", "Co-op", "Lidl", "Morrisons", "Farmers market" };
	static const char *eats[] = { "Pizza", "Curry house", "Fish and chips", "Cafe lunch", "Pub meal" };
	static const char *fun[] = { "Cinema", "Concert tickets", "Books", "Games", "Football" };
	static const char *house[] = { "Light bulbs", "Cleaning stuff", "Kettle", "Bedding", "Paint" };
	long start = month_add(today(), -12), m, last = today();
	int i, k, mo;

	data_new();
	seed = 1985;
	for (i = 0; i <= 12; i++) {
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
			add_sample(m + 1 + k * 7 + rnd(3), "Groceries", shops[rnd(5)], 4500L + rnd(6000), 0);
		for (k = 0; k < 3; k++)
			add_sample(m + 2 + rnd(26), "Transport", rnd(2) ? "Petrol" : "Bus pass", 1800L + rnd(4500), 0);
		for (k = 0; k < 2 + rnd(3); k++)
			add_sample(m + 1 + rnd(27), "Eating Out", eats[rnd(5)], 1200L + rnd(3500), 0);
		for (k = 0; k < 1 + rnd(3); k++)
			add_sample(m + 1 + rnd(27), "Entertainment", fun[rnd(5)], 800L + rnd(4000), 0);
		if (rnd(3) == 0)
			add_sample(m + 1 + rnd(27), "Clothing", rnd(2) ? "Shoes" : "Jumper", 2500L + rnd(6000), 0);
		if (rnd(4) == 0)
			add_sample(m + 1 + rnd(27), "Health", "Prescription", 990L, 0);
		if (rnd(2) == 0)
			add_sample(m + 1 + rnd(27), "Household", house[rnd(5)], 500L + rnd(3000), 0);
		if (rnd(5) == 0)
			add_sample(m + 1 + rnd(27), "Gifts", "Birthday present", 1500L + rnd(3000), 0);
		if (mo == 8)
			add_sample(m + 3, "Holidays", "Summer holiday", 85000L, 0);
		if (mo == 12)
			add_sample(m + 18, "Gifts", "Christmas presents", 32000L, 0);
	}
	/* drop anything dated after today */
	for (i = ntrans - 1; i >= 0; i--)
		if (trans[i].date > last)
			data_delete(i);
	dirty = 1;
	data_rebuild_view();
}

/* ------------------------------------------------------------------ */
/* File I/O                                                            */
/* ------------------------------------------------------------------ */

static void clean_field(char *dst, const char *src, int max)
{
	int i;
	for (i = 0; i < max && src[i]; i++)
		dst[i] = (src[i] == '|' || src[i] == '\n' || src[i] == '\r') ? '/' : src[i];
	dst[i] = 0;
}

int data_save(const char *path)
{
	FILE *f = fopen(path, "w");
	char a[ITEMLEN + 1], b[NOTELEN + 1];
	int i;
	if (!f)
		return 0;
	fprintf(f, "%s\n", FILE_MAGIC);
	fprintf(f, "S|%s\n", currency);
	for (i = 0; i < ncats; i++) {
		clean_field(a, cats[i].name, CATLEN);
		fprintf(f, "C|%s|%d|%ld\n", a, cats[i].hue, cats[i].budget);
	}
	for (i = 0; i < ntrans; i++) {
		clean_field(a, trans[i].item, ITEMLEN);
		clean_field(b, trans[i].note, NOTELEN);
		fprintf(f, "T|%ld|%d|%ld|%d|%s|%s\n", trans[i].date, trans[i].cat,
		        trans[i].amount, trans[i].flags, a, b);
	}
	if (fclose(f) != 0)
		return 0;
	str_copy(doc_path, path, 255);
	dirty = 0;
	return 1;
}

/* split a line on '|' in place; returns field count */
static int split(char *s, char **fld, int max)
{
	int n = 0;
	fld[n++] = s;
	while (*s && n < max) {
		if (*s == '|') {
			*s = 0;
			fld[n++] = s + 1;
		}
		s++;
	}
	return n;
}

int data_load(const char *path)
{
	FILE *f = fopen(path, "r");
	char line[256], *fld[8];
	int n, len;
	TRANS t;

	if (!f)
		return 0;
	if (!fgets(line, sizeof(line), f) || strncmp(line, "EDCOUNTS", 8) != 0) {
		fclose(f);
		return -1;
	}
	free_all();
	while (fgets(line, sizeof(line), f)) {
		len = (int)strlen(line);
		while (len && (line[len - 1] == '\n' || line[len - 1] == '\r'))
			line[--len] = 0;
		n = split(line, fld, 8);
		if (line[0] == 'S' && n >= 2) {
			str_copy(currency, fld[1], 3);
		} else if (line[0] == 'C' && n >= 4 && ncats < MAXCATS) {
			str_copy(cats[ncats].name, fld[1], CATLEN);
			cats[ncats].hue = (short)(atoi(fld[2]) % NHUES);
			cats[ncats].budget = atol(fld[3]);
			ncats++;
		} else if (line[0] == 'T' && n >= 6) {
			memset(&t, 0, sizeof(t));
			t.date = atol(fld[1]);
			t.cat = (short)atoi(fld[2]);
			t.amount = atol(fld[3]);
			t.flags = (short)atoi(fld[4]);
			str_copy(t.item, fld[5], ITEMLEN);
			if (n >= 7)
				str_copy(t.note, fld[6], NOTELEN);
			if (t.cat < 0)
				t.cat = 0;
			data_add(&t);
		}
	}
	fclose(f);
	if (ncats == 0)
		cat_add("Other", 13, 0);
	for (n = 0; n < ntrans; n++)
		if (trans[n].cat >= ncats)
			trans[n].cat = (short)(ncats - 1);
	str_copy(doc_path, path, 255);
	dirty = 0;
	data_rebuild_view();
	return 1;
}

static void csv_str(FILE *f, const char *s)
{
	fputc('"', f);
	for (; *s; s++) {
		if (*s == '"')
			fputc('"', f);
		fputc(*s, f);
	}
	fputc('"', f);
}

int data_export_csv(const char *path)
{
	FILE *f = fopen(path, "w");
	char d[16];
	int i;
	if (!f)
		return 0;
	fprintf(f, "Date,Category,Item,Type,Amount,Note\r\n");
	for (i = 0; i < nview; i++) {
		TRANS *t = &trans[view[i]];
		fmt_date(t->date, d);
		fprintf(f, "%s,", d);
		csv_str(f, cats[t->cat].name);
		fputc(',', f);
		csv_str(f, t->item);
		fprintf(f, ",%s,%s%ld.%02ld,", (t->flags & TF_INCOME) ? "Income" : "Expense",
		        (t->flags & TF_INCOME) ? "" : "-", t->amount / 100, t->amount % 100);
		csv_str(f, t->note);
		fprintf(f, "\r\n");
	}
	return fclose(f) == 0;
}
