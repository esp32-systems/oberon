# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      rtl.py
#       Purpose :   What an instruction of the RISC5 should do, for run.py
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       This is Wirth's RISC5.v, Multiplier.v, Divider.v, FPAdder.v, FPMultiplier.v and FPDivider.v, a wire at a time, with the
#       same names. It is slow, and nothing like the emulator's, so that a mistake is unlikely to be in both.
#
# *******************************************************************************************
# *******************************************************************************************

def Bits(v,top,low = None):                                                     # v[top:low]
    low = top if low is None else low
    return (v >> low) & ((1 << (top - low + 1)) - 1)

def Sext(v,width,to):                                                           # Its top bit again and again
    return (v | (-(v >> (width - 1)) << width)) & ((1 << to) - 1)

W32 = 0xFFFFFFFF

def FPAdder(x,y,u,v):
    xs,ys = Bits(x,31),Bits(y,31)
    xe = 0x96 if u else Bits(x,30,23)
    xm = ((1 if not u else Bits(x,23)) << 24) | (Bits(x,22,0) << 1)
    xn = Bits(x,30,0) == 0
    ye = Bits(y,30,23)
    ym = ((1 if not u and not v else 0) << 24) | (Bits(y,22,0) << 1)
    yn = Bits(y,30,0) == 0
    dx,dy = (xe - ye) & 0x1FF,(ye - xe) & 0x1FF
    e0 = ye if Bits(dx,8) else xe
    sx = 0 if Bits(dy,8) else dy & 0xFF
    sy = 0 if Bits(dx,8) else dx & 0xFF
    M25 = (1 << 25) - 1
    def Right(m,s,sc):
        a = (-m if s and not u else m) & M25
        for n in (Bits(sc,1,0),Bits(sc,3,2) * 4):
            a = ((((1 << n) - 1) << (25 - n) if s else 0) | (a >> n)) & M25
        if Bits(sc,7,5): return M25 if s else 0
        if Bits(sc,4): a = ((0xFFFF << 9) if s else 0) | (a >> 16)
        return a
    x3,y3 = Right(xm,xs,sx),Right(ym,ys,sy)
    M27 = (1 << 27) - 1
    Sum = ((xs << 26 | xs << 25 | x3) + (ys << 26 | ys << 25 | y3)) & M27
    s = ((-Sum if Bits(Sum,26) else Sum) + 1) & M27
    sc = 0                                                                      # Pairs of bits, from 25 and 24 down to 3 and 2
    for pair in range(12):
        high = 25 - pair * 2
        if Bits(s,high): sc = pair * 2;break
        if Bits(s,high - 1): sc = pair * 2 + 1;break
    else: sc = 24                                                               # (z10 and z2, so 16 + 8)
    e1 = (e0 - sc + 1) & 0x1FF
    t = Bits(s,25,1)
    for n in (Bits(sc,1,0),Bits(sc,3,2) * 4,Bits(sc,4) * 16): t = (t << n) & M25
    if v: return ((0x7F if Bits(Sum,26) else 0) << 25) | Bits(Sum,25,1)
    if xn: return 0 if u or yn else y
    if yn: return x
    if t == 0 or Bits(e1,8): return 0
    return (Bits(Sum,26) << 31) | (Bits(e1,7,0) << 23) | Bits(t,23,1)

def FPMultiplier(x,y):
    P = (1 << 23) | Bits(x,22,0)
    for S in range(1,25):
        w0 = (1 << 23) | Bits(y,22,0) if P & 1 else 0
        P = ((Bits(P,47,24) + w0) << 23) | Bits(P,23,1)
    xe,ye = Bits(x,30,23),Bits(y,30,23)
    e1 = (xe + ye - 127 + Bits(P,47)) & 0x1FF
    z0 = (Bits(P,47,23) if Bits(P,47) else Bits(P,46,22)) + 1 & 0x1FFFFFF
    sign = Bits(x,31) ^ Bits(y,31)
    if xe == 0 or ye == 0: return 0
    if not Bits(e1,8): return (sign << 31) | (Bits(e1,7,0) << 23) | Bits(z0,23,1)
    return 0 if Bits(e1,7) else (sign << 31) | (0xFF << 23) | Bits(z0,23,1)

