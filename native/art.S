.section .rdata,"dr"
.balign 16
.global artwork
artwork:
.incbin "plate.bin"
.global artwork_end
artwork_end:
.balign 8
/* Retain a base relocation even with fully RIP-relative generated code. */
.quad artwork
