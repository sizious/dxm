/* aica.c - sound hardware routines */

#include "types.h"
#include "dxm.h"
#include "aica.h"

/* only define if debugging */
//#define DEBUG	1

/* hw-regs */
static aica_vox_t *AICA_VOX = (aica_vox_t *)0x00800000;

/* prototypes */
void hw_init(void);
void hw_play_waveform(XM_SM_HEADER *, uint32, uint32, uint32);
void hw_change_waveform(XM_SM_HEADER *, uint32, uint32);
void hw_invert_byte(XM_SM_HEADER *, uint32);
void hw_set_vol_pan_freq(uint8, uint8, uint32, uint8, uint32);
uint32 random(void);

/* private prototypes */
static uint16 convert_freq(uint32);
static uint16 convert_pan_vol(uint32, uint32);
static uint16 convert_volume2(uint32, uint32);

/* DreamAgain fix: very short loops (chip music) are played from a buffer of
   the channel, so that hw_change_waveform() can put another waveform there
   while it plays. NULL: the channel is not playing from its buffer. */
#define WAVE_MAX	128
static uint8 wave_buf[32][WAVE_MAX + 4];
static XM_SM_HEADER *wave_hdr[32];	/* what the note started with */
static XM_SM_HEADER *wave_cur[32];	/* what is in the buffer now */
static uint8 looped[32];		/* the channel plays a loop */

static const char id[] __attribute__ ((section (".text"))) =
	"dxm $Id: aica.c,v 1.1.1.1 2001/09/08 10:48:15 ejstans Exp $";

/* taken from Dan Potters s3mplay but I'm not sure it is correct */
/* neither of these are correct, so im just using the linear volume
   directly (this is not correct either but will save a few bytes of
   memory and actually sounds somewhat better */
/*
static uint8 VolTab[] = {
	0xff, 0x4a, 0x48, 0x47, 0x46, 0x44, 0x43, 0x42, 0x40, 0x3f,
	0x3e, 0x3c, 0x3b, 0x3a, 0x38, 0x37, 0x36, 0x35, 0x33, 0x32,
	0x31, 0x30, 0x2e, 0x2d, 0x2c, 0x2b, 0x2a, 0x28, 0x27, 0x26,
	0x25, 0x24, 0x23, 0x22, 0x20, 0x1f, 0x1e, 0x1d, 0x1c, 0x1b,
	0x1a, 0x19, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11, 0x10,
	0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x09, 0x08, 0x07, 0x06,
	0x05, 0x04, 0x03, 0x01, 0x00,
*/
/*
	0xff, 0x7f, 0x69, 0x5d, 0x54, 0x4d, 0x47, 0x43, 0x3f, 0x3b,
	0x38, 0x35, 0x32, 0x30, 0x2d, 0x2b, 0x29, 0x27, 0x26, 0x24,
	0x22, 0x21, 0x1f, 0x1e, 0x1d, 0x1b, 0x1a, 0x19, 0x18, 0x17,
	0x16, 0x15, 0x14, 0x13, 0x12, 0x11, 0x10, 0x0f, 0x0f, 0x0e,
	0x0d, 0x0c, 0x0b, 0x0b, 0x0a, 0x09, 0x09, 0x08, 0x07, 0x07,
	0x06, 0x05, 0x05, 0x04, 0x04, 0x03, 0x03, 0x02, 0x02, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00,

};

*/

