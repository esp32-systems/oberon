# Using it

It is the computer of Project Oberon (2013) : a RISC5 processor at 25MHz, 1MB of memory, a keyboard, a mouse with three buttons, a disk and a serial port. `install.md` is for putting a ready made version on.

## The mouse

**Oberon uses all three buttons, and nearly everything is done with them.** Commands are words in any text, such as `System.Directory`. There are no icons, and no prompt to type at.

| Button | | |
| --- | --- | --- |
| Left | Point | Puts the caret there, for typing |
| Middle | Do | Runs the command that is under the pointer |
| Right | Select | Hold it, and drag to select some of the text |

Few mice have a good middle button, so there are other ways to do it, each as good :

- **Turn the wheel** a notch, either way : that is one click of the middle button, where the pointer is. However far you turn it at once, it is one click. Let it rest for a third of a second before the next.
- **Hold Shift, and click the left button.**
- **Alt**, by itself, is the button for as long as you hold it down.
- Push the wheel, if yours does that well.

Pressing a second button while the first is held does more. Oberon calls these interclicks :

| Hold | and press | |
| --- | --- | --- |
| Right, selecting | Middle | Copies what is selected to the caret |
| Right, selecting | Left | Deletes what is selected |
| Left | Middle | Copies the last selection to there |
| Left | Right | Gives the last selection the font of the text there |
| Middle, on a command | Left | Loads the module again first, if it was changed |

The strip at the left of a text scrolls it : the left button brings that line to the top, the right button goes back, and the middle button goes to that part of the text. The middle button and then the left goes to the end, and with the right to the start.

## To begin with

- **Do `Hilbert.Draw`** in System.Tool : put the pointer on it, and click the middle button. A picture is drawn on the left. `System.Close`, in the black title, closes it.
- **Look at a file** : select the start of its name with the right button, and do `Edit.Open ^`. The `^` means "what is selected". Or click at the end of a text, type `Edit.Open Hilbert.Mod`, and do that.
- **See what files there are** : select the `*` of `*.Mod`, and do `System.Directory ^`.
- **Change one, and keep it** : `Edit.Store`, in its title.
- **Compile it** : select the start of its text, the word `MODULE`, with the right button, and do `ORP.Compile @`. The `@` means "from the selection". The star isn't used. Or do `ORP.Compile Hilbert.Mod~`, with the name, which compiles the file on the disk. The log says what was compiled, and how big it is : if it only says `OR Compiler`, nothing was selected. `/s` after either is needed if what it exports has changed.
- `~` ends a list of names.

[Using Oberon](https://people.inf.ethz.ch/wirth/ProjectOberon/UsingOberon.pdf), by Wirth, is a few pages, and has all of this and more. So do the books, at https://people.inf.ethz.ch/wirth/ProjectOberon/index.html.

## The keys

They are those of an American keyboard, whatever is printed on yours, as Oberon has the table itself. The key beside the left Shift of a British one is `\`.

| | |
| --- | --- |
| F1 | Puts the star, which commands with `@` or `*` use, at the pointer |
| Escape | Takes away the caret, the star and the selection |
| Ctrl-C, Ctrl-X, Ctrl-V | Copy, cut and paste, inside Oberon |

The emulator has some for itself :

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-Escape | Turn it off and on. What wasn't stored is lost |
| Pause | Its reset button : Oberon starts again, but what is in the memory stays. For a program that won't stop |
| Ctrl-F12 | Turbo |

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## The menu

Arrow keys move and change, and Return chooses. What you choose is kept in `oberon.cfg`, which is in `/software/oberon` on the board. In a list, a letter goes to the next name that starts with it.

- **Restart** and **Reset button** are Ctrl-Escape and Pause.
- **Disk** : put another one in, and restart. **New disk** makes a new copy of the one that came with it, called `disk1.dsk` and so on. See `files.md`.
- **Start from** : "Serial port" starts it from another computer, and not from the disk, as switch 0 of the real board did.
- **Screen** : 1280 x 720 fills the display, dot for dot. 1024 x 768 is the real one's. It needs a restart.
- **1024 x 768 is shown** : how it is fitted on the display, which usually has only 720 lines.
    - "Dot for dot" is sharp, and the picture moves up or down by 48 lines when the pointer goes to the bottom or top.
    - "All of it" is a little smaller, and softer.
    - "On 1152 x 864" is all of it, and sharp, with a black border. The display itself changes to 1152 x 864 at 60Hz, so your monitor has to be able to show that. It needs a restart, and on the board the whole program starts again. If the monitor stays blank, take the card out, and delete `/software/oberon/oberon.cfg` on another computer.
- **Colours** and **Background** are how the dots look. Oberon has only two colours.
- **Memory** : 1MB is the real one's. It needs a restart.
- **CPU** : "Turbo" gives it all the time that there is. Compiling is quicker.
- **Speed** : "Flat out" makes the clock go quicker as well.

## On a PC

```
make -C source/oberon emulator
build/oberon
```

It needs a C compiler, CMake and SDL3. The pointer is the PC's own. What is copied with `Clipboard.CopySelection` can be pasted in another program, and `Clipboard.Paste` gets what was copied in one. `build/oberon --help` lists the options :

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-disk <path>` | The disk, on the storage |
| `-memory <n>` | 1, 2, 4 or 8 megabytes |
| `-screen <s>` `-shown <s>` | `full` or `real`, and `exact`, `whole` or `tall` (on a display of 1152 x 864) |
| `-serial` | Start from the serial port |
| `-turbo` | The CPU as fast as there is time for |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type this, 2 seconds after it starts. `\n` is Return |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run for so long, then save the picture, or the memory |
| `-translated` | Run what the board would. It is slow, and only for testing |
| `-storage <dir>` `-headless` | Where the "SD card" is, and no window |
| `-control [port]` `-uart` | `control.py`, and the serial port, as TCP ports |

## The serial port

On the board it is the UEXT connector, at 3.3V : pin 3 sends, pin 4 receives, and pin 2 is ground. On the PC it is TCP port 6511, with `-uart`. `files.md` uses it to copy files.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot                          save the display, as shot.png
control.py click 850 481 middle          do Hilbert.Draw
control.py type 'Edit.Open My.Mod~\n'    type this, where the caret is
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
