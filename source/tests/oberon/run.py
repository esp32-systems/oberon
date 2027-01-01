# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check the CPU, by itself and translated, and then Oberon : its disk, picture, keys, mouse, compiler and so on.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py [cpu]    The first part needs only a C compiler. The second, which "cpu" leaves out, needs build/oberon, and
#                               nothing else, as the ROM and a disk are in it.
#
# *******************************************************************************************
# *******************************************************************************************

import glob,os,random,subprocess,sys,tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE,"../..")
PROGRAM = os.path.join(SOURCE,"../build/oberon")
sys.path.insert(0,HERE)
import rtl
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<72} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why),flush = True)

# *******************************************************************************************
#
#                                       Part 1 : the CPU
#
# *******************************************************************************************

NAMES = "mov lsl asr ror and ann ior xor add sub mul div fad fsb fml fdv".split()
NUMBERS = [ 0,1,2,3,31,32,0xFFFFFFFF,0xFFFFFFFE,0x7FFFFFFF,0x80000000,0x80000001,0xFFFF,0x10000,0x12345678,0x87654321 ]
REALS = [ 0,0x80000000,0x3F800000,0xBF800000,0x40000000,0x40490FDB,0xC0490FDB,0x3EAAAAAB,0x4B000000,0xCB000000,0x4B7FFFFF,0x00800000,0x7F7FFFFF,
          0x7F800000,0x33800000,0x3F7FFFFF,0x3F800001,0xBF800001,0x34000000,0x00000001,0x42C80000 ]

def One(work,name,cases):
    """Each case is an instruction, R1, R2, R3, H and the flags."""
    text = "\n".join(" ".join("{0:X}".format(n) for n in c) for c in cases)
    out = subprocess.run([ os.path.join(work,"cpu"),"one" ],input = text,stdout = subprocess.PIPE,universal_newlines = True).stdout.split("\n")
    for which in range(2):
        bad = ""
        for n,case in enumerate(cases):
            got = tuple(int(w,16) for w in out[n].split()[which * 5:which * 5 + 5]) if n < len(out) else ()
            want = rtl.Instruction(*case,0x0F0F0F0F,0x2000)
            same = got == want if which == 0 else got[:2] + got[3:4] == want[:2] + want[3:4] # (The flags that nothing looks at aren't worked out)
            if not same:
                bad = "{0} : {1}, not {2}".format(" ".join("{0:X}".format(w) for w in case)," ".join("{0:X}".format(w) for w in got)," ".join("{0:X}".format(w) for w in want))
                break
        Check(name + (" translated" if which else ""),bad == "",bad)

def PartOne(work):
    parts = os.path.join(SOURCE,"components")
    files = [ os.path.join(HERE,"cpu.c"),os.path.join(SOURCE,"runtime/source/rv32.c") ] + glob.glob(os.path.join(parts,"risc5/src/*.c"))
    r = subprocess.run([ "gcc","-O2","-Wall","-Wno-unused-function","-DRUNTIME" ] + [ "-I" + os.path.join(SOURCE,d) for d in
                       ("components/risc5/include","shared/systems/common/include","shared/runtime/include","runtime/include") ] + files + [ "-o",os.path.join(work,"cpu") ])
    if r.returncode != 0: sys.exit("The CPU's test can't be compiled")
    dice = random.Random(2013)
    A,B,C = 1 << 24,2 << 20,3
    for op,name in enumerate(NAMES):
        numbers = NUMBERS if op < 12 else REALS
        cases = []
        def Add(uv,b,c,q):
            cases.append(((q << 30) | (uv << 28) | A | B | (op << 16) | (c & 0xFFFF if q else C),dice.getrandbits(32),b,c & W32,dice.getrandbits(32),
                          dice.choice([ 0,1,2,3,4,5,6,7,8,9,10,11 ])))
        W32 = 0xFFFFFFFF
        ways = [ 0,1,2,3 ] if op < 12 else [ 0,1,2 ] if op < 14 else [ 0 ]
        for uv in ways:
            for b in numbers:
                for c in numbers: Add(uv,b,c,0)
                if op < 12:
                    for c in (0,1,2,31,0x7FFF,0x8000,0xFFFF,0x4B00): Add(uv,b,c,1)
            for n in range(1500):
                b,c = dice.getrandbits(32),dice.getrandbits(32)
                if op >= 12 and n & 1: c = (c & 0x807FFFFF) | ((((b >> 23) & 0xFF) + dice.randint(-26,26)) & 0xFF) << 23 # Of about the same size
                if op >= 12 and uv != 0 and n & 2: b = dice.getrandbits(24) if uv == 2 else b
                if op >= 12 and uv != 0 and n & 4: c = 0x4B000000
                Add(uv,b,c,0)
        One(work,name,cases)
    cases = [ (0xC0000000 | (link << 28) | (n << 24) | 0x20000000 | offset,1,2,3,4,flags) for link in (0,1) for n in range(16) for offset in (10,0xFFFFF0)
              for flags in range(12) ]
    cases += [ (0xC0000000 | (link << 28) | (n << 24) | 3,1,2,0x3456,4,flags) for link in (0,1) for n in range(16) for flags in range(12) ]
    One(work,"b and bl, on every condition",cases)
    r = subprocess.run([ os.path.join(work,"cpu"),"random","20000" ],stdout = subprocess.PIPE,universal_newlines = True)
    Check("20000 programs of rubbish, the same translated",r.returncode == 0,"\n" + r.stdout)

with tempfile.TemporaryDirectory() as work:
    PartOne(work)
    if "cpu" not in sys.argv[1:]:
        import system
        system.PartTwo(work,PROGRAM,SOURCE,Check)
print("All of it is right" if wrong == 0 else "{0} wrong".format(wrong))
sys.exit(wrong != 0)
