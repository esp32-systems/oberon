# The computer

`source/components/oberon`. `oberon_module.h` has all of its functions, and `../development/hardware.md` what the machine is.

| | |
| --- | --- |
| `oberon_machine.c` | Turning it on, and a frame of its time |
| `oberon_run.c` | Keeping to real time, or going faster |
| `oberon_memory.c` | The memory, and the ROM, which is changed if there is more than 1MB |
| `oberon_ports.c` | The last 64 bytes |
| `oberon_card.c` | The SD card on its SPI, and the file that it is |
| `oberon_rom.c` | The ROM and the disk that are in the program |
| `oberon_input.c` | The keyboard's codes, the mouse, and typing by itself |
| `oberon_serial.c` | RS-232 |
| `oberon_clipboard.c` | Text to and from outside |
| `oberon_video.c` | The picture |

**The other core**, on the board, draws, and writes the disk. `_Work()` in `oberon_video.c` is all that it does. The CPU waits for it only if 512 blocks are waiting to be written, or it reads some of the disk that isn't kept while any are.

**The picture** is compared with what was last drawn, a word at a time, and only what changed is drawn, in pieces of 128 dots.

**The disk** is written in the order that Oberon writes it, and the card's own directory is brought up to date a third of a second after the last. Oberon writes a file's contents before its name, so if the power goes, a file is the old one or the new one.