/* initialize hw-registers */
void
hw_init()
{
	sint32 i, j;
	uint32 *p;

	*(uint32 *)0x00802800 = 0;

	/* reset the 64 voice channels */
	for (i = 0; i < 64; i++) {
		AICA_VOX[i].cfg_addr_hi = 0x8000;
		AICA_VOX[i].addr_lo = 0;
		AICA_VOX[i].loop_start = 0;
		AICA_VOX[i].loop_end = 0;
		AICA_VOX[i].adsr1 = 0x0000;
		AICA_VOX[i].adsr2 = 0x0000;
		AICA_VOX[i].pitch = 0;
		AICA_VOX[i].lfo1 = 0x0000;
		AICA_VOX[i].lfo2 = 0;
		AICA_VOX[i].pan_volume = 0;
		AICA_VOX[i].volume2 = 0x0020;
		AICA_VOX[i].unknown[0] = 0x1fff;
		AICA_VOX[i].unknown[1] = 0x1fff;
		AICA_VOX[i].unknown[2] = 0x1fff;
		AICA_VOX[i].unknown[3] = 0x1fff;
		AICA_VOX[i].unknown[4] = 0x1fff;
		for (j = 5; j < 21; j++) {
			AICA_VOX[i].unknown[j] = 0;
		}
	}
	p = (uint32 *)0x00803400;
	for (i = 0; i < 0x0800/4; i++) {
		p[i] = 0;
	}
	p = (uint32 *)0x00803000;
	for (i = 0; i < 0x0200/4; i++) {
		p[i] = 0;
	}
	p = (uint32 *)0x00803200;
	for (i = 0; i < 0x0100/4; i++) {
		p[i] = 0;
	}
	p = (uint32 *)0x00804000;
	for (i = 0; i < 0x0400/4; i++) {
		p[i] = 0;
	}

	for (i = 0; i < 8; i++) {
		*(uint32 *)0x00802d04 = 0x0008;
		__asm__("nop");
		__asm__("nop");
		__asm__("nop");
		__asm__("nop");
	}
	*(uint32 *)0x00802800 = 15;

	/* DreamAgain fix: dxm 0.9 never enabled its timer interrupt; it only
	   worked if something before it (the boot ROM sound driver) had left
	   timer A routed to the ARM FIQ. Set it up here: timer A (bit 6),
	   interrupt level 2 (what the FIQ handler in crt0.s checks), first
	   period as in crt0.s (10 samples at 44.1 kHz: 4410 Hz). */
	*(volatile uint32 *)0x00802890 = 256 - (44100 / 4410);	/* TIMER A */
	*(volatile uint32 *)0x008028a8 = 0x18;	/* SCILV0 */
	*(volatile uint32 *)0x008028ac = 0x50;	/* SCILV1: bit 6 -> level 2 */
	*(volatile uint32 *)0x008028b0 = 0x08;	/* SCILV2 */
	*(volatile uint32 *)0x008028a4 = 0x40;	/* SCIRE: clear timer A */
	*(volatile uint32 *)0x0080289c = 0x40;	/* SCIEB: enable timer A */

}

/* 8 bits, forward loop, fits in a channel's buffer */
static uint32
is_short_loop(my_sm_hdr)
	XM_SM_HEADER *my_sm_hdr;
{
	return (((my_sm_hdr->type & 0xf3) == 0x01)
		&& my_sm_hdr->loop_end <= WAVE_MAX);
}

