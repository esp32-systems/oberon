# Sources

| Source | |
| --- | --- |
| Wirth, *The RISC Architecture*, and the update of 2018 | The instructions |
| Wirth and Gutknecht, *Project Oberon*, 2013 edition, the volumes on the computer and the system | The ports, the picture, the disk |
| `RISC5Verilog.zip`, projectoberon.net | What each instruction does, bit by bit, and its clocks |
| The sources on the disk : `Kernel`, `FileDir`, `Files`, `Input`, `Display`, `BootLoad`, `PCLink1` | The disk, the keyboard's codes, the serial port |
| Peter De Wachter's oberon-risc-emu, its licence, its `Display.Mod`, and what its ports are | The clipboard, and other sizes of screen and memory. None of its code is used |
| The RISC-V specification, and ESP-IDF's sources | The translator |

`hardware.md` has what they said.

## Code from the owner's other projects

The framework is `ti99-4a`'s, and the shared parts are `components`'. `risc5` and `oberon` are new.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| `systems/roms/oberon` | Project Oberon's ROM and disk : `../roms.md` |
| TinyUSB, ESP-IDF | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
