; SpIDE form
form cats "Categories and budgets" window 520 224 remember
table list 8 8 264 208 "Category:17\nBudget:11>" change=on_cats_list
label l1 288 10 64 16 "Name:"
edit name 352 10 152 16 "" max=16
label l2 288 34 64 16 "Budget:"
edit budget 352 34 96 16 "" max=11
label l3 456 34 56 16 "a month"
label l4 288 58 64 16 "Colour:"
canvas colours 288 78 216 60 "" draw=on_hues_draw click=on_hues_click
label used 288 146 224 16 ""
button keep 288 172 104 16 "Keep" default click=on_keep
button add 400 172 104 16 "New" click=on_cat_add
button delete 288 198 104 16 "Delete" click=on_cat_delete
button done 400 198 104 16 "Close" cancel close
