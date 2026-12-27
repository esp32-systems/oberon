#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      oberondisk.py
#       Purpose :   Copy files to and from an Oberon disk, on the PC
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 oberondisk.py <disk> list [part of a name]
#       python3 oberondisk.py <disk> get <name> ... [-to <directory>] [-text]
#       python3 oberondisk.py <disk> put <file> ... [-text]
#       python3 oberondisk.py <disk> delete <name> ...
#
#       <disk> is a .dsk or an .img. -text makes the ends of the lines the PC's, and leaves the fonts out, or for put makes them
#       Oberon's. The emulator must not have the disk in while it is changed, as Oberon keeps some of it in its memory.
#
#       A disk is sectors of 1K, and a sector's number is written as 29 times what it is, so that mistakes are noticed. The
#       directory is a tree of names, and starts at sector 1. Nothing says which sectors are free : Oberon looks at every
#       file when it starts. So to change one this writes the file, and then makes the directory again.
#
#       A disk that is changed is written to a new file, which then takes the place of the old one.
#
# *******************************************************************************************
# *******************************************************************************************

import datetime,os,struct,sys

SECTOR,HEADER = 1024,352
DIR_MARK,HEADER_MARK = 0x9B1EA38D,0x9BA71D86
CARD_START = 0x80002 * 512                                                      # Where an .img has what a .dsk starts with
MOST_SECTORS = 0x10000
ENTRIES = 24                                                                    # In a sector of the directory

class DiskError(Exception): pass

