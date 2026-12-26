SECTIONS {
  . = 0x1000; .stub : { *(.stub) }
  . = 0x2000; .text : SUBALIGN(1) { *(.text) }   /* as ptasm aligns it */
  . = 0x3000; .data : { *(.data) }
}