void
hw_play_waveform(my_sm_hdr, ch, sample_offset, freq)
	XM_SM_HEADER *my_sm_hdr;
	uint32 ch;
	uint32 sample_offset;
	uint32 freq;
{

	uint32 loop = 0;
	uint32 format = 0;
	uint32 i;
	uint32 addr = (uint32)(my_sm_hdr->data) + sample_offset;

	/* the following can be used to mask out channels */

#ifdef DEBUG
	switch (ch) {
		case 9:
		case 10:
		case 11:
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
		case 22:
		case 23:
			break;
		default:
			return;
			break;
	}
#endif	/* DEBUG */


	/* must change sample type later if ADPCM is to be supported */
	if ((my_sm_hdr->type & 0x10) == 0x10) {
		format = 0;
		/* DreamAgain fix: the offset is in frames, 2 bytes each here */
		addr += sample_offset;
	} else {
		format = 1;
	}

	/* stop any previous sound */
	AICA_VOX[ch].cfg_addr_hi = KEYOFF;

	/* DreamAgain fix: see hw_change_waveform() */
	wave_hdr[ch] = wave_cur[ch] = 0;
	looped[ch] = my_sm_hdr->type & 0x03;
	if (sample_offset == 0 && is_short_loop(my_sm_hdr)) {
		for (i = 0; i < my_sm_hdr->loop_end; i++) {
			wave_buf[ch][i] = ((uint8 *)addr)[i];
		}
		wave_buf[ch][i] = wave_buf[ch][my_sm_hdr->loop_start];
		addr = (uint32)wave_buf[ch];
		wave_hdr[ch] = wave_cur[ch] = my_sm_hdr;
	}

	/* set lo-order bits of waveform address */
	AICA_VOX[ch].addr_lo = addr & 0xffff;
	switch (my_sm_hdr->type>>5) {
		case 0:
			/* short waveform */
			AICA_VOX[ch].loop_start = my_sm_hdr->loop_start - sample_offset;
			AICA_VOX[ch].loop_end = my_sm_hdr->loop_end - sample_offset;
			if ((my_sm_hdr->type & 0x03) != 0) {
				loop = 1;
			}
//			/* remove */ loop = 1;
			break;
		case 1:
		case 2:
		case 3:
			/* the rest dont use hw-loops (at least not here) */
			AICA_VOX[ch].loop_start = 0;
			AICA_VOX[ch].loop_end = 0xffff;
			loop = 0;
			break;
	}
//	AICA_VOX[ch].adsr1 = 0x07df;
	AICA_VOX[ch].adsr1 = 0x07fa;
	AICA_VOX[ch].adsr2 = 0x0000;
	AICA_VOX[ch].pitch = convert_freq(freq);
	AICA_VOX[ch].lfo1 = 0x4210;
	AICA_VOX[ch].lfo2 = 0x0000;
	/* dont set any volume here; will set vol+pan after env proc. */
	AICA_VOX[ch].pan_volume = 0x0000;
//	AICA_VOX[ch].pan_volume = 0x0f00;
//	AICA_VOX[ch].volume2 = 0x0020;
	/* start playing the waveform */
	AICA_VOX[ch].cfg_addr_hi = KEYON | (loop<<9) | (format<<7)
		| ((addr>>16) & 0x1f);
}

/* DreamAgain fix: an instrument without a note. ProTracker goes on with the
   note and with the new instrument's loop: chip modules make their sounds
   with it. If both loops are short and as long as each other, the new one
   takes the place of the old one; else the new sample is started. Without a
   loop there is nothing to go on with: a loop that is playing stops, a sample
   that is not looped plays on to its end. */
void
hw_change_waveform(my_sm_hdr, ch, freq)
	XM_SM_HEADER *my_sm_hdr;
	uint32 ch;
	uint32 freq;
{

	XM_SM_HEADER *old = wave_hdr[ch];
	uint8 *src, *dst;
	uint32 i, len;

	if (old != 0 && my_sm_hdr == wave_cur[ch]) {
		return;
	}
	if ((my_sm_hdr->type & 0x03) == 0) {
		if (looped[ch]) {
			AICA_VOX[ch].cfg_addr_hi = KEYOFF;
			wave_hdr[ch] = wave_cur[ch] = 0;
			looped[ch] = 0;
		}
		return;
	}
	len = my_sm_hdr->loop_end - my_sm_hdr->loop_start;
	if (old == 0 || !is_short_loop(my_sm_hdr)
		|| old->loop_end - old->loop_start != len) {
		hw_play_waveform(my_sm_hdr, ch, 0, freq);
		return;
	}

	src = (uint8 *)(my_sm_hdr->data) + my_sm_hdr->loop_start;
	dst = wave_buf[ch] + old->loop_start;
	for (i = 0; i < len; i++) {
		dst[i] = src[i];
	}
	dst[len] = src[0];
	wave_cur[ch] = my_sm_hdr;

}

/* DreamAgain fix: inverts a byte of the loop of a sample (8 bits), also where it
   is being played from the buffer of a channel */
void
hw_invert_byte(my_sm_hdr, pos)
	XM_SM_HEADER *my_sm_hdr;
	uint32 pos;
{

	uint32 ch;
	uint8 *loop;

	if ((my_sm_hdr->type & 0x10) == 0x10) {
		return;
	}
	((uint8 *)(my_sm_hdr->data))[my_sm_hdr->loop_start + pos] ^= 0xff;

	for (ch = 0; ch < 32; ch++) {
		if (wave_cur[ch] == my_sm_hdr) {
			loop = wave_buf[ch] + wave_hdr[ch]->loop_start;
			loop[pos] ^= 0xff;
			if (pos == 0) {
				loop[my_sm_hdr->loop_end - my_sm_hdr->loop_start] ^= 0xff;
			}
		}
	}

}

