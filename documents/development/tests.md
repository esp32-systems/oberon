# The tests

`python3 source/tests/oberon/run.py` needs a C compiler and `build/oberon`, and takes about half a minute. `run.py cpu` is only the first part, which doesn't need `build/oberon`. GitHub runs all of it, as nothing has to be found.

**The processor** :

- Each instruction, in all its forms, with awkward numbers and random ones, against `rtl.py`, which is Wirth's Verilog a wire at a time. The interpreter and the translated code both.
- `b` and `bl`, on every condition and with all the flags.
- 20,000 programs of rubbish, which have to do the same in both, in the same clocks. They change themselves, and use ports and addresses that aren't there.

**The machine**, by using Oberon :

- It starts, makes its disk, and draws the same picture translated. 2, 4 and 8MB, and 1024 x 768 both ways.
- Typing, pasting, storing, compiling, running and deleting. What was made is read from the disk.
- PCLink1, both ways, over the serial port.
- The reset button, and a restart.
- A whole card, `.img`.
- 700 files put on a disk by `oberondisk.py`, and 100 of them deleted by Oberon.
