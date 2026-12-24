"""every factory preset, all eight voices held 12 s then let go: level, peak, DC, silence after; the voices at full, the worst knobs"""
import subprocess, sys, numpy as np, wave
def run(name, lines):
    open('/tmp/s.txt','w').write("\n".join(lines)); r=subprocess.run(['build/host/octo','/tmp/p','/tmp/s.txt'],capture_output=True,text=True)
    if 'runtime error' in r.stderr: print('UB', r.stderr[:300])
    w=wave.open('/tmp/p.wav'); a=np.frombuffer(w.readframes(w.getnframes()),np.int16).reshape(-1,2)/32768
    global A
    s=a[44100*6:44100*12]; q=a[-22050:]
    m=s.mean(1); f=np.abs(np.fft.rfft(m*np.hanning(len(m))))**2; fr=np.fft.rfftfreq(len(m),1/44100); c=(f*fr).sum()/f.sum()
    print(f"{name:16s} rms {20*np.log10(s.std()+1e-9):6.1f} dB  picco {np.abs(s).max():.2f}  DC {s.mean():+.4f}  centro {c:6.0f} Hz  corr {np.corrcoef(s[:,0],s[:,1])[0,1]:+.2f}  coda {20*np.log10(q.std()+1e-9):6.1f}")
import re
names=re.findall(r'^    \{"([^"]+)", \{\d',open('firmware/src/octo.c').read(),re.M)
for i,n in enumerate(names):
    note = i in (12,13)
    L=[f"300 btn 1"]+[f"400 midi 0xC0 {i} 0"]
    if note: L+= [f"600 midi 0x90 {x} 100" for x in (48,55,60,64)]+[f"12500 midi 0x80 {x} 0" for x in (48,55,60,64)]
    else: L+=["600 btn 13","12500 btn 13"]
    run(n,L+["42000 end"])
W=["300 btn 1"]+[f"400 midi 0xB0 {20+k} 127" for k in range(8,24)]+["500 btn 13"]
for t,tn in enumerate(("FM","RING","LOGICA")):
    for s,sn in enumerate(("COPPIA","VICINA","LFO","TUTTI")):
        run(f"tutto max {tn[:4]} {sn[:4]}", W+[f"450 midi 0xB0 {20+k} {t*63+1}" for k in range(28,32)]+[f"450 midi 0xB0 {20+k} {min(127,s*42+1)}" for k in range(32,36)]+[f"450 midi 0xB0 {20+k} {v}" for k,v in ((46,127),(47,127),(52,127),(53,64),(55,127))]+["12500 btn 13","16000 end"])
