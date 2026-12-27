# What was tried

On the PC, 27th December 2026, unless it says otherwise.

## The tests

`python3 source/tests/oberon/run.py` : none is wrong. `development/tests.md` says what they check.

The processor was compared with Wirth's Verilog, by a model of it in Python that has the same wires. About 50,000 instructions were the same in every bit, floating point too. The board's translated code was compared with the interpreter on 100,000 programs of rubbish. One was different, for the reason in `limits.md`.

## Oberon

By `control.py`, with pictures looked at :

- It starts with 1, 2, 4 and 8MB, at 1280 x 720, and at 1024 x 768 shown both ways.
- A module was typed, stored, compiled and run. After a restart it was all still there.
- A sieve, floating point, and `Hilbert.Draw`.
- The disk was used by Oberon after `oberondisk.py` had put 700 files on it, and by `oberondisk.py` after Oberon had.
- PCLink1 sent and received files.
- Draw, Stars and Sierpinski. The clicks with two buttons that copy, and delete, and Alt as the middle button.
- A program that never ends was stopped with Pause. What was in the memory was still there.
- The clipboard, both ways. Turbo. A new disk from the menu. A disk that can't be written : Oberon reports a trap when it stores.
- Wirth's own card, `RISC.img`, starts, at 1024 x 768.
- Oberon started over the serial port.
- The menu, the list of disks, and the debugger : stepping, stepping over, and a breakpoint.
- The Windows version was only run under Wine : it starts, and its picture is the same as Linux's.

## On the board

An ESP32-P4-PC, revision 1.3, by `control.py`. There were two visits, of a minute and a half each.

| | Frames a second | RISC5 | Core 0 | Core 1 |
| --- | --- | --- | --- | --- |
| Waiting, 1280 x 720 | 60.0 | 23.28MHz | 55% busy | 24% |
| While the sieve ran | 60.0 | 23.28MHz | 51% | 24% |
| Stars, moving | 60.0 | 23.28MHz | 55% | 24% |
| 1024 x 768, all of it, 8MB | 60.0 | 23.28MHz | 56% | 22% |
| Turbo, mostly waiting | 60.0, half of them drawn | 38.6MHz | 95% | 12% |

23.3MHz is 25MHz less what the picture takes. The sieve says 2879ms, as on the PC. In turbo it is 626ms, which is 4.6 times as fast.

A module was pasted, stored, compiled and run, and ran again after a restart. The disk was then copied to the PC, and read there. The picture after compiling, and the one at 1024 x 768, were the same as the PC version's in every dot. The menu, debugger, Pause's button, `Hilbert.Draw` and `Sierpinski.Draw` were looked at too.

**Not tried on the board** : a real mouse and keyboard in somebody's hands, the picture on a display (it was read from the memory), and the serial port, as nothing was wired to it.
