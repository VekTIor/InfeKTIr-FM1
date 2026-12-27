import subprocess,sys
H="/tmp/h27/h/fm1t/build/host/infektir-usb_host"
P=["wait 1500","wsxf /root/s19/sent.syx a.syx","wait 6000","lncyc 1","turn PRESET 1","wait 300","turn PRESET 1","wait 300","turn PRESET -1","wait 5000","tap HOME","wait 500"]
S={
"home":["key w5 down","key w7 down","wait 1500","shot home.png"],
"preset":["turn PRESET 1","wait 300","shot preset.png"],
"quick":["turn SELECT 1","wait 400","shot quick1.png","turn SELECT 1","wait 400","shot quick2.png"],
"fx":["tap FX","wait 3500","shot fx-dly.png","turn SELECT 1","wait 300","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 3500","shot fx-tape.png","turn SELECT 1","wait 300","shot fx-rev.png","turn SELECT 1","wait 300","shot fx-rev2.png","turn SELECT 1","wait 300","shot fx-eq.png","turn SELECT 1","wait 300","shot fx-lvl.png","turn SELECT 1","wait 300","shot fx-edit.png"],"fxb":["tap FX","wait 200","tap FX","wait 200","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 300","turn K2 9","wait 3500","shot fx-dist.png","turn SELECT 1","wait 300","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 3500","shot fx-char.png","turn SELECT 1","wait 300","shot fx-chor.png","turn SELECT 1","wait 300","shot fx-phas.png","turn SELECT 1","wait 300","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 400","turn K1 1","wait 3500","shot fx-fb.png","turn K1 1","wait 300","shot fx-fblist.png"],"sel":["tap SEL","wait 3500","shot flt1.png","turn K1 -20","wait 200","shot fltk.png","tap SEL","wait 3500","shot model.png","turn SELECT 1","wait 300","shot osc1.png"],
"env":["tap ENV","wait 3500","shot env.png","turn SELECT 1","wait 300","turn SELECT 1","wait 300","turn K1 9","wait 200","turn K2 12","wait 3500","shot env3.png"],
"lfo":["tap LFO","wait 3500","shot lfo.png","turn K2 1","wait 200","shot lfolist.png"],
"mtx":["tap EDIT","wait 600","shot mtx.png","tap REC","wait 3500","shot mtx1.png"],
"arp":["tap ARP","wait 3500","shot arp.png","turn K1 1","wait 300","shot arplist.png"],
"glo":["tap GLO","wait 600","shot glo.png"]+sum([["turn SELECT 1","wait 300",f"shot glo{i}.png"] for i in range(1,8)],[]),
"save":["turn K1 5","wait 300","tap SAVE","wait 800","shot save.png","turn SELECT 12","wait 500","shot save2.png","tap REC","wait 800","shot name.png"],
"play":["press PLAY","wait 700","release PLAY","wait 4000","shot play.png","press OCT-","wait 600","tap PLAY","release OCT-","wait 4000","shot played.png"],"und":["tap SEL","wait 300","turn K1 9","wait 300","press OCT-","wait 600","tap HOME","wait 200","shot undo.png","release OCT-"],"seq":[f"{x}" for i in range(14) for x in (f"sshex /tmp/s27/t{i}.hex","wait 60")]+["sshex /tmp/s27/sg.hex","wait 300","tap SEQ","wait 200","turn SELECT 1","wait 100","turn SELECT -1","wait 100","turn K1 -64","wait 3500","shot seq.png",
"turn SELECT 40","wait 300"]+sum([[f"key {k} down {v}","wait 90",f"key {k} up","wait 60"] for k,v in (("w4",100),("w4",70),("w8",110),("w4",80),("w6",100),("w7",60),("w4",110),("w1",90))],[])+["turn K1 -6","wait 60","turn K4 -3","wait 60","turn K1 4","wait 60","turn K4 -3","wait 60","turn K1 1","wait 60","turn K4 1","wait 60","turn K1 -5","wait 3500","shot steps.png","turn K2 -1","wait 300","shot velo.png","press OCT-","wait 700","shot sshift.png","release OCT-","wait 200","tap SEQ","wait 300","viewis 11","wait 3500","shot song.png","tap PLAY","wait 4500","shot run.png","tap PLAY"],
"multi":["tap GLO","wait 500","turn SELECT 3","wait 300","tap REC","wait 500","shot multi.png","tap REC","wait 500","shot multi2.png"],"midi":["tap GLO","wait 500","turn SELECT 4","wait 300","tap REC","wait 500","shot midi.png"],"audio":["tap GLO","wait 500","turn SELECT 5","wait 300","tap REC","wait 500","shot audio.png"],"fav":["turn PRESET 1","wait 300","turn PRESET 2","wait 300","shot preset2.png"]}
for k in (sys.argv[1:] or S):
    open("t.txt","w").write("\n".join(P+S[k])+"\n")
    r=subprocess.run([H,"t.txt","s"],capture_output=True,text=True).stdout
    b=[l for l in r.splitlines() if "no " in l or "FAIL" in l]; print(k,b[:3])
