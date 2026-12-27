from aerial import *
def geom(d,i):
 a=next(a for a in d.atomic_list if a.geometry==i);g=d.geometry_list[i];m=world(d,a.frame);x=np.array(g.vertices)@m[:3,:3].T+m[:3,3]
 return g,x,m
def islands(g,x):
 seen={};p=[seen.setdefault(tuple(a),i) for i,a in enumerate(x.round(4))]
 def root(i):
  while i!=p[i]:i=p[i]
  return i
 for t in g.triangles:
  p[root(t.b)]=root(t.a);p[root(t.c)]=root(t.a)
 groups={}
 for i,t in enumerate(g.triangles):groups.setdefault(root(t.a),[]).append(i)
 return list(groups.values())
def points(g,x,ix):return x[[j for i in ix for j in (g.triangles[i].a,g.triangles[i].b,g.triangles[i].c)]]
if __name__=='__main__':
 for path,ids in [('orig5.dff',[5,2,3,4]),('orig7.dff',[60,61,21,68,75,66])]:
  d=read(path)
  for i in ids:
   g,x,m=geom(d,i);print('G',i,len(islands(g,x)),m[:3,3].round(3))
   for j,ix in enumerate(islands(g,x)):
    a=points(g,x,ix);r=np.ptp(a,axis=0)
    if r[1]>2 or i in [21,75,66,2,3,4] or (i==68 and r[2]>.6):print(j,len(ix),*((a.max(0)+a.min(0))*500).round().astype(int),*(r*1000).round().astype(int))
