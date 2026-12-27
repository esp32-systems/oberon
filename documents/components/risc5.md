# The processor

`source/components/risc5`. `risc5_module.h` has its state, and how long each instruction takes.

| | |
| --- | --- |
| `risc5_execute.h` | The interpreter. A file includes it, after macros that say how to read and write |
| `risc5_float.c` | Division, and floating point, which isn't quite IEEE's |
| `risc5_translate.c` | The translator. Its start says how it works |
| `risc5_disassemble.c` | For the debugger |
| `debugger/` | Its screen and keys |

**The PC uses the interpreter, and the board the translator.** It turns the RISC5's instructions into the board's own, a block at a time, as they are first run. Most become one or two.

## Testing the translator

`-translated` makes the PC version use it. What it makes is then run by `source/runtime/source/rv32.c`, a small emulator of the board's processor, which stops if anything is done that the board wouldn't allow.

## On the board

- ESP-IDF doesn't let memory that a program allocated be run. `CONFIG_ESP_SYSTEM_PMP_IDRAM_SPLIT=n`, in `sdkconfig.defaults`, lets it.
- The code is written through the data's cache, so that is written out, and the code's cache forgets it, each time that a block is made : `_Written()`.
- There is room for 192K of it, on the chip. When that is full, or something is written where code was, it is all forgotten and made again. `control.py translated` shows how much there is, and how often that was.

## The debugger

Scroll Lock stops the CPU and shows it.

| | |
| --- | --- |
| F7, F8 | Step one, and step over a `bl` |
| F9 | A breakpoint at the top line, or none |
| F5, Escape, Scroll Lock | Run |
| F2 | Back to the PC |
| F1 | Turn the machine off and on |
| 0-9 A-F | The code's address. With Shift, the memory's |
| Tab | Held, shows Oberon |

`MT`, `SB`, `SP` and `LNK` are R12 to R15, by the names that Oberon's compiler gives them. While there is a breakpoint the CPU is interpreted, which is slower.
