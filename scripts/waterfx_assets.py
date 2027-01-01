"""Offline conversion of the user-authorized hand attachment. No game files required."""
import hashlib, json, shutil, struct, subprocess, sys
from pathlib import Path
from PIL import Image
import numpy as np
sys.dont_write_bytecode=True
source, scout, dragon, out=map(Path,sys.argv[1:])
sys.path.insert(0,str(dragon))
from gtaLib import dff
out.mkdir(exist_ok=True,parents=True)
model=source/'Modelo Linea Piton'/'lsfd_hose_ribbed.dff'
txd=model.with_suffix('.txd')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(model)=='2cd3ad3b3cc51b254810801c86c287a229b1a20430e525a8c5e92a0b6d155f21'
assert sha(txd)=='95bc998b3053a6a176628e580335a54ae1454a8faf3d993ed331b96bfee77589'
doc=dff.dff()
doc.load_file(str(model))
g=doc.clumps[0].geometry_list[0]
# Right hand HAnim basis. Check the forward bore against the supplied mesh.
mouth=np.array([.24095780,.07916281,.15479086])
axis=np.array([.75880384,.55485731,.34110132])
local=np.asarray(g.vertices)-mouth
offset=local@axis
rim=local[abs(offset)<.00001]
print('Vertices',len(local),'triangles',len(g.triangles),'bounds',local.min(0)+mouth,local.max(0)+mouth)
print('Rim',len(rim), 'radii',np.unique(np.linalg.norm(rim,axis=1).round(5)), 'front',max(offset))
assert len(rim)>=8 and max(offset)<.001
read="""import {pathToFileURL} from 'node:url';import fs from 'node:fs';
const {TXDReader}=await import(pathToFileURL(process.argv[1]));
const b=fs.readFileSync(process.argv[2]);
for(const t of new TXDReader().parse(b.buffer.slice(b.byteOffset,b.byteOffset+b.length)).textures)
 console.log(JSON.stringify([t.name,t.width,t.height,Buffer.from(t.imageData).toString('base64')]))
"""
import base64
textures={}
for line in subprocess.check_output(['node','--input-type=module','-e',read,str(scout/'shared/TXDReader.js'),str(txd)]).splitlines():
    if not line.startswith(b'['):continue
    key,w,h,data=json.loads(line)
    textures[key.lower()]=Image.frombytes('RGBA',(w,h),base64.b64decode(data))
with (out/'nozzle.wfx').open('wb') as f:
    f.write(struct.pack('<4s6fI',b'WFX1',*mouth,*axis,len(g.materials)))
    for i,m in enumerate(g.materials):
        tex=textures[m.textures[0].name.lower()]
        tris=[t for t in g.triangles if t.material==i]
        print(i,m.textures[0].name,tex.size,len(tris))
        f.write(struct.pack('<III',*tex.size,3*len(tris)))
        f.write(tex.tobytes('raw','BGRA'))
        for tr in tris:
            for k in [tr.a,tr.b,tr.c]:
                f.write(struct.pack('<8f',*g.vertices[k],*g.normals[k],*g.uv_layers[0][k]))
info=json.loads((source/'asset_manifest.json').read_text(encoding='utf8'))
for item in info['assets']:
    path=source/item['path']
    if path.suffix not in ['.dds','.json']:continue
    if not (item['path'].startswith(('Textures/DDS/','Flipbooks/Metadata/','Flipbooks/Atlases/'))):continue
    assert sha(path)==item['sha256']
    shutil.copyfile(path,out/path.name)
assert len(list(out.glob('*.dds')))==11
