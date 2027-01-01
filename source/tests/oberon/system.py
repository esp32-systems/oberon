# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      system.py
#       Purpose :   Check the machine by using Oberon, for run.py
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       The disk is the one that comes with the emulator, so that where its commands are on the screen is known.
#
# *******************************************************************************************
# *******************************************************************************************

import os,socket,subprocess,sys,time

PORT,UART = 6573,6511
WHITE,BLACK = b"\xff\xff\xff",b"\0\0\0"

MODULE = """MODULE Check;
  IMPORT SYSTEM, Texts, Kernel;
  VAR W: Texts.Writer; T: Texts.Text;

  PROCEDURE Go*;
    VAR i, j, sum, t: INTEGER; x, s: REAL; a: ARRAY 100 OF INTEGER;
  BEGIN
    sum := 0;
    FOR i := 0 TO 99 DO a[i] := i * i END ;
    FOR i := 0 TO 99 DO IF ODD(i) THEN sum := sum + a[i] ELSE sum := sum - a[99 - i] END END ;
    Texts.WriteInt(W, sum, 1); Texts.WriteLn(W);
    i := -17; j := 5;
    Texts.WriteInt(W, i DIV j, 1); Texts.Write(W, " "); Texts.WriteInt(W, i MOD j, 1); Texts.WriteLn(W);
    s := 0.0; x := 1.0;
    FOR i := 1 TO 20 DO x := x / FLT(i); s := s + x END ;
    Texts.WriteInt(W, FLOOR(s * 1000.0), 1); Texts.WriteLn(W);
    t := Kernel.Time(); REPEAT UNTIL Kernel.Time() - t >= 50;
    Texts.WriteInt(W, Kernel.MemLim, 1); Texts.WriteLn(W);
    NEW(T); Texts.Open(T, ""); Texts.Append(T, W.buf); Texts.Close(T, "Check.Out")
  END Go;

BEGIN Texts.OpenWriter(W)
END Check.
"""

class Machine:
    """One that is running, and its control link."""
    def __init__(self,program,storage,*options):
        self.process = subprocess.Popen([ program,"-storage",storage,"-headless","-control",str(PORT),*options ],stdout = subprocess.DEVNULL,
                                        stdin = subprocess.DEVNULL)
        end = time.time() + 10
        while True:
            try: self.link = socket.create_connection(("localhost",PORT),timeout = 20);break
            except OSError:
                if time.time() > end: raise
                time.sleep(0.05)
        self.rest = b""
        self.Do("HELLO");self.Do("PAUSE");self.Do("RESET");self.Do("SPEED","0")
        self.Run(150)
    def Do(self,*words):
        self.link.sendall((" ".join(words) + "\n").encode())
        while b"\n" not in self.rest: self.rest += self.link.recv(65536)
        line,self.rest = self.rest.split(b"\n",1)
        line = line.decode().strip()
        if not line.startswith("OK"): raise Exception("{0} : {1}".format(" ".join(words)[:60],line))
        return line[2:].strip()
    def Run(self,frames):
        self.Do("RUN","{0:X}".format(frames))
        while self.Do("STATUS").split()[1] != "0": time.sleep(0.005)
    def Click(self,x,y,buttons = 4):                                            # 1 left, 2 right, 4 middle
        for b in (0,buttons,0): self.Do("POINT","{0:X}".format(x),"{0:X}".format(y),str(b));self.Run(6)
    def ShiftClick(self,x,y,isEarly):                                           # isEarly : Shift is let go of first
        place = "{0:X}".format(x),"{0:X}".format(y)
        self.Do("POINT",*place,"0");self.Do("KEYS","2");self.Run(6)
        self.Do("POINT",*place,"1");self.Run(6)
        if isEarly: self.Do("KEYS","0");self.Run(6)
        self.Do("POINT",*place,"0");self.Run(6);self.Do("KEYS","0");self.Run(6)
    def Wheel(self,x,y,*turns):                                                 # Each a frame or two after the last
        self.Do("POINT","{0:X}".format(x),"{0:X}".format(y),"0");self.Run(6)
        for n in turns: self.Do("MOUSE","0","0","0","{0:X}".format(n & 0xFFFF));self.Run(2)
        self.Run(40)
    def Type(self,text):
        for at in range(0,len(text),1000):
            self.Do("TYPE",text[at:at + 1000].encode("latin-1").hex())
            while self.Do("TYPE") != "0": self.Run(10)
        self.Run(10)
    def Settle(self):                                                           # Until the disk has everything
        self.Run(30)
        while int(self.Do("BUSY"),16) & 1: self.Run(5)
    def Close(self):
        self.link.close();self.process.terminate();self.process.wait()

def Batch(program,storage,frames,*options,size = 1280 * 720):
    shot,dump = os.path.join(storage,"shot"),os.path.join(storage,"dump")
    r = subprocess.run([ program,"-storage",storage,"-headless","-speed","0","-frames",str(frames),"-screenshot",shot,"-dump",dump,*options ],
                       stdout = subprocess.DEVNULL)
    return r.returncode,open(shot,"rb").read()[-size * 3:],open(dump,"rb").read()

