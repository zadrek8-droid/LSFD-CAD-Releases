from rig import *
def world(d,i):
 b=d.frame_list[i];m=np.eye(4);m[:3,:3]=np.array(b.rotation_matrix).T;m[:3,3]=b.position
 return world(d,b.parent)@m if b.parent>=0 else m
def info(n):
 d=read(n)
 for a in d.atomic_list:
  g=d.geometry_list[a.geometry];b=d.frame_list[a.frame];m=world(d,a.frame)
  if not g.vertices:continue
  v=np.array(g.vertices)@m[:3,:3].T+m[:3,3]
  print(a.geometry,b.name,d.frame_list[b.parent].name,len(v),v.min(0).round(2),v.max(0).round(2))
if __name__=='__main__':info('orig7.dff');info('orig5.dff')
