; SpIDE form
form entry "New entry" window 376 188 remember key=on_entry_key
label l1 16 14 72 16 "Date:"
date day 96 12 136 20 ""
label l2 16 40 72 16 "Item:"
edit item 96 40 264 16 "" max=30 change=on_item
label l3 16 64 72 16 "Amount:"
edit amount 96 64 88 16 "" max=11
radio spent 200 64 72 16 "Spent" checked click=on_spent
radio income 280 64 80 16 "Income" click=on_spent
label l4 16 90 72 16 "Category:"
combo cat 96 88 176 18 "" change=on_entry_cat
canvas colour 280 88 40 18 "" draw=on_colour_draw
label l5 16 114 72 16 "Note:"
edit note 96 114 264 16 "" max=30
label said 16 136 344 16 ""
button save 16 160 80 16 "Save" default click=on_save
button another 104 160 80 16 "New" click=on_another
button delete 192 160 80 16 "Delete" click=on_delete
button done 280 160 80 16 "Close" cancel click=on_done
