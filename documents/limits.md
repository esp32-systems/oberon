# What it doesn't do

## What it hasn't got

- **The network.** The real one could have a small radio (nRF24L01) on its second SPI. `Net.Mod` and `SCC.Mod` find nothing there.
- **Anything on its eight spare pins.** They can be written, and read back.
- **A clock that knows the date.** The real one hadn't either. `System.SetClock` sets it until it is turned off.
- **PC Native Oberon, and the other Oberons.** This is the computer of the 2013 edition of the book.

## What differs

- **A disk that can't be written** makes Oberon report a trap in Kernel, when it stores.
- **The disk answers at once**, so starting and storing are quicker than they were.
- **The processor waits 1 clock in 15 for the picture**, on average, which is right over a line, but not exactly when. Its other times are those of Wirth's design. They weren't measured on a real one.
- **An interrupt is seen up to a millisecond late.** Oberon doesn't use them.
- **On the board, a program that changes an instruction just before it does it**, so that it looks at a flag which it didn't before, can see an old flag. Nothing that the compiler makes does that.
- **Turbo on the board draws every other frame**, and is 1.7 to 4.6 times as fast, depending on what is done. Reading the ports is what is slow, and Oberon does that all the time when it waits.
- **The pointer stops at the edges.** A real one's counts went round.

## Sizes of screen and memory

- **1280 x 720 and more than 1MB need a `Display` that knows about them**, as the one on the disk that comes with this does. With Wirth's own disk and 1MB, the emulator notices, and shows 1024 x 768. With Wirth's own and more memory, nothing is seen : choose 1MB.
- **With 1024 x 768 and more than 1MB**, the picture isn't at its usual address. The disk's own programs don't mind.
- **"All of it" isn't sharp.** 16 dots are shown as 15. "On 1152 x 864" is, if the monitor can show that.

## Oberon's own ways

These aren't faults of the emulator :

- Text typed at the bottom of a viewer can go before the last line, once the caret is past what can be seen. Scroll it up first.
- System.Log doesn't scroll by itself. `System.Clear`, in its title, empties it.
- `-7 DIV 2` is -3, as the minus is done last. `(-7) DIV 2` is -4.
