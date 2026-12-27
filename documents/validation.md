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
