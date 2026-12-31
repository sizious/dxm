/* main.c - plays a module with dxm and shows its position
 *
 * Up / down: volume. A: stereo or mono. START: quit.
 */

#include <kos.h>
#include "../kos/dxm.h"

KOS_INIT_FLAGS(INIT_IRQ | INIT_CONTROLLER | INIT_QUIET);

extern const uint8_t module[], module_end[];

static void print_line(int y, const char *text) {
    bfont_draw_str(vram_s + y * 640 + 40, 640, 1, text);
}

int main(int argc, char **argv) {
    uint32_t held = 0, last = ~0u;
    int volume = 40, stereo = 1, order, row;
    char line[48];

    (void)argc;
    (void)argv;

    print_line(60, "dxm - XM player for the Dreamcast");
    print_line(300, "Up/down: volume   A: stereo/mono");
    print_line(330, "START: quit");

    if(dxm_start(module, (size_t)(module_end - module)) < 0) {
        print_line(150, "The driver did not start");
        thd_sleep(3000);
        return 1;
    }

    for(;;) {
        maple_device_t *dev = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
        cont_state_t *st = dev ? (cont_state_t *)maple_dev_status(dev) : NULL;
        uint32_t pressed;

        held = st ? st->buttons : 0;
        pressed = held & ~last;
        last = held;

        if(pressed & CONT_START)
            break;
        if((pressed & CONT_DPAD_UP) && volume < 63)
            volume++;
        if((pressed & CONT_DPAD_DOWN) && volume > 0)
            volume--;
        if(pressed & CONT_A)
            stereo = !stereo;
        if(pressed) {
            dxm_set_volume(volume);
            dxm_set_stereo(stereo);
        }

        dxm_get_position(&order, &row);
        snprintf(line, sizeof(line), "Order %03d  Row %03d", order, row);
        print_line(150, line);
        snprintf(line, sizeof(line), "Volume %02d  %s", volume, stereo ? "stereo" : "mono  ");
        print_line(180, line);
        vid_waitvbl();
    }

    dxm_stop();
    return 0;
}
