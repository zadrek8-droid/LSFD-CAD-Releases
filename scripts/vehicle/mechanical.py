import math, wave, random,struct,sys
from pathlib import Path
out=Path(sys.argv[1])
out.mkdir(parents=True,exist_ok=True)
for name,hz in [('pump',82),('hydraulic',345)]:
 rng=random.Random(11)
 with wave.open(str(out/(name+'.wav')),'wb') as w:
  w.setparams((1,2,22050,0,'NONE','not compressed'))
  buf=[]
  for i in range(44100):
   t=2*math.pi*i/22050
   phase=hz*t+.4*math.sin(t*3)
   sample=(math.sin(phase)+.45*math.sin(phase*2)+.17*math.sin(phase*4)+.13*math.sin(phase*7))*(1+.16*math.sin(t*11))
   buf.append(int(6400*(sample+.14*rng.uniform(-1,1))))
  w.writeframes(struct.pack('<44100h',*buf))