class Disk:
    def __init__(self,name):
        self.name = name
        with open(name,"rb") as f: self.data = bytearray(f.read())
        self.start = 0 if self._Mark(0) else CARD_START if self._Mark(CARD_START) else None
        if self.start is None: raise DiskError("{0} isn't an Oberon disk".format(name))
        self.files,self.pages = {},[]
        self._Walk(1)

    def _Mark(self,at): return self.data[at:at + 4] == struct.pack("<I",DIR_MARK)

    def Read(self,n):
        if not 0 < n < MOST_SECTORS: raise DiskError("There is no sector {0}".format(n))
        at = self.start + (n - 1) * SECTOR
        return bytes(self.data[at:at + SECTOR]).ljust(SECTOR,b"\0")

    def Write(self,n,data):
        at = self.start + (n - 1) * SECTOR
        if at + SECTOR > len(self.data): self.data.extend(bytes(at + SECTOR - len(self.data)))
        self.data[at:at + SECTOR] = data.ljust(SECTOR,b"\0")

    def _Number(self,address):
        if address % 29 != 0: raise DiskError("The disk is damaged : {0:X} isn't a sector".format(address))
        return address // 29

    def _Walk(self,n):
        if n in self.pages: raise DiskError("The disk's directory is damaged")
        self.pages.append(n)
        page = self.Read(n)
        mark,count,first = struct.unpack("<3I",page[:12])
        if mark != DIR_MARK or count > ENTRIES: raise DiskError("The disk's directory is damaged")
        if first: self._Walk(self._Number(first))
        for i in range(count):
            name,address,below = struct.unpack("<32s2I",page[64 + i * 40:104 + i * 40])
            self.files[name.split(b"\0")[0].decode("latin-1")] = self._Number(address)
            if below: self._Walk(self._Number(below))

    def Sectors(self,head):                                                     # A file's, in order, and those that list them
        header = self.Read(head)
        if struct.unpack("<I",header[:4])[0] != HEADER_MARK: raise DiskError("Sector {0} should be the start of a file".format(head))
        count = struct.unpack("<I",header[36:40])[0] + 1
        lists = [ self._Number(a) for a in struct.unpack("<12I",header[48:96]) if a ] if count > 64 else []
        found = list(struct.unpack("<64I",header[96:352]))
        for n in lists: found += struct.unpack("<256I",self.Read(n))
        return [ head ] + [ self._Number(a) for a in found[1:count] ],lists

    def Date(self,name): return struct.unpack("<I",self.Read(self.files[name])[44:48])[0]

    def Get(self,name):
        if name not in self.files: raise DiskError("There is no {0}".format(name))
        sectors,_ = self.Sectors(self.files[name])
        most,last = struct.unpack("<2I",self.Read(self.files[name])[36:44])
        return b"".join(self.Read(n) for n in sectors)[HEADER:most * SECTOR + last]

    def _Free(self):                                                            # Those that no file has. The directory's own are used again
        used = { 0,1 }
        for head in self.files.values():
            sectors,lists = self.Sectors(head)
            used.update(sectors);used.update(lists)
        return (n for n in range(64,MOST_SECTORS) if n not in used)             # (Oberon starts at 64, too : the first are for starting it)

    def Put(self,name,data):
        if not name or len(name) > 31 or not name.isascii() or not name[0].isalpha() or any(not c.isalnum() and c != "." for c in name):
            raise DiskError("{0} can't be a name : letters, digits and dots, 31 at most, and a letter first".format(name))
        total = len(data) + HEADER
        most = (total - 1) // SECTOR
        if most >= 64 + 12 * 256: raise DiskError("{0} is too long".format(name))
        free = self._Free()
        try:
            sectors = [ next(free) for _ in range(most + 1) ]
            lists = [ next(free) for _ in range((most - 64) // 256 + 1) ] if most >= 64 else []
        except StopIteration: raise DiskError("The disk is full")
        t = datetime.datetime.now()
        date = (t.year % 100) << 26 | t.month << 22 | t.day << 17 | t.hour << 12 | t.minute << 6 | t.second
        table = [ n * 29 for n in sectors ]
        header = struct.pack("<I32s3I",HEADER_MARK,name.encode(),most,total - most * SECTOR,date)
        header += struct.pack("<12I",*[ n * 29 for n in lists ] + [ 0 ] * (12 - len(lists))) + struct.pack("<64I",*(table + [ 0 ] * 64)[:64])
        whole = header + data
        for i,n in enumerate(sectors): self.Write(n,whole[i * SECTOR:(i + 1) * SECTOR])
        for i,n in enumerate(lists):
            part = table[64 + i * 256:64 + (i + 1) * 256]
            self.Write(n,struct.pack("<256I",*part + [ 0 ] * (256 - len(part))))
        self.files[name] = sectors[0]

    def Delete(self,name):
        if name not in self.files: raise DiskError("There is no {0}".format(name))
        del self.files[name]

    def _Page(self,n,entries,first):                                            # Each entry is a name, its file, and the page after it
        self.Write(n,struct.pack("<3I52x",DIR_MARK,len(entries),first * 29) +
                   b"".join(struct.pack("<32s2I",name.encode("latin-1"),head * 29,below * 29) for name,head,below in entries))

    def _Tree(self,entries,n,free,room,isTop):                                  # One that is under this many levels
        def Holds(levels): return (ENTRIES + 1) ** levels - 1
        levels = 1
        while Holds(levels) < len(entries): levels += 1
        levels = max(levels,room or 0)
        if levels == 1: self._Page(n,[ (name,head,0) for name,head in entries ],0);return
        parts = -(-(len(entries) + 1) // (Holds(levels - 1) + 1))               # As few as will do, but two, and all nearly the same size
        parts = max(parts,2 if isTop else ENTRIES // 2 + 1)
        here,at,pages = [],0,[]
        left = len(entries) - (parts - 1)
        for i in range(parts):
            size = left // parts + (1 if i < left % parts else 0)
            page = next(free);pages.append(page)
            self._Tree(entries[at:at + size],page,free,levels - 1,False)
            at += size
            if i < parts - 1: here.append(entries[at]);at += 1
        self._Page(n,[ (name,head,pages[i + 1]) for i,(name,head) in enumerate(here) ],pages[0])

    def Save(self):
        self._Tree(sorted(self.files.items(),key = lambda f: f[0].encode("latin-1")),1,self._Free(),None,True)
        new = self.name + ".new"
        with open(new,"wb") as f: f.write(self.data);f.flush();os.fsync(f.fileno())
        os.replace(new,self.name)

def ToPC(data):                                                                 # The writing in a text, or a plain file
    if data[:1] == b"\xF1":
        at = struct.unpack("<I",data[1:5])[0]
        data = data[at:]
    return data.replace(b"\r",b"\n")

def Main(words):
    asText = "-text" in words
    words = [ w for w in words if w != "-text" ]
    to = "."
    if "-to" in words: n = words.index("-to");to = words[n + 1];del words[n:n + 2]
    if len(words) < 2 or words[1] not in ("list","get","put","delete") or (words[1] != "list" and len(words) < 3):
        print(open(__file__).read().split("#\n")[2].replace("#      ",""));return 1
    disk,what,names = Disk(words[0]),words[1],words[2:]
    if what == "list":
        for name in sorted(disk.files):
            if names and names[0].lower() not in name.lower(): continue
            d = disk.Date(name)
            print("{0:<32}{1:>8}  {2:02}-{3:02}-{4:02} {5:02}:{6:02}".format(name,len(disk.Get(name)),d >> 26 & 63,d >> 22 & 15,d >> 17 & 31,d >> 12 & 31,d >> 6 & 63))
    elif what == "get":
        for name in names:
            data = disk.Get(name)
            with open(os.path.join(to,name),"wb") as f: f.write(ToPC(data) if asText else data)
    else:
        for name in names:
            if what == "delete": disk.Delete(name);continue
            with open(name,"rb") as f: data = f.read()
            disk.Put(os.path.basename(name),data.replace(b"\r\n",b"\r").replace(b"\n",b"\r") if asText else data)
        disk.Save()
    return 0

if __name__ == "__main__":
    try: sys.exit(Main(sys.argv[1:]))
    except (DiskError,OSError) as e: sys.exit(str(e))
