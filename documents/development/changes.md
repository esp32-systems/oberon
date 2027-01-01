# Changes

## 1st January 2027 : version 1.4

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.3

- **On the SD card, everything but the ROMs is in `/software/oberon`**, which was `/oberon`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/oberon`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.2

- **On the SD card, the ROMs go in `/systems/roms/oberon`**, which were in `/roms`. **Everything else is in `/oberon`**. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/oberon`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **The debugger shows memory as separate bytes**, not run together.
- Turning the mouse's wheel is a click of its middle button, and so is Shift and the left button, as well as Alt (the owner, 27th December 2026).
- **1024 x 768 can be seen whole and sharp**, on a display of 1152 x 864 : "On 1152 x 864" in the menu, or `-shown tall`. The owner's monitor shows that size.
- `control.py shot` works with a display of any size.
- `usage.md` says how to compile a text : what `@` means is the selection, not the star.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.

## 27th December 2026 : version 1.0

- **The first version.** The computer of Project Oberon (2013), with its ROM and a disk, a screen of 1280 x 720 or 1024 x 768, up to 8MB, the serial port, a menu and a debugger.