def FPDivider(x,y):
    R = Q = 0
    for S in range(26):
        r0 = (1 << 23) | Bits(x,22,0) if S == 0 else R << 1
        d = (r0 - ((1 << 23) | Bits(y,22,0))) & 0x1FFFFFF
        r1 = r0 if Bits(d,24) else d
        Q = (Bits(Q if S else 0,24,0) << 1) | (1 - Bits(d,24))
        R = r1 & 0xFFFFFF
    xe,ye = Bits(x,30,23),Bits(y,30,23)
    e1 = (xe - ye + 126 + Bits(Q,25)) & 0x1FF
    z0 = Bits(Q,25,1) if Bits(Q,25) else Bits(Q,24,0)
    z1 = (z0 + 1) & 0x1FFFFFF
    sign = Bits(x,31) ^ Bits(y,31)
    if xe == 0: return 0
    if ye == 0: return (sign << 31) | (0xFF << 23)
    if not Bits(e1,8): return (sign << 31) | (Bits(e1,7,0) << 23) | Bits(z1,23,1)
    return 0 if Bits(e1,7) else (sign << 31) | (0xFF << 23) | Bits(z0,23,1)

def Divider(x,y,u):
    sign = Bits(x,31) & u
    RQ = -x & W32 if sign else x
    for S in range(32):
        w0 = Bits(RQ,62,31)
        w1 = (w0 - y) & W32
        RQ = ((w0 if Bits(w1,31) else w1) << 32) | (Bits(RQ,30,0) << 1) | (1 - Bits(w1,31))
    q,r = RQ & W32,RQ >> 32
    if not sign: return q,r
    return (-q & W32,0) if r == 0 else ((-q - 1) & W32,(y - r) & W32)

def Multiplier(x,y,u):
    P = x
    for S in range(1,33):
        w0 = y if P & 1 else 0
        high = Sext(Bits(P,63,32),32,33)
        w1 = high - Sext(w0,32,33) if S == 32 and u else high + Sext(w0,32,33)
        P = ((w1 & 0x1FFFFFFFF) << 31) | Bits(P,31,1)
    return P

def Instruction(IR,A,B,C0,H,flags,r15,PC):
    """What is in the first register, H, the flags, R15 and the PC after it. Not for a load or a store."""
    p,q,u,v = [ Bits(IR,31 - n) for n in range(4) ]
    N,Z,C,OV = [ Bits(flags,3 - n) for n in range(4) ]
    imm,op = Bits(IR,15,0),Bits(IR,19,16)
    nxpc = (PC >> 2) + 1
    if p and q:                                                                 # A branch
        cc,S = Bits(IR,26,24),N ^ OV
        cond = Bits(IR,27) ^ [ N,Z,C,OV,C | Z,S,S | Z,1 ][cc]
        to = ((nxpc + Bits(IR,21,0)) if u else Bits(C0,23,2)) if cond else nxpc
        if cond and v:
            r15 = (nxpc << 2) & 0xFFFFFF
            N,Z = 0,int(r15 == 0)
        return A,H,N << 3 | Z << 2 | C << 1 | OV,r15,(to << 2) & 0xFFFFFF
    C1 = (0xFFFF0000 if v else 0) | imm if q else C0
    sc = C1 & 31
    if op == 0: res = ((0xFFFF0000 if v else 0) | imm if not u else imm << 16) if q else (C0 if not u else (H if not v else flags << 28 | 0x53))
    elif op == 1: res = (B << sc) & W32
    elif op == 2: res = (Sext(B,32,64) >> sc) & W32
    elif op == 3: res = ((B << 32 | B) >> sc) & W32
    elif op == 4: res = B & C1
    elif op == 5: res = B & ~C1 & W32
    elif op == 6: res = B | C1
    elif op == 7: res = B ^ C1
    elif op == 8: res = (B + C1 + (u & C)) & W32
    elif op == 9: res = (B - C1 - (u & C)) & W32
    elif op == 10: res = Multiplier(B,C1,1 - u);H = res >> 32;res &= W32
    elif op == 11: res,H = Divider(B,C1,1 - u)
    elif op in (12,13): res = FPAdder(B,((op & 1) ^ Bits(C0,31)) << 31 | Bits(C0,30,0),u,v)
    elif op == 14: res = FPMultiplier(B,C0)
    else: res = FPDivider(B,C0)
    sa,sb,s2 = Bits(res,31),Bits(B,31),Bits(C1,31)
    if op == 8:
        C = (1 - sb) & s2 & (1 - sa) | sb & s2 & sa | sb & (1 - sa)
        OV = sa & (1 - sb) & (1 - s2) | (1 - sa) & sb & s2
    if op == 9:
        C = (1 - sb) & s2 & (1 - sa) | sb & s2 & sa | (1 - sb) & sa
        OV = sa & (1 - sb) & s2 | (1 - sa) & sb & (1 - s2)
    return res,H,sa << 3 | (res == 0) << 2 | C << 1 | OV,r15,nxpc << 2
