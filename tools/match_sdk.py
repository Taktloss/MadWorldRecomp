#!/usr/bin/env python3
"""Ordnet die Ersatzfunktionen der Laufzeit (Adressen aus Mario Kart Wii PAL) den Funktionen von MadWorld PAL zu.

Aufruf im Projektordner: match_sdk.py <symbols.txt von dtk> <Ausgabe>
Beide Spiele enthalten Nintendos SDK, meist in gleicher Reihenfolge und mit gleichen Groessen. Anker sind gleiche
Namen und lange gleiche Groessenfolgen; die Luecken dazwischen richtet eine Ausrichtung nach Groesse aus.
Die Gegenprobe versteckt je ein Achtel der bekannten Namen und vergleicht. HAND: einzeln nach Groesse, Reihenfolge
und Hardware-Registern bestimmt. Zugeordnet heisst nicht, dass die Ersatzfunktion mit MadWorlds Fassung zusammenpasst.
"""
import sys
if len(sys.argv) != 3:
    sys.exit(__doc__)
import re,bisect,collections,json,glob
mk=[]
for l in open("engine/wiicompiled/projects/mkwii/MAP.txt"):
    p=l.split()
    if len(p)>=2 and re.fullmatch(r"(0x)?[0-9a-fA-F]{8}",p[0]) and not re.search(r"_caseD_|_switch$|::switch",p[-1]): mk.append((int(p[0],16),p[-1]))
mk=[x for x in sorted(dict(mk).items()) if x[0]<0x80244de0]
mw=[]
for l in open(sys.argv[1]):
    m=re.match(r"(\S+) = (\S+?):0x([0-9A-Fa-f]{8}); // type:function size:0x([0-9A-Fa-f]+)",l)
    if m: mw.append((int(m[3],16),m[1]))
