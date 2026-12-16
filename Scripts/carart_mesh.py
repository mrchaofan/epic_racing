"""Write little-endian JingDrive geometry from authored, centimetre-space vertices."""
from collections import defaultdict
from pathlib import Path
from array import array
import math
import struct
import sys

PAINT, NAVY, INK, TIRE, WINDOW, ALLOY, BRIGHT, TAIL, STOP, LAMP, RED, BLUE, RIM, GOLD = range(14)

class Mesh:
    def __init__(self):
        # Each component has at most one section per material.
        self.parts = defaultdict(lambda: defaultdict(lambda: ([], [])))

    def add(self, name, material, points, normals, faces):
        """points, normals are lists of transformed xyz triples. faces contain 0-based triangle indices."""
        assert 0 <= material < 14 and 0 < len(name.encode('ascii')) <= 31
        assert len(points) == len(normals)
        vertices, indices = self.parts[name][material]
        offset = len(vertices)
        for (x, y, z), (nx, ny, nz) in zip(points, normals):
            length = math.sqrt(nx*nx + ny*ny + nz*nz) or 1.
            vertices.append((x,y,z,nx/length,ny/length,nz/length))
        for i,j,k in faces:
            # UE rasterizes clockwise fronts. Always infer the sign after axis remapping.
            x,y,z,nx,ny,nz = vertices[i+offset]
            a,b,c,dx,dy,dz = vertices[j+offset]
            d,e,f,ex,ey,ez = vertices[k+offset]
            a-=x; b-=y; c-=z; d-=x; e-=y; f-=z
            dot = ((b*f-c*e)*(nx+dx+ex) + (c*d-a*f)*(ny+dy+ey) + (a*e-b*d)*(nz+dz+ez))
            if dot > 0: j,k=k,j
            indices.extend((offset+i,offset+j,offset+k))

    def write(self, path):
        assert sys.byteorder == 'little'
        path = Path(path)
        path.parent.mkdir(exist_ok=True, parents=True)
        sections = [(name, m, v, i) for name,part in self.parts.items() for m,(v,i) in part.items() if i]
        assert 0 < len(sections) <= 256
        with path.open('wb') as out:
            out.write(struct.pack('<4sI',b'JD01',len(sections)))
            for name, m, vertices, indices in sections:
                assert len(vertices) <= 1000000 and len(indices) <= 3000000
                assert min(indices) >= 0 and max(indices) < len(vertices)
                out.write(struct.pack('<32sIII',name.encode('ascii'),m,len(vertices),len(indices)))
                arr=array('f',(n for vertex in vertices for n in vertex))
                assert all(map(math.isfinite,arr))
                arr.tofile(out)
                array('I',indices).tofile(out)
        print(path, len(sections), 'sections',sum(len(i)//3 for _,_,_,i in sections),
              'triangles', path.stat().st_size, 'bytes')
