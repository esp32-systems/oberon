# The ROM and the disk

**Nothing has to be found.** Both are part of the emulator.

| In `source/components/systems/roms/oberon` | Bytes | What | SHA-256 |
| --- | --- | --- | --- |
| `prom.mem` | 4608 | The ROM : 512 words, as text. It only loads Oberon from the disk, or the serial port | `034799b49d852e8d8799c9da8b48397190d8bbd0fc82bd3462365ba9962e7792` |
| `Oberon-2020-08-18.dsk` | 990208 | A disk with Project Oberon, and its source | `441a2bd292997b224fb5410a195d12b21022d571d2921d7395a7bca037aa076a` |

The ROM is from `RISC5Verilog.zip` at http://www.projectoberon.net/zip/. The disk is from `DiskImage` at https://github.com/pdewacht/oberon-risc-emu.

## May they be published?

**Yes.** Wirth's, Gutknecht's and Reed's licence says "Permission to use, copy, modify, and/or distribute this software and its accompanying documentation for any purpose with or without fee is hereby granted", if the notice goes with it. It is at https://people.inf.ethz.ch/wirth/ProjectOberon/license.txt. Peter De Wachter, who made the disk and changed three of its files, gives the same permission. Both are in `NOTICE`, which goes with every copy.

## What Peter De Wachter changed

`Display` and `Input` find out how big the screen is, so that it can be other than 1024 x 768. `Clipboard` is new. Wirth's own are there too, as `Display.Orig.Mod` and `Input.Orig.Mod`.

## Using others

- **Another disk** : put it on the SD card, and choose it in the menu. Wirth's own, `RISC.img`, is in http://www.projectoberon.net/zip/RISCimg.zip. It draws at 1024 x 768, and the emulator then shows that.
- **Another ROM** : `/systems/roms/oberon/prom.mem` on the SD card is used, if it is there. It has 512 words, each 8 hex digits, as this one does.
