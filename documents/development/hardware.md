# The hardware

From Wirth's documents and his Verilog : `sources.md`.

- A RISC5 at 25MHz. 16 registers of 32 bits, H, and the flags N, Z, C and V. Every instruction is one word.
- 1MB of memory. Addresses are 24 bits, and only 20 are used, so it is there again every megabyte.
- One clock for an instruction, 2 for memory, 34 to multiply or divide. Floating point is 4 to add, 26 to multiply and 27 to divide.
- The picture takes a clock from it for each 32 dots.

| | |
| --- | --- |
| `000000` | Memory. Oberon has its modules here, then the stack below `080000`, and its heap above |
| `0E7F00` | The picture, 1024 x 768, one bit a dot. The bottom line is first, and bit 0 is on the left |
| `FFE000` | The ROM, 2K, where it starts. Only for instructions |
| `FFFFC0` | The ports |

`oberon_ports.c` lists the ports. The first is a count of milliseconds, which is the only clock.

## Starting

The ROM looks at the link register. If it is 0, which it is when it is turned on, it loads Oberon's inner core from the disk, or with switch 0 from the serial port. If it isn't, somebody pressed the reset button, and it starts what is in the memory.

It leaves where the memory ends at address 12, and where the heap starts at 24. For more than 1MB those numbers in the ROM are changed, as Peter De Wachter's emulator does.

## The disk

An SD card, on the SPI. Oberon's part starts at block `80002`. A sector is two blocks, 1K, and sector n is written as 29 times n. Sector 1 is the start of the directory, which is a B-tree of names. A file's first sector has its name, its length, and where the others are. There is no list of free sectors : Oberon looks at every file when it starts. `oberondisk.py` does the same.

## What isn't Wirth's

- The clipboard's two ports, `FFFFE8` and `FFFFEC`.
- Four words at `0E7F00`, when it is turned on, say how big the screen is, and where : `53697A67`, the width, the height and the address. `Display` looks for the first.

Both are Peter De Wachter's.
