! module.s - the module, linked into the program (assembled from the
! repository root, see Makefile.dc)

	.section .rodata

	.balign	32
	.globl	_module
_module:
	.incbin	"example/module.dxm"
	.balign	4
	.globl	_module_end
_module_end:
