; SpIDE form
form chart "Charts" window 520 296 sizable remember
toolbar bar 0 0 520 24 "=PIE.IMG ~Where the money goes?\n=BARS.IMG ~Spent and budget?\n=LINES.IMG ~Month by month?\n-\n=COPY.IMG ~Copy, for drawing programs\n=SAVE.IMG ~Save as a drawing" click=on_chart_bar across=stretch
label line 8 28 504 16 "" across=stretch
canvas picture 0 48 520 248 "" draw=on_chart_draw click=on_chart_click across=stretch down=stretch
