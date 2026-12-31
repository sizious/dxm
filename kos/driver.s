! driver.s - the ARM driver, linked into the program (assembled from the
! repository root, see Makefile.dc)

	.section .rodata

	.balign	32
	.globl	_dxm_driver
_dxm_driver:
	.incbin	"driver/player.bin"
	.balign	4
	.globl	_dxm_driver_end
_dxm_driver_end:
