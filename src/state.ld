/* the whole engine as one object: the game's variables (st_data, st_bss) and the code lie between marks, see u_state.c */
SECTIONS {
  .text : { st_c0 = .; *(.text) *(.text.*) *(.rodata) *(.rodata.*) . = ALIGN(4); st_c1 = .; }
  .data : { *(.data) *(.data.*) . = ALIGN(8); __start_st_data = .; *(st_data) . = ALIGN(8); __stop_st_data = .; }
  .bss : { *(.bss) *(.bss.*) *(COMMON) . = ALIGN(32); __start_st_bss = .; *(st_bss) . = ALIGN(8); __stop_st_bss = .; }
}
