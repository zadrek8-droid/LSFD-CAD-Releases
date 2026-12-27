from rig import *
for old,src,new,changes,prof in [('orig','orig1','firetruk',[4],'engine'),('orig5','orig6','lafdtiller',[2,3,4,5],'truck')]:
 a=Rig(old+'.dff');b=Rig(new+'.dff')
 tx0=native(Path(src+'.txd').read_bytes());tx=native(Path(new+'.txd').read_bytes())
 assert all(tx[k]==t for k,t in tx0.items())
 assert a.s[-1]==b.s[-1] and a.fr[1:]==b.fr[1:len(a.fr)]
 assert b.fr[0][2][4:len(a.fr[0][2])]==a.fr[0][2][4:]
 for i in range(len(a.ge)-1):
  if i not in changes:assert a.ge[i+1]==b.ge[i+1]
 nodes=json.load(open(prof+'.json'));frames=[x.name for x in b.d.frame_list]
 for node in nodes:
  n=node['frame'];assert frames.count(n)==1
  j=frames.index(n);frame=b.d.frame_list[j]
  assert frame.parent<j and frame.parent>=0
  loc=np.array(frame.position);k=frame.parent
  while k>=0:
   q=b.d.frame_list[k];loc=np.array(q.position)+np.array(q.rotation_matrix).T@loc;k=q.parent
  assert np.allclose(loc,node['pivot'],atol=.0001),(n,loc,node['pivot'])
  geom=next(a.geometry for a in b.d.atomic_list if a.frame==j)
  g=b.d.geometry_list[geom]
  assert len(g.vertices)==len(g.normals)==len(g.uv_layers[0])
  for values in [g.vertices,g.normals,g.uv_layers[0]]:assert np.isfinite(values).all()
  assert not(set(k.lower() for k in names(g))-set(tx)-{'vehiclegeneric256','vehiclelights128','-'})
  assert all(max(t.a,t.b,t.c)<len(g.vertices) and t.material<len(g.materials) for t in g.triangles)
  assert np.min(np.linalg.norm(np.array(g.normals),axis=1))>.5,n
 print(new,len(b.d.frame_list),len(b.d.atomic_list),len(nodes),len(tx))
