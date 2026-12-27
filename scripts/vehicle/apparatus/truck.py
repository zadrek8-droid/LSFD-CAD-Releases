from islands import *
r=Rig('orig5.dff');d=read('orig7.dff')
src=Path('orig8.txd').read_bytes();dest=Path('orig6.txd').read_bytes()
textures=native(src);old=native(dest);aliases={}
scale=1.123
def fit(x):return x*scale+np.array([0,7.433,.221])
positions={0:np.zeros(3)};profile=[];count=0
def part(i,name,parent,pivot,select=None):
 global count
 g,x,m=geom(d,i);h=deepcopy(g);h.extensions.pop('mat_split',None)
 if select is not None:
  ix=[k for j,group in enumerate(islands(g,x)) if j in select for k in group]
  h.triangles=[g.triangles[k] for k in ix]
  if name.startswith("cad_ram"):
   # Reuse the eight longitudinal faces of the solid donor cylinder.
   # Narrow their radius for the sliding part and keep its existing end cap.
   h.triangles=[t for t in h.triangles if min(x[t.a,1],x[t.b,1],x[t.c,1]) < -3]
   ctr=np.array(pivot);low=np.array([ctr[0],-2.6349,1.3211])
   for j in {k for t in h.triangles for k in (t.a,t.b,t.c)}:
    if x[j,1]>-3:x[j]=low+(x[j]-low)*.68
    else:x[j]=ctr+(x[j]-ctr)*.68

 idx=sorted({a for t in h.triangles for a in [t.a,t.b,t.c]});lookup={k:j for j,k in enumerate(idx)}
 h.triangles=[t._replace(a=lookup[t.a],b=lookup[t.b],c=lookup[t.c]) for t in h.triangles]
 count+=len(h.triangles)
 a=fit(x[idx]);p=fit(np.array(pivot)) if pivot is not None else (a.min(0)+a.max(0))/2
 h.vertices=[dff.Vector(*v) for v in a-p]
 if g.normals:h.normals=[dff.Vector(*(m[:3,:3]@g.normals[j])) for j in idx]
 h.uv_layers=[[layer[j] for j in idx] for layer in g.uv_layers]
 if g.prelit_colors:h.prelit_colors=[g.prelit_colors[j] for j in idx]
 for mat in h.materials:
  for t in mat.textures:
   n=t.name.lower()
   if n in textures and (n not in old or old[n]!=textures[n]):t.name=aliases.setdefault(n,'cad_a'+str(len(aliases)))
   else:assert n in old or n in ['vehiclegeneric256','vehiclelights128'],n
 sphere(h)
 frame=r.add(name,parent,p-positions[parent],h);positions[frame]=p
 profile.append(dict(frame=name,parent=parent,pivot=list(p),bounds=[list(a.min(0)-p),list(a.max(0)-p)]))
 return frame
center=[.018,-1.622,1.068];hinge=[.0012,-2.10265,1.71295]
part(67,'cad_mount',0,center)
turn=part(68,'cad_turn',0,center)
part(69,'cad_base',turn,center)
panel=part(21,'cad_console',turn,None,set(range(46))-set(range(5,13))-{13,14,15,27,28,29,30,31,32,33})
for j in range(5,13):part(21,'cad_switch'+str(j),panel,None,[j])
part(21,'cad_speaker',panel,None,range(27,34))
for j,x in enumerate([-.973,-1.076,-1.179]):part(21,'cad_stick'+str(j),panel,[x,-2.026,2.02],[13+j])
middle=set(range(62,91))|set(range(168,226))
part(60,'cad_pedestal',turn,hinge,[0,40])
boom=part(60,'cad_boom',turn,hinge,set(range(228))-middle-{0,1,40,41})
mid=part(60,'cad_mid',boom,hinge,middle)
tip=part(61,'cad_tip',mid,hinge)
for i,n,parent in [(62,'lamps',boom),(63,'detail',boom),(64,'rail',boom),(65,'tiplight',tip)]:part(i,'cad_'+n,parent,None)
for j,side in enumerate('LR'):
 arm=part(75,'cad_arm'+side,0,None,([0,2,3],[1,4,5])[j])
 part(66,'cad_foot'+side,arm,None,[j,j+2])
assert count+len(islands(d.geometry_list[60],geom(d,60)[1])[1])+len(islands(d.geometry_list[60],geom(d,60)[1])[41])==sum(len(d.geometry_list[i].triangles) for i in [21,*range(60,70),75])
# Reuse only the original ladder and support geometry slots, leaving frame indices intact.
for label,j,x in [('L',41,-.6481),('R',1,.6504)]:
 low=[x,-2.6349,1.3211];high=[x,-3.3692,2.1377]
 shell=part(60,'cad_cyl'+label,turn,low,[j])
 part(60,'cad_ram'+label,shell,high,[j])
for i in [5,4,3,2]:
 r.ge[i+1]=r.ge.pop()
 a=r.at.pop();sub=chunks(a[2]);k,w,h=sub[0];sub[0]=k,w,h[:4]+struct.pack('<II',i,5)+h[12:]
 ai=[j for j,c in enumerate(r.s) if c[0]==20][i]
 assert struct.unpack_from('<I',chunks(r.s[ai][2])[0][2],4)[0]==i
 r.s[ai]=20,r.w,join(sub)
r.save('lafdtiller.dff')
Path('lafdtiller.txd').write_bytes(merge(dest,src,aliases))
Path('truck.json').write_text(json.dumps(profile,indent=2))
print(count,aliases)
