# dxm - XM player for the Dreamcast, fixed

dxm is an XM (FastTracker 2) module player by Lars Olsson that runs entirely on
the Dreamcast's sound CPU: once started, the music costs nothing to the SH-4.
His only release, 0.9 (2001), was a work in progress ("some (most?) modules just
play incorrectly"). This is version 1.0, an unofficial one by DreamAgain (2026):
the same player with its main bugs fixed, and an interface for KallistiOS. See
`ChangeLog` for a summary.

`orig/dxm-0.9.tar.gz` is the original release, untouched. Lars Olsson's site is
gone, but a copy is kept at https://lars-olsson.sizious.com/: 0.9 is the only
version there. It also has his notes on the AICA
([aica.txt](https://lars-olsson.sizious.com/aica.txt), "rough notes": the panning
sides given there are reversed, see `convert_pan_vol()` in `driver/aica.c`).

## Building

In a KallistiOS shell (DreamSDK), from this folder:

```sh
./build.sh            # libdxm.a: the player and its KallistiOS interface
./build.sh loader     # dxm_loader: converts .xm files, on the PC
./build.sh example    # example/example.elf: plays example/aws_adwh.xm
./build.sh example MODULE=path/to/file.xm     # after ./build.sh clean
```

## Using it

Convert the module on the PC:

```sh
./dxm_loader music.xm music.dxm
```

Put `music.dxm` in the program (see `example/module.s`) or load it from the
disc to a 4-byte aligned buffer, link with `libdxm.a`, and:

```c
#include "kos/dxm.h"

dxm_start(music, music_size);   /* loads and plays, < 0 on error */
...
dxm_stop();
```

`kos/dxm.h` also has the volume, mono / stereo, and the position in the song.
dxm uses the whole sound RAM (the module can take up to 1984 KB) and the sound
CPU: it can't be used together with KOS' own sound functions (`snd_*`).

Convert modules again with this version: files made by the 0.9 converter have
damaged samples.

## Fixes

All marked `DreamAgain fix` in the sources.

### Player, checked on a Dreamcast

These were made for earlier projects and heard on a real console.

1. **Link address** (`arm.x`): the driver was linked at 0x8000 but loaded at 0,
   so its tables and initialised variables were read from the wrong place.
2. **Timer interrupt** (`aica.c`): never enabled; it only worked if the boot
   ROM's sound driver had left it set up.
3. **Main loop** (`main.c`): could play several ticks in a row.
4. **Pattern break and position jump** (Bxx, Dxx): the next notes were read from
   the wrong place.
5. **Amiga frequency table**: about 11 semitones too high.
6. **Vibrato** (4xy): grew from tick to tick, and was added to the frequency
   instead of the period.
7. **Volume** (`aica.c`): XM volumes are linear, the AICA's are logarithmic.
8. **Panning, hard left and right** (`aica.c`): came out centred. Panning set in
   the volume column (Cx) was always 0.

### Player, checked in an ARM emulator only

9. **Panning, centre and in between**: without a panning envelope, a centred
   channel was sent to the left end. In 0.9 this and the previous bug hid each
   other: **fixing only one of them plays centred channels hard left**. The
   top of a panning envelope also wrapped around to the left.
10. **Volume, global volume and panning slides up** (Ax0, Hx0, Px0, and 5x0,
    6x0): 16 times too fast.
11. **Note cut and note delay** (ECx, EDx): cuts never happened and delayed
    notes were played at once.
12. **Pattern delay** (EEx): lasted 224 rows or more.
13. **Pattern loop** (E6x): never ended.
14. **Retrig** (E9x, Rxy): wrong sample in instruments with several; Rxy took
    the volume change from the wrong digit; division by zero with E90 or Rx0.
15. **Sample offset** (9xx): half of it with 16-bit samples, and it restarted
    the sample when there was no note.
16. **Auto-vibrato** (instruments): twice too deep, four times too fast, and
    added up during each row.
17. **Slide to a note** (3xx): 300 with a new note did not slide, instead of
    going on with the last speed.
18. **Volume and panning of an instrument**: not set when the note came with a
    slide to a note (3xx, 5xx).
19. **Vibrato position**: a new note did not restart it (it still goes on with
    E44 to E47).

Set finetune (E5x) also stores the right value now, but nothing uses it yet.

20. **Arpeggio** (0xy): was not implemented. It plays the note, x, then y, as
    ProTracker does (FastTracker 2 plays y first).
21. **ProTracker modules** (`XM_PROTRACKER` in `driver/dxm.h`): a converter from
    MOD to XM can set bit 15 of the XM's flags, which no ordinary XM uses. Then an
    instrument without a note changes the sound of the note that is playing
    (chip music is made that way), slides stop at ProTracker's lowest and
    highest notes, an arpeggio lasts until the second tick of the next row, and
    the pitch is that of a PAL Amiga. The invert loop effect (EFx) works too: it
    changes the sample in sound RAM for good. Two more bits give the differences
    of other Amiga replays: `XM_PRORUNNER` (ProRunner 2) and `XM_NOISETRACKER`.
    Nothing changes for other modules.
22. **Vibrato and tremolo parameters**: with only one of the two values (4x0, 40y),
    the other one goes on with its last value; both were replaced.
23. **Envelopes**: a note without an instrument started them again, and with them
    the fadeout and the key off. They go on, as in FastTracker 2; some channels
    were up to 5 times too loud.
24. **Instruments without samples**: a note on one of them, or on one that does
    not exist, read an address that means nothing and could stop the player. It
    silences the channel.
25. **Quiet notes**: the final volume was rounded to 0..64, so a quiet note with a
    low envelope was silent.
26. **Panning law**: a centred channel was 3 dB too loud compared with one fully
    on a side. Now FastTracker 2's (square root).
27. **Key off** without a volume envelope: the note went on, or only faded out.

### Converter (`loader/loader.c`), checked on the PC

28. **Samples**: every one was written 32 bytes too far and lost its end
    (clicks, noise on short loops).
29. **Ping-pong loops**: never looped, and their reversed half was wrong.
30. It builds on 64-bit PCs and on Windows, always writes the same file for the
    same module, and reports failures.

## Known limits

* Not implemented: tremor (Txy), glissando (E3x), set finetune
  (E5x), ADPCM samples.
* A sample can't be longer than 65535 frames, which is a limit of the AICA:
  longer ones are cut and don't loop. A ping-pong loop counts twice. Four
  instruments of the example module are concerned.
* A sample offset beyond the start of a loop, or beyond the end of the sample,
  is not handled.
* A key off effect (Kxx) acts at once, whatever its tick.
* Pattern loops (E6x) are counted for all channels together: loops nested on
  several channels are not played right.
* Vibrato goes back to the exact pitch on the first tick of each row.
* XM files only: MOD and S3M must be saved as XM first.
* `TODO.dxm` is the original list; several of its points are fixed.

## How it was checked

`tools/dxm_sim.py` runs the driver in an ARM emulator and mixes the voices into
a WAV. Small test modules, one per effect, were checked tick by tick before and
after the fixes. Fixes 17 to 21 were checked against the music routines of two
Amiga programs, run in a 68000 emulator with the same modules. Panning, volume
and key off were compared with libopenmpt. Every sample
of three modules was compared with a separate decoding of the XM.

## Layout

| Path | What |
|---|---|
| `driver/` | The player, for the ARM |
| `loader/` | The converter, for the PC |
| `kos/` | KallistiOS interface. It replaces `control.c` of the 0.9 release |
| `example/` | Example, with the module of the 0.9 release ("A day without her") |
| `tools/dxm_sim.py` | Plays a converted module on a PC |
| `orig/` | dxm 0.9 as released |
| `licenses/` | License of the additions only, see below |
| `ChangeLog` | History, with 0.9 |
| `AUTHORS`, `README.dxm`, `TODO.dxm` | Texts of the 0.9 release |

## License

* **dxm** was written by Lars Olsson in 2001. Neither the release nor his site
  states a license: all rights remain with him, including on the modified files
  in `driver/` and `loader/`. It is shared here to keep it alive, with full
  credit, as his site was. If you are Lars Olsson and want a license stated, or
  the project removed, please open an issue.
* The example module comes from the same release and remains the work of its
  author.
* The rest (`kos/`, `tools/`, `Makefile.dc`, `build.sh`, `example/main.c`,
  `example/module.s`, and the fixes themselves: DreamAgain, 2026) is released
  into the public domain under the [Unlicense](licenses/Unlicense.txt). That
  does not cover dxm itself.
