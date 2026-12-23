// put in front of every unit of the game (-include): its variables go to sections of their own, so that a save state finds them all in one piece
#pragma clang section bss = "st_bss" data = "st_data"
