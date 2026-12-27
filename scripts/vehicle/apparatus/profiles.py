import json
from pathlib import Path
bind={'knob_63':'throttle','knob_67':'target','knob_68':'inlet','knob_72':'foam','knob_73':'throttle','knob_146':'inlet','knob_148':'target','knob_150':'throttle','knob_153':'foam','knob_155':'tank','btn_23':'engage','btn_28':'governor','btn_158':'tank','btn_159':'light','btn_162':'engage','btn_164':'light','btn_166':'light','btn_168':'engage'}
def vec(a):return '{'+','.join('%.7ff'%x for x in a)+'}'
out=Path("frames.inc").open("w")
for truck in [False,True]:
 rows=json.load(open('truck.json' if truck else 'engine.json'))
 for row in rows:
  n=row['frame'];k=row.get('kind','static');key=bind.get(n[5:],'')
  if k=='pull':key='out'+n[10:]
  if n.startswith('cad_stick'):k='stick';key=['turn','lift','extend'][int(n[-1])]
  if n.startswith('cad_switch'):
   key=['light','armL','footL','armR','footR','speaker','light','speaker'][int(n[10:])-5];k='switch' if key in ['light','speaker'] else 'lever'
  if k=='gauge':key='intake' if n.endswith('6894') else 'pressure'
  if n.startswith('cad_') and n[4:] in ['turn','boom','mid','tip','armL','armR','footL','footR']:
   k='axis';key=dict(boom='lift',mid='extend',tip='extend').get(n[4:],n[4:])
  print('{%d,"%s","%s","%s",%s,%s,%s},'%(truck,n,k,key,vec(row['pivot']),vec(row['bounds'][0]),vec(row['bounds'][1])),file=out)
