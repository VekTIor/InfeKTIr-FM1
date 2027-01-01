import subprocess,re
H="/root/hdk20/h/fm1t/build/host/infektir-usb_host"
P="wait 1500\nlisten\nwsxf /root/s19/sent.syx a.syx\nwait 6000\nturn PRESET 1\nwait 300\nturn PRESET 1\nwait 300\nturn PRESET -1\nwait 5000\n"
B=lambda n:128+n
def st(n): return "turn SELECT 1\nwait 200\n"*n
def tl(k,n): return f"turn {k} 1\nwait 400\n"*(n+1)    # a list: its first detent shows it
def t(k,n): return f"turn {k} {1 if n>0 else -1}\nwait 400\n"*abs(n)
FX="tap FX\nwait 300\n"; FX2=FX+FX
U="press OCT-\nwait 700\ntap HOME\nwait 200\nrelease OCT-\nwait 300\n"
def ck(**k): return "".join(f"byteis {b} {v}\n" for b,v in k.items())
def by(d): return "".join(f"byteis {b} {v}\n" for b,v in d.items())
def tx(d): return "".join(f"tixis {b} {v}\n" for b,v in d.items())
C=[("imported reverb",FX,by({B(28):58,B(51):88,B(52):40,B(53):64,B(62):1|2|16})),
("reverb send, time, damping",FX+st(2)+t("K1",10)+t("K2",-8)+t("K3",5),""),
("reverb type off keeps the HyperSaw bit",FX+st(2)+"turn K4 -1\nwait 100\nturn K4 -1\nwait 100\n",by({B(62):17,B(28):58})),
("reverb type undone",FX+st(2)+"turn K4 -1\nwait 100\nturn K4 -1\nwait 100\n"+U,by({B(62):19})),
("room hall",FX+st(3)+tl("K1",1),by({B(62):27})),
("tape free: classic delay off",FX+st(1)+tl("K1",2),by({B(62):83,B(20):2|12,112:0,113:0,119:64})),
("tape clocked 4/16 3/16",FX+st(1)+tl("K1",1),by({B(20):1|12,114:4|24})),
("classic delay on again: tape off",FX+st(1)+tl("K1",2)+"turn SELECT -1\nwait 300\n"+tl("K1",1),by({B(62):19,B(20):0,112:1})),
("character lead",FX2+st(1)+tl("K1",5),by({B(97):5,B(98):112})),
("character widener, tune",FX2+st(1)+tl("K1",7)+t("K3",1),""),
("character back to analog",FX2+st(1)+tl("K1",5)+t("K1",-5),by({B(97):0,B(98):32})),
("filter bank vowel",FX2+st(4)+tl("K1",3),by({B(29):3,B(37):100,B(38):64,B(39):64,B(40):40})),
("osc 2 classic, 1 as it was","tap SEL\nwait 300\ntap SEL\nwait 300\nturn K2 -1\nwait 100\nturn K2 -1\nwait 100\n",by({B(63):0,B(62):19})),
("envelope 3 attack: its slope flat","tap ENV\nwait 300\n"+st(2)+t("K1",5)+t("K4",9),tx({3:64})),
]
def run(b): 
    open("v.txt","w").write(P+b); return subprocess.run([H,"v.txt","o"],capture_output=True,text=True).stdout
bad=0
for n,a,c in C:
    o=run(a+c); L=[l.strip() for l in o.splitlines() if "byteis" in l or "tixis" in l]; f=[l for l in L if l.startswith("FAIL")]; bad+=bool(f); print("FAIL" if f else "ok  ",n,f[:4], "" if L else "(no bytes checked)")
# saved, another patch, back; a restart
E=FX+st(1)+tl("K1",2)+FX+st(2)+tl("K1",5)+""
o=run("tap ENV\nwait 300\n"+st(2)+t("K1",9)+FX+st(1)+tl("K1",2)+"tap SAVE\nwait 600\ntap REC\nwait 600\ntap REC\nwait 600\ntap REC\nwait 1500\nshot sv.png\ntap HOME\nwait 300\nturn PRESET 1\nwait 300\nturn PRESET 1\nwait 5000\nturn PRESET -1\nwait 300\nturn PRESET -1\nwait 5000\n"+by({B(62):83,B(20):14})+"tixis 3 64\nshot sv2.png\n")
print([l.strip() for l in o.splitlines() if re.search("byteis|tixis|said",l)])
o=run("mxmode 3\nwait 500\npress OCT-\nwait 700\ntap b5\nrelease OCT-\nwait 300\n"+"setb 2\nwait 300\n"+FX+st(1)+"wait 3500\nshot pb1.png\nturn K1 1\nwait 200\nshot pb2.png\n"); print([l for l in o.splitlines() if "said" in l or "no " in l][-4:])
