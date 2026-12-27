import json,numpy as np,collections
v,f,uv=json.load(open('mesh.json'));v=np.array(v);f=np.array(f)
def components():
 seen={};par=[seen.setdefault(tuple(a),i) for i,a in enumerate(v.round(5))]
 def root(i):
  while par[i]!=i:i=par[i]
  return i
 for a,b,c,m in f:
  par[root(b)]=root(a);par[root(c)]=root(a)
 groups=collections.defaultdict(list)
 for i,(a,b,c,m) in enumerate(f):groups[root(a)].append(i)
 return list(groups.values())
groups=components()
if __name__=='__main__':
 print(len(groups))
 for i,ix in enumerate(groups):
  a=v[f[ix,:3].flatten()];l=a.min(0);h=a.max(0)
  print(i,len(ix),''.join(map(str,sorted(set(f[ix,3])))),*(np.r_[(l+h)*500,(h-l)*1000].round().astype(int)))
