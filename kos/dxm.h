/* dxm.h - XM playback with dxm (Lars Olsson, 2001) from a KallistiOS program
 *
 * dxm runs entirely on the AICA's ARM7: once started, the music costs nothing
 * to the SH-4. It owns the whole sound RAM and the ARM, so it can't be used
 * together with KOS' own sound driver (snd_init, snd_sfx, snd_stream).
 */

#ifndef DXM_KOS_H
#define DXM_KOS_H

#include <stddef.h>

#define DXM_VERSION "1.0"

/* Loads the driver and a module made by dxm_loader (.dxm, 4-byte aligned),
   and plays it in stereo. Returns < 0 if the module does not fit in sound RAM
   or if the driver does not answer. */
int dxm_start(const void *module, size_t size);

/* Stops the ARM and silences every voice. */
void dxm_stop(void);

/* 0 = mono, anything else = stereo. After dxm_start(). */
void dxm_set_stereo(int stereo);

/* Master volume, 0 to 63 (40 when the module starts). After dxm_start(). */
void dxm_set_volume(int volume);

/* What is being played, to synchronize effects. Either pointer can be NULL. */
void dxm_get_position(int *order, int *row);

#endif
