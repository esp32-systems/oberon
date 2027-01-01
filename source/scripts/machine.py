#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to Oberon in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "Oberon"
GREETING = "OBERONCONTROL"
ROMS = "oberon"
HAS = "start turbo profile regs type mouse menu"
FRAME_RATE = 60
CPU = "The RISC5"
REGISTERS = [ "R{0}".format(n) for n in range(16) ] + [ "PC","H","FL" ]
REGISTER_ROW = [4,4,4,4,3]
FLAGS = ("FL","NZCV")
ADDRESS_DIGITS = 6
LOAD_AT = None
TYPING = None                                                                   # It says how many are left
START_DIRECTORY = "/software/oberon"
DRIVES = { "0":"0" }

SETTINGS = { "memory":"1, 2, 4 or 8 megabytes, when it restarts","screen":"0 is 1280 x 720, 1 is 1024 x 768, when it restarts",
             "shown":"how 1024 x 768 is : 0 dot for dot, 1 all of it, 2 on a display of 1152 x 864, when it restarts","colours":"0 to 3","switches":"the board's eight : 1 starts from the "
             "serial port, 128 is black on white","leds":"(only to look at)" }
BUTTONS = { "left":1,"right":2,"middle":4 }

def Buttons(words):                                                             # left+middle, or a number
    if not words: return []
    if words[0].isdigit(): return [ words[0] ]
    if any(b not in BUTTONS for b in words[0].split("+")): raise ControlError("The buttons are " + " ".join(BUTTONS))
    return [ "{0:X}".format(sum(BUTTONS[b] for b in words[0].split("+"))) ]

@Command("point [x y] [buttons]","where the pointer is, or put it at a place in the machine's picture, from the top left, and hold buttons : left, middle, right, or left+middle ; 0 is none","input",(0,3))
def PointCommand(link,storage,words,args):
    if words:
        Need(words,2,3,"point <x> <y> [buttons]")
        link.Command("POINT",*[ "{0:X}".format(int(w)) for w in words[:2] ],*Buttons(words[2:]))
    print("{0},{1} of {2} x {3}".format(*[ int(n,16) for n in link.Command("WHERE").split() ]))

@Command("click <x> <y> [button] [button]","press a button there, then the other as well if there are two, and let go","input",(2,4))
def ClickCommand(link,storage,words,args):
    x,y = [ "{0:X}".format(int(w)) for w in words[:2] ]
    link.Command("POINT",x,y,"0")
    time.sleep(0.1)
    names = words[2:] or [ "left" ]
    for n in range(len(names)):
        link.Command("POINT",x,y,*Buttons([ "+".join(names[:n + 1]) ]))
        time.sleep(0.1)
    link.Command("POINT",x,y,"0")
    time.sleep(0.1)

@Command("clipboard [text]","the text that Clipboard.Paste gets and Clipboard.CopySelection sets, or change it. @name is a file","input",(0,MANY))
def ClipboardCommand(link,storage,words,args):
    text = " ".join(words)
    if text.startswith("@"):
        with open(text[1:],"r",encoding = "latin-1") as f: text = f.read()
    if len(text) > CHUNK: raise ControlError("It can be {0} characters".format(CHUNK))
    print(Text(link.Command("CLIP",*([ Name(text) ] if words else []))))

@Command("button","its reset button : what is in the memory stays")
def ButtonCommand(link,storage,words,args):
    link.Command("BUTTON")

@Command("busy","if something is still to be written on the disk","media")
def BusyCommand(link,storage,words,args):
    n = int(link.Command("BUSY"),16)
    print(("Yes" if n & 1 else "No") + (", and something couldn't be written" if n & 2 else ""))

@Command("translated","how much of the program was made the board's own instructions","memory")
def TranslatedCommand(link,storage,words,args):
    blocks,forgotten,used,most = [ int(n,16) for n in link.Command("TRANSLATED").split() ]
    print("{0} blocks, all forgotten {1} times, {2} of {3} bytes used".format(blocks,forgotten,used,most))

@Command("set <what> [n]","a setting, or change it. " + " ; ".join("{0} : {1}".format(n,w) for n,w in SETTINGS.items()),words = (1,2))
def SetCommand(link,storage,words,args):
    if words[0].lower() not in SETTINGS: raise ControlError("set <" + " ".join(SETTINGS) + "> [n]")
    print(int(link.Command("SET",words[0].upper(),*[ "{0:X}".format(int(w)) for w in words[1:] ]),16))
