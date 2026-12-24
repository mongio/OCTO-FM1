"""docs/shots: the pages as the firmware draws them"""
import subprocess
from PIL import Image
P="tune - level - mod - tempo forma incrocio sorgente lfo delay moddelay distorsione mani audio midi usb bluetooth sistema".split()
L=["300 btn 1","400 midi 0xC0 2 0","600 btn 13"]; t=6000; T={}
for p in P:
    if p!='-': L.append(f"{t} shot"); T[p]=t
    if p=='sorgente': L.append(f"{t+20} enc 0 0")
    L.append(f"{t+60} enc 0 1")
    if p=='distorsione': L+= [f"{t+80} btn 13",f"{t+100} btn 12"]; t+=12000
    t+=700
L.append(f"{t} end"); open('/tmp/shots.txt','w').write("\n".join(L))
subprocess.run(['build/host/octo','/tmp/sh','/tmp/shots.txt'],stdout=subprocess.DEVNULL)
for p,t in T.items(): Image.open(f'/tmp/sh-{t}.ppm').save(f'docs/shots/{p}.png')
