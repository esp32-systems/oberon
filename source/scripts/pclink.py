#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      pclink.py
#       Purpose :   Copy files to and from Oberon while it runs, over its serial port
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 pclink.py [-p <port>] send <file> ...
#       python3 pclink.py [-p <port>] receive <name> ...
#
#       In Oberon, click PCLink1.Run first. <port> is a serial port of the PC's that is wired to the board's UEXT, such as
#       /dev/ttyUSB0 or COM4, or tcp:localhost:6511, which is the usual one, for the PC version with -uart. A serial port needs
#       pyserial, and is 19200 bits a second.
#
#       The other end sends or takes 255 bytes at a time, with how many there are first. Fewer than 255 is the end.
#
# *******************************************************************************************
# *******************************************************************************************

import os,socket,sys

BLOCK,SEND,RECEIVE,YES = 255,0x22,0x21,0x10                                     # Which way is as Oberon sees it

class Port:
    def __init__(self,name):
        self.serial = self.socket = None
        if name.startswith("tcp:"):
            host,number = name[4:].rsplit(":",1)
            self.socket = socket.create_connection((host,int(number)),timeout = 10)
        else:
            import serial
            self.serial = serial.Serial(name,19200,timeout = 10)
    def Send(self,data):
        if self.socket: self.socket.sendall(data)
        else: self.serial.write(data)
    def Read(self,count):
        data = b""
        while len(data) < count:
            try: more = self.socket.recv(count - len(data)) if self.socket else self.serial.read(count - len(data))
            except socket.timeout: more = b""
            if not more: sys.exit("Oberon doesn't answer : is PCLink1 running ?")
            data += more
        return data
    def Ask(self,code,name):
        self.Send(bytes([ code ]) + name.encode("ascii") + b"\0")
        return self.Read(1)[0] == YES

def Main(words):
    port = "tcp:localhost:6511"
    if words[:1] == [ "-p" ]: port,words = words[1],words[2:]
    if len(words) < 2 or words[0] not in ("send","receive"):
        print("\n".join(l[8:] for l in open(__file__).read().split("\n")[11:21]));return 1
    link = Port(port)
    for file in words[1:]:
        name = os.path.basename(file)
        if len(name) > 31: sys.exit("{0} is too long a name : 31 at most".format(name))
        if words[0] == "receive":
            if not link.Ask(SEND,name): print("There is no " + name);continue
            data,count = b"",BLOCK
            while count == BLOCK:
                count = link.Read(1)[0]
                data += link.Read(count)
                link.Send(bytes([ YES ]))
            with open(name,"wb") as f: f.write(data)
        else:
            with open(file,"rb") as f: data = f.read()
            if not link.Ask(RECEIVE,name): print("Oberon won't take " + name);continue
            for at in range(0,len(data) + 1,BLOCK):
                part = data[at:at + BLOCK]
                link.Send(bytes([ len(part) ]) + part)
                link.Read(1)
            link.Read(1)                                                        # (It says that it has the file, too.)
        print("{0} : {1} bytes".format(name,len(data)))
    return 0

if __name__ == "__main__": sys.exit(Main(sys.argv[1:]))
