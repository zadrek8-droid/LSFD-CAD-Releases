from gtaLib import dff
import numpy as np
def read(n):
 d=dff.dff();d.load_file(n);return d.clumps[0]
def names(g):return [m.textures[0].name if m.textures else '-' for m in g.materials]
if __name__=='__main__':
 d=read('orig.dff')
 for i,g in enumerate(d.geometry_list):
  if len(g.vertices)>500 or any('pump' in n for n in names(g)):print(i,len(g.vertices),','.join(names(g))[:140])