mw.sort()
R=lambda a:[(b[0]-c[0]+15)//16 for c,b in zip(a,a[1:])]+[1]
sk,sw=R(mk),R(mw); name={n:a for a,n in mw}
def names(n):
    c={n,n.replace("RVL::","")}
    for x in list(c):
        if "::" in x:
            ns,_,r=x.rpartition("::"); u=re.match(r"_*",r)[0]
            c|={ns+"_"+r,ns+r,u+ns+r[len(u):],ns.replace("::","")+r,u+ns.replace("::","")+r[len(u):],r}
    return c
# Diagonalen mit Luecken: Saat = 6 gleiche Groessen (nicht alle klein), dann DP-Verlaengerung
seed=collections.defaultdict(list); K=5
for j in range(len(sw)-K): seed[tuple(sw[j:j+K])].append(j)
vote=collections.defaultdict(collections.Counter)
for i in range(len(sk)-K):
    t=tuple(sk[i:i+K])
    if sum(t)<12 or len(set(t))<3: continue
    c=seed.get(t,())
    if len(c)>6: continue
    for j in c:
        n=0
        while i+n<len(sk) and j+n<len(sw) and sk[i+n]==sw[j+n]: n+=1
        for k in range(n): vote[i+k][j+k]=max(vote[i+k][j+k],n)
HAND = {
    # None: MadWorld hat kein Gegenstueck. 803244C4 sieht aehnlich aus, ist aber NANDMoveAsync (ruft nandMove 803242B8).
    "NAND::GetLength": None,
    # Am Maschinencode bestimmt: 80371740 liest eine Liste von Formaten, 80371904 schickt die Register 70/80/90 ab.
    "GX::SetVtxAttrFmtv": 0x80371740,
    "__GX::SetVAT": 0x80371904,
    "GX::GetVtxAttrFmtv": None,
    "GX::SetProjection": 0x80375D74,
    "GX::SetProjectionv": 0x80375DD8,
    "GX::LoadPosMtxImm": 0x80375E24,
    "GX::LoadNrmMtxImm": 0x80375E74,
    "GX::SetCurrentMtx": 0x80375ECC,
    "GX::LoadTexMtxImm": 0x80375EEC,
    "__GX::SetViewport": 0x80375FA0,
    "GX::SetViewportJitter": 0x80376030,
    "GX::SetViewport": 0x8037606C,
    "GX::SetZScaleOffset": 0x80376098,
    "GX::SetScissor": 0x803760C8,
    "GX::SetScissorBoxOffset": 0x80376130,
    "GX::SetClipMode": 0x8037616C,
    "__GX::SetMatrixIndex": 0x80376194,
    "GX::SetGPMetric": 0x8037621C,
    "AIRegisterDMACallback": 0x80314B7C,
    "AIInitDMA": 0x80314BC0,
    "AIStartDMA": 0x80314C3C,
    "AIGetDMABytesLeft": 0x80314C64,
    "AIGetDMAStartAddr": 0x80314C74,
    "AIGetDMALength": 0x80314C8C,
    "AICheckInit": 0x80314C9C,
    "AIGetDSPSampleRate": 0x80314D1C,
    "AIInit": 0x80314D30,
    # DVDLow: jede Funktion nennt sich in ihrem eigenen Fehlertext
    "DVD::LowStopMotor": 0x8030EE3C,
    "DVD::LowRequestError": 0x8030F138,
    "0x80165d20": 0x8030F2AC, # DVDLowReset
    "DVD::LowAudioBufferConfig": 0x8030F428,
    "DVD::LowSetMaximumRotation": 0x8030F750,
    "DVD::LowPrepareCoverRegister": 0x8030FC24,
    "DVD::LowPrepareStatusRegister": 0x8030FD8C,
    "DVD::LowClearCoverInterrupt": 0x80310078,
}

LO,HI=0x802F2000,0x8037E000
J=[j for j,(a,_) in enumerate(mw) if LO<=a<HI]; j0,j1=J[0],J[-1]+1
A=[(i,a,n) for i,(a,n) in enumerate(mk) if a<0x80202000 and a>=0x80120000]
def run(hold=()):
    anchor={}
    for i,a,n in A:
        c=[k for x in names(n) if x in name and LO<=name[x]<HI for k in [bisect.bisect_left(mw,(name[x],""))]]
        if c and i not in hold: anchor[i]=(c[0],1000)
        else:
            v=[(L,j) for j,L in vote.get(i,{}).items() if j0<=j<j1 and L>=6]
            if v and i not in hold: L,j=max(v); anchor[i]=(j,L)
    # Laengste streng steigende Kette je zusammenhaengendem Stueck: Anker verwerfen, die ihren Nachbarn widersprechen
    keys=sorted(anchor); ok={}
    for p,i in enumerate(keys):
        j,L=anchor[i]
        near=[(anchor[q][0]-j)-(q-i) for q in keys[max(0,p-3):p]+keys[p+1:p+4]]
        if L==1000 or sum(abs(d)<=6 for d in near)*2>=len(near): ok[i]=j
    res={i:(j,"Anker") for i,j in ok.items()}
    keys=sorted(ok)
    def dp(I,Jr,cost_end=True):
        n,m=len(I),len(Jr); D=[[0]*(m+1) for _ in range(n+1)]; B=[[None]*(m+1) for _ in range(n+1)]
        for x in range(1,n+1): D[x][0]=-1.2*x;B[x][0]="u"
        for y in range(1,m+1): D[0][y]=-1.2*y;B[0][y]="l"
        for x in range(1,n+1):
            for y in range(1,m+1):
                s,t=sk[I[x-1]],sw[Jr[y-1]]
                sc=2 if s==t else -0.3 if abs(s-t)<=max(1,.12*max(s,t)) else -3
                D[x][y],B[x][y]=max((D[x-1][y-1]+sc,"d"),(D[x-1][y]-1.2,"u"),(D[x][y-1]-1.2,"l"))
        x,y=n,m
        while x or y:
            b=B[x][y]
            if b=="d":
                x-=1;y-=1
                res.setdefault(I[x],(Jr[y],"DP=" if sk[I[x]]==sw[Jr[y]] else "DP~"))
            elif b=="u": x-=1
            else: y-=1
    for a,b in zip(keys,keys[1:]):
        gi,gj=b-a-1,ok[b]-ok[a]-1
        if gi>0 and 0<gj<=gi*2+25 and gi<=gj*2+25: dp(list(range(a+1,b)),list(range(ok[a]+1,ok[b])))
    return res
if __name__=="__main__":
    base=run(); import random
    random.seed(1)
    known=[(i,bisect.bisect_left(mw,(name[x],""))) for i,a,n in A for x in names(n) if x in name and LO<=name[x]<HI]
    known=list(dict(known).items()); random.shuffle(known); st=collections.Counter(); bad=[]
    for f in range(8):
        part=known[f::8]; r=run({i for i,_ in part})
        for i,j in part:
            if i not in r: st["offen"]+=1
            else:
                g=r[i][0]==j; st[(r[i][1],g)]+=1
                if not g: bad.append((mk[i][1],hex(mw[r[i][0]][0]),hex(mw[j][0]),r[i][1]))
    print("8-fache Gegenprobe",dict(st)); print(bad)
    nat=collections.defaultdict(set)
    for f in glob.glob("engine/wiicompiled/runtime/src/**/*.cpp",recursive=True)+glob.glob("engine/wiicompiled/runtime/src/**/*.h",recursive=True)+glob.glob("engine/wiicompiled/runtime/include/**/*.h",recursive=True):
        for m in re.finditer(r"(?<![0-9a-fA-F])(8[0-9a-fA-F]{7})(?![0-9a-fA-F])",open(f,errors="ignore").read()): nat[int(m[1],16)].add(f)
    rows, missing = [], []
    for i, (a, n) in enumerate(mk):
        if a not in nat: continue
        direct = [name[x] for x in names(n) if x in name and re.match(r"_*(EXI|init_hardware)", n.replace("RVL::", ""))]
        if n in HAND and HAND[n] is None: missing.append((a, n))
        elif n in HAND: rows.append((a, HAND[n], n, "Hand"))
        elif i in base: rows.append((a, mw[base[i][0]][0], n, base[i][1]))
        elif direct: rows.append((a, direct[0], n, "Name"))
        else: missing.append((a, n))
    targets = [r[1] for r in rows]
    assert len(set(targets)) == len(targets), "doppelte Ziele"
    with open(sys.argv[2], "w", encoding="utf-8") as out:
        out.write("# Mario Kart Wii PAL -> MadWorld PAL, erzeugt von tools/match_sdk.py\n")
        for r in rows: out.write("%08X %08X %s %s\n" % r)
        for a, n in missing: out.write("%08X -------- %s fehlt\n" % (a, n))
    print(len(rows), "zugeordnet", collections.Counter(r[3] for r in rows), len(missing), "ohne Gegenstueck")
