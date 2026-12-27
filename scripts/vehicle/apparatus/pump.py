from rig import *
from groups import *
r=Rig('orig.dff');d=r.d;g=d.geometry_list[4]
assert names(g)[3]=='207firetruk92interior128' and sum(t.material==3 for t in g.triangles)==48
g.materials[3]=deepcopy(g.materials[0]);g.materials[3].color=dff.RGBA(204,204,204,255)
g.extensions.pop("mat_split");r.ge[5]=chunks(g.to_mem())[0]
print(len(r.ge),len(r.fr),[x[0] for x in r.s[:4]])
uv=np.array(uv).reshape(-1,3,2);norm=np.array(json.load(open('norm.json'))).reshape(-1,3,3)
used=set(range(2,4))|set(range(10,21))|set(range(140,146))
tx=['dinghyblack','dinghyblack','cad_chrome','cad_panels','cad_gauges','dinghyblack','cad_red']
controls=[]
def emit(name,ids,kind='static'):
 assert not set(ids)&used;used.update(ids)
 ix=sum([groups[i] for i in ids],[])
 a=v[f[ix,:3].flatten()];side=int(np.sign(a[:,0].mean()))
 assert (a[:,0]*side>0).all()
 pivot=(a.min(0)+a.max(0))/2
 offset=np.array([-.010 if side<0 else -.007,0,0])
 h=dff.Geometry();h.uv_layers=[[]];h.has_vertices=h.has_normals=1
 mats=sorted(set(f[ix,3]))
 for m in mats:
  mat=deepcopy(g.materials[0 if m==2 else 4]);mat.textures[0].name=tx[m];h.materials.append(mat)
 lookup={}
 for j in ix:
  tri=[]
  for k,x in enumerate(f[j,:3]):
   key=(x,*uv[j,k],*norm[j,k])
   if key not in lookup:
    lookup[key]=len(h.vertices);h.vertices.append(dff.Vector(*(v[x]-pivot)));h.normals.append(dff.Vector(*norm[j,k]))
    u,t=uv[j,k];h.uv_layers[0].append(dff.TexCoords(u,1-t))
   tri.append(lookup[key])
  h.triangles.append(dff.Triangle(tri[1],tri[0],mats.index(f[j,3]),tri[2]))
 sphere(h);r.add(name,11,pivot+offset,h)
 controls.append(dict(frame=name,kind=kind,pivot=list(pivot+offset),axis=[side,0,0],bounds=[list(a.min(0)-pivot),list(a.max(0)-pivot)]))
for i,j in zip([63,67,68,72,73,146,148,150,153,155],[118,119,120,121,122,147,149,151,154,156]):emit('pump_knob_'+str(i),[i,j],'rotary')
for i,j in [(30,31),(74,75),(76,77),(80,81),(83,84),(86,87),(123,170),(93,94),(101,102),(104,105),(111,115)]:emit('pump_pull_'+str(i),[i,j],'pull')
for i in [23,28,158,159,162,164,166,168]:emit('pump_btn_'+str(i),[i],'button')
for i in [25,26,49,50,51,52,53,56,57,58,59,60]:emit('pump_ind_'+str(i),[i],'indicator')
for side in [-1,1]:
 emit('pump_left' if side<0 else 'pump_right',[i for i,ix in enumerate(groups) if i not in used and v[f[ix[0],0],0]*side>0])
assert len(used)==len(groups)
# The ten dial pointers are printed on the atlas. Reuse each original
# diagonal texel strip, with a stationary white sample under its rest pose.
for j,cy in [(6882,.887),(6970,.887),(7022,.887),(7118,.887),(7170,.887),(7204,.887),(7216,.887),(7228,.887),(7240,.887),(6894,.65)]:
 A=np.c_[uv[j],np.ones(3)]
 pivot=np.linalg.solve(A.T,[.884,cy,1])@v[f[j,:3]]+[-.010,0,0]
 assert abs(pivot[0]+.8639)<.001
 for cover in [True,False]:
  h=dff.Geometry();h.has_vertices=h.has_normals=1;h.uv_layers=[[]]
  mat=deepcopy(g.materials[4]);mat.textures[0].name='cad_gauges';h.materials=[mat]
  for t,w in [(-.050,-.006),(.042,-.006),(.042,.006),(-.050,.006)]:
   u0=.884+t-w;v0=cy+t+w
   h.vertices.append(dff.Vector(0,-(t-w)*.428,(t+w)*.428))
   h.normals.append(dff.Vector(-1,0,0))
   h.uv_layers[0].append(dff.TexCoords(.87,1-cy-.017) if cover else dff.TexCoords(u0,1-v0))
  h.triangles=[dff.Triangle(1,0,0,2),dff.Triangle(2,0,0,3)]
  sphere(h);pos=pivot+[-.00065 if cover else -.0013,0,0]
  name=('dial_mask_' if cover else 'dial_hand_')+str(j)
  r.add(name,11,pos,h)
  if not cover:controls.append(dict(frame=name,kind='gauge',pivot=list(pos),axis=[-1,0,0],bounds=[[-.001,-.024,-.024],[.001,.024,.024]]))

r.save('firetruk.dff')
Path('firetruk.txd').write_bytes(merge(Path('orig1.txd').read_bytes(),Path('donor.txd').read_bytes(),dict(chrome='cad_chrome',panels_d='cad_panels',pumppanel_d='cad_gauges',red='cad_red')))
Path('engine.json').write_text(json.dumps(controls,indent=2))
