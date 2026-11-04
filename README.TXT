EdCounts 1.0 - home accounts for GEM and MultiTOS
=================================================

EdCounts tracks what you spend (and earn) by item, by date and by
category, and shows where the money goes with colourful graphs.

It is a well-behaved GEM program: every window, including the entry
editor and the settings dialogs, is non-modal, so you can keep the
ledger, a graph and the entry window open side by side while other
MultiTOS programs run. It has its own desktop with icons for the
common jobs.


Building
--------
You need the m68k-atari-mint cross toolchain with mintlib and gemlib.

    make            -> EDCOUNTS.PRG  (68000, runs on any ST/STE/TT/Falcon)
    make 020        -> EDCNT020.PRG  (68020+ build for TT/Falcon)
    make release    -> copies the program, README and LICENSE into release/

Ready-built binaries are in the release/ folder, so you can just copy
release/EDCOUNTS.PRG to your Atari without building anything.

No resource file is needed: menus, dialogs and icons are built at run
time, so the layout suits every resolution.

Source files (all 8.3 names):
    MAIN.C     start-up, event loop, menu commands, load/save
    DATA.C     entries, categories, filter, file format, CSV export
    WINDOW.C   window manager (rectangle-list redraws, iconify, tile)
    DIALOG.C   object-tree builder and non-modal dialogs in windows
    DESKTOP.C  own desktop with procedurally drawn colour icons
    MENU.C     menu bar
    LEDGER.C   ledger window
    FORMS.C    entry, categories, filter and about windows
    GRAPHS.C   pie chart, category bars, monthly trend
    SUMMARY.C  summary tables by category / item / month
    VDIUTIL.C  VDI helpers and the colour scheme


Getting started
---------------
Run EDCOUNTS.PRG. To see it with data straight away, choose
File > Load Sample Data, which makes a year of example household
entries. Then double-click the Pie Chart, Bar Chart or Trend icons.

You can also drop an .EDC file on EDCOUNTS.PRG, or install it as an
application for *.EDC on the desktop.


The desktop icons (double-click to use, drag to move)
-----------------------------------------------------
    New Entry   add spending or income
    Ledger      list of entries
    Categories  add, rename, recolour, budget or delete categories
    Pie Chart   share of spending per category
    Bar Chart   spending per category against budget
    Trend       stacked monthly spending with an income line
    Summary     tables by category, by item and by month
    Filter      choose dates, category, item text, spending/income
    Save, Open


Entering spending
-----------------
New Entry (^N) opens the entry window. Type the date (DD/MM/YYYY,
pre-filled with today), the item, the amount, pick a category with
the arrows or by clicking its name (pops up a list on AES 3.3+), and
press Return. The window stays open and clears ready for the next
one, keeping the date and category, so a pile of receipts goes in
quickly.

When you type an item you have used before, EdCounts picks the
category you used last time. Choose Income for wages and refunds.

Keys in dialogs: Tab/Down next field, Up previous field, Esc clears
the field, Return presses the default button.


Ledger
------
Click a column heading to sort by date, category, item or amount;
click again to reverse. Double-click or press Return to edit an entry,
Delete to remove it, Insert to add one. The info line shows the
current filter with totals in, out and net.


Graphs and summaries
--------------------
All graphs follow the current filter (Period menu or Filter window),
and redraw as soon as you add or change anything. Resize them freely.

Double-click a category in the pie legend or the bar chart, a month
column in the trend chart, or any row in the Summary window, and the
ledger opens filtered to just those entries.

Budgets are monthly; the bar chart marks the budget for the whole
filtered period with a red line, and amounts over budget turn red.


Colours
-------
EdCounts keeps the system palette. In 16 or more colours each
category has its own colour; in ST medium (4 colours) and mono,
fill patterns are combined with colour so categories still stand
apart in the graphs.


MultiTOS notes
--------------
- registers its name in the Desk menu (menu_register)
- understands AP_TERM, asking to save unsaved changes at shutdown
- all redraws go through the AES rectangle list; text editing in
  dialogs is done that way too rather than with objc_edit
- iconify supported where the AES offers it
- waits in evnt_multi with no polling, so it costs nothing when idle


Files
-----
Accounts are saved as plain text (.EDC):

    EDCOUNTS 1
    S|<currency symbol>
    C|<name>|<colour 0-14>|<monthly budget in pence>
    T|<yyyymmdd>|<category index>|<pence>|<1 = income>|<item>|<note>

EDCOUNTS.INF (next to the program) remembers the last file, the
period and the sort order.

File > Export CSV writes the entries in the current filter as CSV for
spreadsheets.


Licence
-------
EdCounts is Copyright (c) 2026 Francis C Bullen and is released under
the MIT licence; see the LICENSE file.

EDCOUNTS.PRG is linked with gemlib and mintlib, which have their own
licences (gemlib is LGPL). If you hand out the .PRG, include this
source or say where to get it, so people can rebuild it against their
own copy of those libraries.
