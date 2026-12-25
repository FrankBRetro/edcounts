; SpIDE form
form main "EdCounts" window 600 280 sizable remember close=on_main_close done=on_main_done key=on_main_key drop=on_drop
toolbar bar 0 0 376 24 "=NEW.IMG ~New entry\n=EDIT.IMG ~Change\n=DELETE.IMG ~Delete\n-\n=COLOURS.IMG ~Categories and budgets\n-\n=PIE.IMG ~Where the money goes\n=BARS.IMG ~Spent and budget\n=LINES.IMG ~Month by month\n=TABLE.IMG ~Summary" click=on_bar across=stretch
label l1 384 5 48 16 "Find:" across=right
edit look 432 5 160 16 "" max=30 change=on_look across=right
combo period 4 28 160 18 "This month\nLast month\nLast 3 months\nThis year\nLast 12 months\nAll dates\nOther dates..." change=on_period
combo cat 172 28 176 18 "All categories" change=on_cat
check exp 364 29 96 16 "Spent" checked click=on_kind
check inc 468 29 96 16 "Income" checked click=on_kind
table list 0 50 600 210 "Date:10\nCategory:18\nItem:22\nAmount:12>\nNote:12" bar change=on_list click=on_list_open across=stretch down=stretch
label line 8 262 584 16 "" across=stretch down=bottom
