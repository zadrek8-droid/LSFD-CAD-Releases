from base import *
from rw import *
from copy import deepcopy
import json
def native(data):
 return {chunks(c[2])[0][2][8:40].split(b'\0')[0].decode('latin1').lower():c for c in chunks(chunks(data)[0][2]) if c[0]==21}
def merge(original,donor,additions):
 k,w,b=chunks(original)[0];s=chunks(b);dest=native(original);src=native(donor)
 for name,alias in additions.items():
  assert alias not in dest and len(alias)<32
  t=chunks(src[name][2]);a,b,h=t[0];t[0]=a,b,h[:8]+alias.encode().ljust(32,b'\0')+h[40:]
  s.insert(-1,(21,w,join(t)))
 k1,w1,h=s[0];s[0]=k1,w1,struct.pack('<H',struct.unpack_from('<H',h)[0]+len(additions))+h[2:]
 out=pack(k,w,join(s));assert set(native(out))==set(dest)|set(additions.values())
 return out
class Rig:
 def __init__(self,file):
  self.d=read(file);self.root=chunks(Path(file).read_bytes());self.k,self.w,b=self.root[0];self.s=chunks(b)
  dff.Sections.library_id=self.w
  self.fr=chunks(self.s[1][2]);self.ge=chunks(self.s[2][2]);self.nodes=[];self.at=[]
 def add(self,name,parent,pos,g,rotation=None):
  d=self.d;b=deepcopy(d.frame_list[0]);b.name=name;b.parent=parent;b.position=dff.Vector(*map(float,pos))
  b.rotation_matrix=dff.Matrix(*(dff.Vector(*r) for r in (np.eye(3) if rotation is None else rotation)))
  b.bone_data=b.user_data=b.animation_data=None;b.creation_flags=0
  idx=len(d.frame_list);d.frame_list.append(b);self.nodes.append(b)
  a=dff.Atomic();a.frame=idx;a.flags=4;a.unk=0;a.geometry=len(d.geometry_list);a.extensions={}
  d.geometry_list.append(g);self.ge+=chunks(g.to_mem());self.at+=chunks(d.write_atomic(a))
  return idx
 def save(self,file):
  s=self.s;w=self.w
  def bump(c,n):return c[0],c[1],struct.pack('<I',struct.unpack_from('<I',c[2])[0]+n)+c[2][4:]
  s[0]=bump(s[0],len(self.at));fr=self.fr
  a,b,h=bump(fr[0],len(self.nodes));fr[0]=a,b,h+b''.join(o.header_to_mem() for o in self.nodes)
  for o in self.nodes:fr+=chunks(o.extensions_to_mem())
  s[1]=14,w,join(fr);self.ge[0]=bump(self.ge[0],len(self.at));s[2]=26,w,join(self.ge)
  i=max(j for j,c in enumerate(s) if c[0]==20)+1;s[i:i]=self.at
  self.root[0]=self.k,w,join(s);Path(file).write_bytes(join(self.root))
  d=read(file);assert len(d.frame_list)==len(self.d.frame_list) and len(d.atomic_list)==len(self.d.atomic_list)+len(self.at)
  for b in self.nodes:assert any(x.name==b.name and x.parent==b.parent and np.allclose(x.position,b.position) for x in d.frame_list)
def sphere(g):
 a=np.array(g.vertices);c=(a.min(0)+a.max(0))/2;g.bounding_sphere=dff.Sphere(*c,max(np.linalg.norm(a-c,axis=1)))
