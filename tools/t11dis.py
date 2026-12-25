#!/usr/bin/env python3
"""Disassembler for the DEC T-11 (PDP-11 family).

Usage: t11dis.py FILE BASE START END     (addresses in hex)
FILE holds the program as the processor sees it, starting at BASE. If the chips
are split into low and high bytes, join them first.
"""
import sys
R=['R0','R1','R2','R3','R4','R5','SP','PC']
def w(d,a): return d[a]|d[a+1]<<8
class D:
    def __init__(s,mem): s.m=mem
    def ea(s,f,pc):
        m,r=f>>3,f&7
        if r==7 and m in(2,3,6,7):
            v=w(s.m,pc); 
            if m==2: return '#%04X'%v,pc+2,('i',v)
            if m==3: return '@#%04X'%v,pc+2,('a',v)
            t=(pc+2+v)&0xffff
            return ('%04X'%t if m==6 else '@%04X'%t),pc+2,('r',t)
        if m in(6,7): v=w(s.m,pc); return ('@' if m==7 else '')+'%04X(%s)'%(v,R[r]),pc+2,('x',v)
        return ['%s','(%s)','(%s)+','@(%s)+','-(%s)','@-(%s)'][m]%R[r],pc,None
    def ins(s,a):
        o=w(s.m,a); pc=a+2; refs=[]
        def E(f):
            nonlocal pc
            t,pc,r=s.ea(f,pc)
            if r: refs.append(r)
            return t
        top=o>>12; b='B' if o&0x8000 else ''
        two={1:'MOV',2:'CMP',3:'BIT',4:'BIC',5:'BIS',6:'ADD',9:'MOVB',10:'CMPB',11:'BITB',12:'BICB',13:'BISB',14:'SUB'}
        if top in two:
            x=E(o>>6&63); y=E(o&63); return '%s %s,%s'%(two[top],x,y),pc,refs
        if o>>9==0o004: x=E(o&63); return 'JSR %s,%s'%(R[o>>6&7],x),pc,refs
        if o>>9==0o074: x=E(o&63); return 'XOR %s,%s'%(R[o>>6&7],x),pc,refs
        if o>>9==0o077: return 'SOB %s,%04X'%(R[o>>6&7],pc-2*(o&63)),pc,refs
        br={0o0004:'BR',0o0010:'BNE',0o0014:'BEQ',0o0020:'BGE',0o0024:'BLT',0o0030:'BGT',0o0034:'BLE',0o1000:'BPL',0o1004:'BMI',0o1010:'BHI',0o1014:'BLOS',0o1020:'BVC',0o1024:'BVS',0o1030:'BCC',0o1034:'BCS'}
        k=(o>>8<<2)&0o1774
        if k in br and (o>>11&15)==0 :
            t=o&255; t=t-256 if t>127 else t; return '%s %04X'%(br[k],pc+2*t),pc,refs
        one={0o0050:'CLR',0o0051:'COM',0o0052:'INC',0o0053:'DEC',0o0054:'NEG',0o0055:'ADC',0o0056:'SBC',0o0057:'TST',0o0060:'ROR',0o0061:'ROL',0o0062:'ASR',0o0063:'ASL'}
        k=o>>6&0o777
        if k in one: x=E(o&63); return one[k]+b+' '+x,pc,refs
        if o>>6==1: x=E(o&63); return 'JMP '+x,pc,refs
        if o>>6==3: x=E(o&63); return 'SWAB '+x,pc,refs
        if o>>6==0o067: x=E(o&63); return 'SXT '+x,pc,refs
        if o>>6==0o1064: x=E(o&63); return 'MTPS '+x,pc,refs
        if o>>6==0o1067: x=E(o&63); return 'MFPS '+x,pc,refs
        if o>>3==0o20: return 'RTS '+R[o&7],pc,refs
        if o in(0,1,2,3,4,5,6): return ['HALT','WAIT','RTI','BPT','IOT','RESET','RTT'][o],pc,refs
        if o>>8==0o104000>>8: return 'EMT %d'%(o&255),pc,refs
        if o>>8==0o104400>>8: return 'TRAP %d'%(o&255),pc,refs
        if 0o240<=o<=0o277: return 'NOP' if o==0o240 else 'CC %o'%o,pc,refs
        return '.word %04X'%o,pc,refs

if __name__ == '__main__':
    if len(sys.argv) != 5: sys.exit(__doc__)
    data = open(sys.argv[1], 'rb').read(); base, a, e = (int(x, 16) for x in sys.argv[2:])
    m = bytearray(65536); m[base:base + len(data)] = data[:65536 - base]; d = D(m)
    while a < e: t, n, _ = d.ins(a); print('%04X  %s' % (a, t)); a = n