def PartTwo(work,program,source,Check):
    sys.path.insert(0,os.path.join(source,"scripts"))
    import oberondisk
    card = os.path.join(work,"card")
    os.mkdir(card)
    usual = os.path.join(card,"software/oberon/oberon.dsk")
    made = os.path.join(source,"components/oberon/system/Oberon-2020-08-18.dsk")

    code,first,memory = Batch(program,card,200)
    Check("It starts, and makes its own disk",code == 0 and os.path.exists(usual) and open(usual,"rb").read() == open(made,"rb").read())
    dark = lambda p,x,y,w,h : sum(p[((y + j) * 1280 + x) * 3:((y + j) * 1280 + x + w) * 3].count(b"\0") for j in range(h)) // 3
    Check("The picture : two viewers' titles, and writing",dark(first,802,2,476,10) > 3500 and dark(first,802,242,476,10) > 3500 and 1000 < dark(first,818,256,440,300) < 9000)
    Check("The translated code draws the same",Batch(program,card,200,"-translated")[1] == first)
    for megabytes in (2,4,8):
        _,picture,memory = Batch(program,card,200,"-memory",str(megabytes))
        Check("{0}MB".format(megabytes),picture == first and int.from_bytes(memory[12:16],"little") == megabytes * 0x100000 - 16)
    _,exact,memory = Batch(program,card,200,"-screen","real")
    line = exact[2 * 3840:3 * 3840]
    Check("1024 x 768, dot for dot",len(memory) == 0x100000 and line[:384] == line[-384:] == BLACK * 128 and exact[300 * 3840 + 384:300 * 3840 + 1500] == WHITE * 372)
    _,whole,_ = Batch(program,card,200,"-screen","real","-shown","whole")
    Check("1024 x 768, all of it",whole[300 * 3840:300 * 3840 + 480] == BLACK * 160 and whole[300 * 3840 + 480:300 * 3840 + 1500] == WHITE * 340 and
          len(set(whole[i] for i in range(20 * 3840 + 2300,40 * 3840))) > 30)                      # (Greys)

    real,wide = lambda y : exact[y * 3840 + 384:(y + 1) * 3840 - 384],1152 * 3
    _,tall,_ = Batch(program,card,200,"-screen","real","-shown","tall",size = 1152 * 864)
    Check("1024 x 768, on 1152 x 864",len(tall) == wide * 864 and tall[:48 * wide] == BLACK * (48 * 1152) == tall[-48 * wide:] and
          all(tall[(y + 48) * wide:(y + 49) * wide] == BLACK * 64 + real(y) + BLACK * 64 for y in range(700)))

    def Picture(m):                                                             # Its lines, as control.py has them
        rows = []
        while True:
            try: reply = m.Do("LINE","{0:X}".format(len(rows)))
            except Exception: return rows
            rows.append(rows[-1] if reply == "=" else b"".join(bytes.fromhex(reply[i+3:i+9]) * int(reply[i:i+3],16) for i in range(0,len(reply),9)))
    m = Machine(program,card)
    sizes = []
    for settings in ((1,2),(1,0),(1,2),(0,2)):                                  # To and from it, while it runs
        m.Do("SET","SCREEN",str(settings[0]));m.Do("SET","SHOWN",str(settings[1]));m.Do("RESET");m.Run(200)
        rows = Picture(m);sizes.append((len(rows[0]) // 3,len(rows)))
        if settings == (1,2) and len(sizes) == 1:
            m.Do("POINT","0","0","0");m.Run(10);corner = Picture(m)
            m.Do("POINT","3FF","2FF","0");m.Run(10);other = Picture(m)
    Check("The display changes its size at a restart",sizes == [ (1152,864),(1280,720),(1152,864),(1280,720) ])
    Check("The pointer gets to its corners, and nothing is drawn outside",corner[48] != other[48] and corner[815] != other[815] and
          all(p[y] == BLACK * 1152 for p in (corner,other) for y in (0,47,816,863)) and
          all(l[:192] == BLACK * 64 == l[-192:] for p in (corner,other) for l in p))
    m.Close()

    m = Machine(program,card)                                                   # The middle button's other ways
    m.Click(1100,700,1)
    m.Type("Edit.Open Hilbert.Mod~\nSystem.DeleteFiles W1~\n" + "".join("System.CopyFiles Hilbert.Mod => W{0}~\n".format(n) for n in (1,2,3)))
    has = lambda name : name in oberondisk.Disk(usual).files
    m.Click(850,577,1);m.Settle()
    Check("The left button does no command",not has("W1"))
    m.ShiftClick(850,577,False);m.Settle();first = has("W1")
    m.ShiftClick(850,589,True);m.Settle()
    Check("Shift and the left button do, whichever is let go of first",first and has("W2"))
    m.Wheel(850,565,1);m.Settle();first = has("W1")
    m.Wheel(850,601,-1);m.Settle()
    Check("So does the wheel, either way",not first and has("W3"))
    m.Close()

    m = Machine(program,card,"-uart")
    m.Click(1100,700,1)
    m.Type("Edit.Open Check.Mod~\nORP.Compile Check.Mod/s~\nCheck.Go\nClipboard.Paste\nSystem.DeleteFiles Check.Out~\n")
    m.Click(1150,246);m.Settle()                                                # Edit.Store
    m.Click(850,553);m.Click(300,300,1)
    m.Do("CLIP",MODULE.encode().hex())
    m.Click(850,589);m.Settle()                                                 # Clipboard.Paste, where the caret is
    m.Click(340,6);m.Settle()                                                   # Edit.Store
    d = oberondisk.Disk(usual)
    Check("Typing, the clipboard, and storing what was written",oberondisk.ToPC(d.Get("Check.Mod")).decode() == MODULE if "Check.Mod" in d.files else False)
    m.Click(850,565);m.Run(60);m.Settle()                                       # ORP.Compile
    m.Click(850,577);m.Run(60);m.Settle()                                       # Check.Go
    d = oberondisk.Disk(usual)
    wanted = "{0}\n-4 3\n1718\n{1}\n".format(sum(i * i if i & 1 else -((99 - i) ** 2) for i in range(100)),0xE7EF0)
    got = oberondisk.ToPC(d.Get("Check.Out")).decode() if "Check.Out" in d.files else "nothing"
    Check("The compiler, and what it made",got == wanted,repr(got))
    m.Click(850,601);m.Settle()
    Check("Deleting a file","Check.Out" not in oberondisk.Disk(usual).files)

    m.Click(850,469);m.Do("SPEED","1");m.Do("RESUME")                           # PCLink1.Run
    link = [ sys.executable,os.path.join(source,"scripts/pclink.py") ]
    there,back = os.path.join(work,"Link.Bin"),os.path.join(work,"back")
    os.mkdir(back)
    data = bytes((i * i >> 3) & 0xFF for i in range(255 * 20))
    with open(there,"wb") as f: f.write(data)
    subprocess.run(link + [ "send",there ],stdout = subprocess.DEVNULL)
    subprocess.run(link + [ "receive","Link.Bin" ],cwd = back,stdout = subprocess.DEVNULL)
    ok = os.path.exists(os.path.join(back,"Link.Bin"))
    m.Do("HELLO")                                                               # (It stops listening after 10 seconds of nothing.)
    Check("The serial port, with PCLink1",ok and open(os.path.join(back,"Link.Bin"),"rb").read() == data)
    m.Do("PAUSE");m.Do("SPEED","0");m.Settle()
    m.Do("BUTTON");m.Run(30)
    m.Click(850,577);m.Run(60);m.Settle()
    Check("Its reset button : the memory stays, and Oberon goes on","Check.Out" in oberondisk.Disk(usual).files)
    m.Click(850,601);m.Settle()
    m.Close()

    m = Machine(program,card,"-translated")
    m.Click(850,577);m.Run(60);m.Settle()                                       # Check.Go, from what was stored
    d = oberondisk.Disk(usual)
    got = oberondisk.ToPC(d.Get("Check.Out")).decode() if "Check.Out" in d.files else "nothing"
    Check("After a restart it is all still there, and runs translated",got == wanted and "Link.Bin" in d.files,repr(got))
    m.Do("KEYS","0");m.Close()

    big = os.path.join(card,"card.img")                                         # A whole card, mostly a hole
    with open(big,"wb") as f: f.seek(oberondisk.CARD_START);f.write(open(usual,"rb").read());f.truncate(oberondisk.CARD_START + 0x200000)
    m = Machine(program,card,"-disk","/card.img")
    m.Do("CLIP","");m.Click(850,601);m.Settle();m.Close()                       # Delete it, here
    Check("A whole card, .img","Check.Out" not in oberondisk.Disk(big).files and "Check.Out" in oberondisk.Disk(usual).files)
    os.remove(big)

    d = oberondisk.Disk(usual)                                                  # What the PC's program makes, Oberon can use
    many = { "F{0}.Text".format(i):b"%d" % i for i in range(700) }
    many["Big.Bin"] = data * 60
    for name,what in many.items(): d.Put(name,what)
    d.Put("System.Tool",b"System.DeleteFiles " + b" ".join(b"F%d.Text" % i for i in range(0,700,7)) + b"~\r")
    d.Save()
    m = Machine(program,card);m.Click(850,265);m.Run(600);m.Settle();m.Close()
    d = oberondisk.Disk(usual)
    Check("700 files put there by oberondisk.py, and 100 of them deleted by Oberon",all((n in d.files) == (n[0] != "F" or int(n[1:-5]) % 7 != 0) for n in many) and
          d.Get("Big.Bin") == many["Big.Bin"] and d.Get("F699.Text") == b"699")
    code,_,_ = Batch(program,card,30,"-disk","/oberon.cfg")
    Check("A file that isn't a disk isn't used",code == 0)
