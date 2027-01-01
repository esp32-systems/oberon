# Files

## Disks

Oberon's disk is a file on the SD card, or on the PC in the storage directory. It has all of Oberon's own files in it. There are two sorts :

| | |
| --- | --- |
| `.dsk` | The files of one Oberon disk. It gets longer as it is used, up to 64MB. This is what the emulator makes |
| `.img` | A whole card, as is made for the real computer. `RISCimg.zip` at projectoberon.net has one. It has to be complete, 256MB or more |

The first time that it starts, the emulator makes `/software/oberon/oberon.dsk`. "Disk" in the menu puts another one in, and "New disk" makes one more. If you damage a disk, delete the file and it is made again, as it was.

**Oberon only keeps what you store** : `Edit.Store`, in a text's title. That is written to the real card within a second, and the board's LED flashes while it is. Then it can be turned off.

Nothing tells Oberon that a disk has changed, so choosing one restarts it.

## Copying files in and out

### With the disk on a PC

`oberondisk.py`, in `source/scripts`, needs Python. The emulator mustn't have the disk in at the time.

```
python3 oberondisk.py oberon.dsk list
python3 oberondisk.py oberon.dsk get Hilbert.Mod -text
python3 oberondisk.py oberon.dsk put -text My.Mod Other.Mod
python3 oberondisk.py oberon.dsk delete My.Mod
```

`-text` is for writing. The ends of Oberon's lines aren't the PC's, and its texts can have fonts in them, which this leaves out. Without it, a file is copied exactly.

A name is letters, digits and dots, starts with a letter, and has 31 characters at most. Capitals matter.

### While it runs

Do `PCLink1.Run` in System.Tool. Then, on the PC version, if it was started with `-uart` :

```
python3 pclink.py send My.Mod
python3 pclink.py receive Hilbert.Mod
```

For the board, wire a 3.3V serial adapter to its UEXT, and give the adapter's port : `-p /dev/ttyUSB0`, or `-p COM4`. It is 19200 bits a second, so 100K takes about a minute.

### By the clipboard

`Clipboard.Paste` and `Clipboard.CopySelection` are commands. (Type them somewhere, and use the middle button.) On the PC version they are the PC's own clipboard. On the board, `control.py clipboard` reads and changes it.