/* convert frequency to AICA format [algorithm by Marcus Comstedt] */
static uint16
convert_freq(freq)
	uint32 freq;
{

	uint32 freq_lo, freq_base = 5644800;
	sint32 freq_hi = 7;

        while (freq < freq_base && freq_hi > -8) {
                freq_base >>= 1;
                freq_hi--;
        }
        freq_lo = (freq<<10) / freq_base;
        return ((freq_hi << 11) | (freq_lo & 1023));

}

/* DreamAgain fix: XM pan is 0 (left) .. 128 (centre) .. 255 (right), and in FT2
   the level of a side is the square root of its share: -3 dB on both sides in
   the centre, 0 dB when fully on a side. DIPAN only lowers one side, by 3 dB
   steps: 0x10 (left is louder) or 0 (right is louder), plus 0 = same level ..
   15 = nothing on the other side. The louder side is lowered with TL, by
   0.375 dB steps. dxm 0.9 had the sides the other way round (hard left and
   right came out centred) and did not lower the centre.
   Both tables: distance from the centre, 0..127, divided by 8. */
static const uint8 PanSteps[16] = {
	 0,  0,  0,  1,  1,  1,  1,  1,  2,  2,  2,  3,  3,  4,  4, 15
};
static const uint8 PanTL[16] = {
	 8,  7,  6,  6,  5,  5,  4,  4,  3,  3,  2,  2,  1,  1,  1,  0
};

static uint32
pan_distance(pan)
	uint32 pan;
{
	return (((pan < 128) ? 127 - pan : pan - 128)>>3);
}

/* convert paning and global volume to AICA format */
static uint16
convert_pan_vol(pan, vol)
	uint32 pan;
	uint32 vol;
{
	return ((((vol>>2) & 0x0f)<<8) | PanSteps[pan_distance(pan)]
		| ((pan < 128) ? 0x10 : 0));
}

/* DreamAgain fix: XM volumes are linear while the AICA's TL is an attenuation
   in 0.375 dB steps, 16 for a factor of two. dxm 0.9 used 63 - vol, which
   squeezed the whole range into 24 dB and made fades end abruptly. The volume
   is the product of the four XM volumes (1<<24 = full): rounded to 0..64, as it
   was, quiet notes were silent.
   Table: 16 * log2(1 + i / 16), for the middle of each step. */
static const uint8 Log2Tab[16] = {
	 0,  2,  3,  5,  6,  7,  8,  9, 10, 11, 12, 13, 13, 14, 15, 16
};

/* convert volume to AICA format */
static uint16
convert_volume2(vol, pan)
	uint32 vol;
	uint32 pan;
{
	sint32 tl;

	if (vol < 256) {
		return (0xff20);
	}
	/* the first bit gives the factors of two, the four after it the rest */
	tl = PanTL[pan_distance(pan)];
	while (vol < (1<<24)) {
		vol <<= 1;
		tl += 16;
	}
	tl -= Log2Tab[(vol>>20) & 0x0f];
	if (tl < 0) {
		tl = 0;
	}
	if (tl > 255) {
		tl = 255;
	}
	return ((tl<<8) | 0x20);
}

/* set final volume, panning and frequency */
void
hw_set_vol_pan_freq(ch, mvol, vol, pan, freq)
	uint8 ch;
	uint8 mvol;
	uint32 vol;	/* 1<<24 = full */
	uint8 pan;
	uint32 freq;
{
	AICA_VOX[ch].pan_volume = convert_pan_vol(pan, mvol);
	AICA_VOX[ch].volume2 = convert_volume2(vol, pan);

	/* clamp frequency here (not really necessary) */

	/* set sound frequency */
	AICA_VOX[ch].pitch = convert_freq(freq);
}

/* returns a (hehe) "random" number */
uint32
random()
{
	return (*(uint32 *)0x00810004);
}
