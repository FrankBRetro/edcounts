EdCounts 2.0 - home accounts for GEM and MultiTOS
=================================================

EdCounts tracks what you spend (and earn) by item, by date and by
category, and shows where the money goes with colourful graphs.

Version 2 has a new interface, made with SpIDE from the spasm project.
It reads and writes the same .EDC files as version 1.


Getting started
---------------
Run EDCOUNTS.PRG. To see it with data straight away, choose File > Try
with sample data: it makes a year of example entries in a file of its
own, SAMPLE.EDC, beside your accounts. File > Open... goes back to them.

There is nothing to save: what you change is written a moment later. A
new file only takes the place of the old one once it is complete. If the
disk is full, EdCounts says so and keeps everything in memory.


Entering spending
-----------------
New entry (^N) opens the entry window. Type the item, the amount and
press Return. The window stays, with the same date, so that a pile of
receipts goes in quickly. Page Up and Page Down change the date by a day;
2026-12-25, 25.12.2026 and 25/12/2026 can all be typed.

When you type an item you have used before, EdCounts picks the category
it had the last time. Choose Income for wages and refunds.


The accounts
------------
Below the buttons are the period, the category, and whether you want to
see what was spent, the income or both. Letters in Find show only the
entries that have them in the item or note. The line at the bottom adds
up what is shown.

Click a heading to sort, again to reverse. The arrow keys walk through
the list, Return or a double click changes an entry, ^D deletes it and
^Z brings it back. Esc empties Find, ^A shows everything.


Charts and the summary
----------------------
The pie, spent and budget, month by month and the summary all show what
the period and the other choices of the accounts let through, and follow
at once when something changes. A double click on a category, a month or
a line of the summary shows the entries behind it.

Budgets are for a month; the bars mark the budget for the whole period
with a red line, and what is above it is red.

The chart window copies its picture into the clipboard, as a GEM drawing
for FDraw and others, or saves it as a .GEM file.


Categories and budgets
----------------------
^K. Choose one, change its name, budget or colour, and press Keep. What
is in a category that you delete goes to Other.

In 16 or more colours each category has its own colour; in ST medium and
mono the charts use patterns.


The icons on the desktop
------------------------
A double click on them does the common jobs, and the windows can be
closed meanwhile. If you would rather keep your own desktop, switch them
off in the Window menu; then closing the accounts ends the program.
Window > Theme... has the colours.


Other files and programs
------------------------
File > Import... adds the lines of a .CSV table, as banks give them: the
first line needs names such as Date, Description and Amount, or Paid out
and Paid in. What is there already is not added again. Files can also be
dropped on the windows, under MultiTOS.

File > Export... writes the entries that are shown as such a table, and
Send to FSheet opens them in the spreadsheet.

Accounts are plain text (.EDC):

    EDCOUNTS 1
    S|<currency symbol>
    C|<name>|<colour 0-14>|<monthly budget in pence>
    T|<yyyymmdd>|<category index>|<pence>|<1 = income>|<item>|<note>

Drop an .EDC file on EDCOUNTS.PRG, or install it as an application for
*.EDC on the desktop. EDCOUNTS.INF, next to the program, remembers the
last file and where the windows were. Long file names work where the AES
and the drive have them.


Scripts
-------
Under MultiTOS, with STREX, the port is EDCOUNTS.1. Money is written
12.50, days 2026-12-25; a category is its name.

    ADD date|item|amount|category|note     spent; the answer is its number.
                    Without a date it is today, without a category the one
                    that the item had the last time. INCOME is the same
    LIST            what is shown: number|date|category|item|amount|note
    COUNT           how many            GET n, DELETE n     one of them
    TOTAL [category], EARNED, LEFT      sums of what is shown
    PERIOD month, lastmonth, 3months, year, 12months, all, or two days
    CATEGORY [name], SEARCH [text], EVERYTHING
    CATEGORIES      name|budget         BUDGET name|amount
    CHART pie, bars or months, and a path: writes a GEM drawing
    SHOW pie, bars, months or summary: opens the window
    OPEN path, IMPORT path, EXPORT path, SAVE

    address 'EDCOUNTS.1' 'ADD |Tesco|12.50'

It also knows what every program made with SpIDE does: GET, SET, CLICK,
MENU, KEY, TYPE, FORMS, CONTROLS, THEME, ERROR, VERSION, QUIT.


Building
--------
    make            -> EDCOUNTS.PRG (every Atari), EDCNT030.PRG (68030 up)
    make test       -> runs the tests on a simulated Atari
    make release    -> copies the programs, README and LICENSE to release/

It needs the spasm project beside this folder, and nothing else.
EDCOUNTS.PRJ opens in SpIDE on the Atari too.


Known limits
------------
40 categories, 30 letters for an item and a note, 20 million pounds for
one entry; sums above 21 million are too big. The month chart shows the
last 36 months. Version 2 was tested in the simulator of the spasm
project so far, not on an Atari.


EdCounts is free software under the MIT licence, see LICENSE.
