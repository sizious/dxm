/* dxm.c - SH-4 side of dxm for KallistiOS, see dxm.h
 *
 * driver/player.bin is loaded at the start of sound RAM and the module at
 * 0x10000. The two CPUs talk through the XM_INFO structure at 0xb000 of sound
 * RAM (driver/dxm.h).
 *
 * This replaces dxm's own SH-4 side (control.c in the 0.9 release), which had
 * its own G2 bus accessors and a dxm_set_stereo() that wrote to the "play"
 * field.
 */

#include <kos.h>
#include <dc/spu.h>
#include <dc/g2bus.h>
#include "dxm.h"

extern const uint8_t dxm_driver[], dxm_driver_end[];

#define AICA_RAM        0xa0800000      /* sound RAM, as seen from the SH-4 */
#define AICA_RAM_SIZE   0x00200000
#define AICA_CHANNELS   0xa0700000      /* 64 voices, 0x80 bytes each */

#define DRIVER_ADDR     0x00000000
#define XM_INFO_ADDR    0x0000b000      /* same as in driver/dxm.h */
#define MODULE_ADDR     0x00010000      /* XM_HEADER_ADDR in driver/dxm.h */

/* Fields of XM_INFO. */
#define XM_STEREO       (AICA_RAM + XM_INFO_ADDR + 0)
#define XM_PLAY         (AICA_RAM + XM_INFO_ADDR + 4)
#define XM_DONE         (AICA_RAM + XM_INFO_ADDR + 12)
#define XM_MVOL         (AICA_RAM + XM_INFO_ADDR + 16)
#define XM_ORDER        (AICA_RAM + XM_INFO_ADDR + 24)
#define XM_ROW          (AICA_RAM + XM_INFO_ADDR + 32)

static void silence_voices(void) {
    int ch;

    for(ch = 0; ch < 64; ch++) {
        /* KYONEX with KYONB clear: key off, then volume to minimum. */
        g2_write_32(AICA_CHANNELS + ch * 0x80 + 0x00, 0x8000);
        g2_write_32(AICA_CHANNELS + ch * 0x80 + 0x28, 0xff00);
    }
}

int dxm_start(const void *module, size_t size) {
    size_t driver_size = (size_t)(dxm_driver_end - dxm_driver);
    uint64_t deadline;

    if(size > AICA_RAM_SIZE - MODULE_ADDR)
        return -1;

    spu_disable();                      /* ARM held in reset */
    silence_voices();
    spu_memset(0, 0, MODULE_ADDR);      /* driver, stack and XM_INFO */
    spu_memload(DRIVER_ADDR, (void *)dxm_driver, (driver_size + 3) & ~3);
    spu_memload(MODULE_ADDR, (void *)module, (size + 3) & ~3);
    spu_enable();                       /* ARM starts at 0: crt0.s */

    /* The driver sets "done" once its init_xm(0) has run. */
    deadline = timer_ms_gettime64() + 1000;
    while(g2_read_32(XM_DONE) == 0) {
        if(timer_ms_gettime64() > deadline) {
            dxm_stop();
            return -1;
        }
        thd_pass();
    }

    dxm_set_stereo(1);
    g2_write_32(XM_PLAY, 1);
    return 0;
}

void dxm_stop(void) {
    spu_disable();
    silence_voices();
}

void dxm_set_stereo(int stereo) {
    g2_write_32(XM_STEREO, stereo != 0);
}

void dxm_set_volume(int volume) {
    if(volume < 0)
        volume = 0;
    if(volume > 63)
        volume = 63;
    g2_write_32(XM_MVOL, volume);
}

void dxm_get_position(int *order, int *row) {
    if(order)
        *order = (int)g2_read_32(XM_ORDER);
    if(row)
        *row = (int)g2_read_32(XM_ROW);
}
