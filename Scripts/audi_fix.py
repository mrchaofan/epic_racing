"""Rebuild the licensed R8, preserving hard edges and separate lamp internals.

Run with python3 + numpy, or Blender's --python Scripts/audi_fix.py.
The source GLB and attribution are in References/Vehicles.
"""
from collections import defaultdict
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from carart_mesh import Mesh, PAINT, INK, WINDOW, ALLOY, BRIGHT, TAIL, STOP, LAMP, GOLD
from fleet_clearance import fit_wells

ROOT = Path(__file__).resolve().parents[1]
DIGEST = 'e20f1ae7858a7ec068a4ffb981e88499259bf96fc9d7af3fd68c8561a5775668'


def data():
    """The two source axis conversions cancel. Read the original glTF corner
    streams directly, independent of Blender's changing split/weld options.
    This recipe is for one specific GLB, not a general glTF loader.
    """
    s = (ROOT/'References/Vehicles/R8.glb').read_bytes()
    if hashlib.sha256(s).hexdigest() != DIGEST:
        raise ValueError('Source R8 changed. Revalidate the UV chart and lamp map.')
    size = struct.unpack_from('<I', s, 12)[0]
    gltf = json.loads(s[20:20+size])
    def stream(i):
        a = gltf['accessors'][i]
        view = gltf['bufferViews'][a['bufferView']]
        dtype = '<u4' if a['type']=='SCALAR' else '<f4'
        offset = 28 + size + view.get('byteOffset',0) + a.get('byteOffset',0)
        count = a['count'] * (view.get('byteStride',4)//4)
        return np.frombuffer(s, dtype=dtype, offset=offset, count=count).reshape(-1,view.get('byteStride',12)//4)
    for k in (0,5):  # Body1, TrimAndWheels. Do not include the display ground.
        scale = np.array([265/10.854, -24.4, 24.1])
        offset = np.array([.395*scale[0], 0, 34.4 - 1.386*scale[2]])
        p = stream(k)[:,[2,0,1]] * scale + offset
        n = stream(k+1)[:,[2,0,1]] / scale
        n /= np.linalg.norm(n,axis=1,keepdims=True)
        yield p,n,stream(k+3),stream(k+4)


def islands(p,uv,faces):
    """Preserve chart boundaries on the shell, split trim by welded connectivity.
    Use the original vertex IDs only for tie-breaking via traversal order.
    """
    rows = p if uv is None else np.concatenate([p,uv],axis=1)
    coords = list(map(tuple,np.round(rows,4).tolist()))
    index = {}
    parent = list(range(len(faces)))
    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for i,face in enumerate(faces):
        for j in face:
            parent[find(i)] = find(index.setdefault(coords[j],i))
    bins = defaultdict(list)
    for i in range(len(faces)):
        bins[find(i)].append(i)
    return sorted(bins.values(),key=lambda x:-len(x))


def level(p,n):
    # The source pose includes steering and roll. The mirror housings differ
    # in height by about 2.5 cm even though the axle centres are level.
    # Undo the body roll about the centreline before fitting *level* wheels.
    a = math.atan(.01355)
    c,s = math.cos(a), math.sin(a)
    for values,centre in ((p,70),(n,0)):
        y = values[:,1].copy()
        z = values[:,2] - centre
        values[:,1] = y*c + z*s
        values[:,2] = z*c - y*s + centre


def body_slot(i):
    if i in (0,12,13,20,34,46,47,49,52): return 'Shell',PAINT
    if i in (1,2): return 'Mirrors',PAINT
    if i in (14,16,31,32,83,85): return 'Glass',WINDOW
    if i in (3,4,5,64,65): return 'GT_Wing',INK
    if i in (21,22,62,63): return 'Side_Blades',WINDOW
    if i in (42,43): return 'Mirrors',BRIGHT
    if i in (29,30): return 'Repeaters',GOLD
    if i in (54,57): return 'Exhaust',ALLOY
    if i in (86,87): return 'Handles',ALLOY
    if i in (70,71): return 'Registration',INK  # Original backing for UE plates.
    if i in (38,39,40,41): return 'Lamp_Bezels',INK
    return 'Trim',INK


def trim_slots(i,fs):
    # Wheels, discs, calipers already animate in UE. The display model also
    # carries four alpha=.169 transparent lamp covers that would turn opaque
    # in this coating shader and completely occlude the actual LEDs.
    if 3<=i<=10 or 17<=i<=24 or i in (46,47,58,59):
        return
    if i in (25,26,48,49): yield 'Taillights',STOP,fs
    elif i in (27,28): yield 'Taillights',TAIL,fs
    elif 32<=i<=39: yield 'Emblems',BRIGHT,fs
    elif i in (29,30) or 40<=i<=45:
        # In each lamp's local triangle order the projection lens precedes
        # the collar. Boundaries measured from the source emissive atlas.
        split = 128 if i<40 else 32
        yield 'Headlights',LAMP,fs[:split]
        yield 'Headlights',ALLOY,fs[split:]
    elif i in (50,51):
        yield 'Headlights',LAMP,fs[:16]+fs[32:34]
        yield 'Headlights',INK,fs[16:32]+fs[34:]
    elif i in (52,53): yield 'Headlights',GOLD,fs
    elif i in (54,55): yield 'Headlights',ALLOY,fs
    elif i==31: yield 'Floor',INK,fs
    else: yield 'Grilles',INK,fs


def subdivide(p,n,f):
    """One cubic Hermite midpoint per shared smooth edge. Keep hard creases
    straight. Coincident split vertices share the same *position* but can
    retain different normals on opposite sides of a panel boundary.
    """
    count = len(f)
    all_edges = np.sort(np.vstack([f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]]),axis=1)
    edges,rev = np.unique(all_edges,axis=0,return_inverse=True)
    a,b = edges.T
    d = p[b] - p[a]
    def dot(a,b):
        return np.sum(a*b,axis=1,keepdims=True)
    dn = (dot(d,n[b])*n[b] - dot(d,n[a])*n[a]) * .125
    dn *= (dot(n[a],n[b])>.79) & (dot(dn,dn)<.81)
    # Edges with multiple normals or a non-manifold boundary must not
    # peel open as the adjacent panels gain extra silhouette resolution.
    _,weld = np.unique(np.round(p,3),axis=0,return_inverse=True)
    _,pair = np.unique(np.sort(weld.ravel()[edges],axis=1),axis=0,return_inverse=True)
    pair = pair.ravel()
    dn[np.bincount(pair)[pair]>1] = 0.
    npair = n[a]+n[b]
    mask = np.linalg.norm(npair,axis=1)<1e-5
    npair[mask] = n[a[mask]]
    npair /= np.linalg.norm(npair,axis=1,keepdims=True)
    ab,bc,ca = rev.reshape(3,count) + len(p)
    a,b,c = f.T
    updated = np.stack([a,ab,ca,ab,b,bc,ca,bc,c,ab,bc,ca],axis=1).reshape(-1,3)
    return np.vstack((p,(p[edges[:,0]]+p[edges[:,1]])*.5+dn)),np.vstack((n,npair)),updated


def rail(body,points,axis,radius,finish=INK,part='Panel_Gaps'):
    """Sweep a small rounded moulding or recessed shadow line along a path."""
    points = np.asarray(points)
    if len(points)<2:
        return
    tangent = np.gradient(points,axis=0)
    across = np.cross(tangent,axis)
    up = np.cross(across,tangent)
    for x in (across,up):
        x /= np.maximum(1.e-8,np.linalg.norm(x,axis=1,keepdims=True))
    seg = 6
    angles = np.arange(seg)*math.tau/seg
    normals = across[:,None,:]*np.cos(angles)[None,:,None]+up[:,None,:]*np.sin(angles)[None,:,None]
    vertices = points[:,None,:] + radius*normals
    faces = []
    for row in range(0,(len(points)-1)*seg,seg):
        for i in range(seg):
            a,b = row+i,row+(i+1)%seg
            faces.extend([(a,b,a+seg),(b,a+seg,b+seg)])
    body.add(part,finish,vertices.reshape(-1,3).tolist(),normals.reshape(-1,3).tolist(),faces)


def project(body,layer,finish,path,axis,side=1):
    """Sample the visible surface along vertical or lateral rays in cm."""
    points,indices = body.parts[layer][finish]
    faces = np.array(points)[:,:3][np.asarray(indices).reshape(-1,3)]
    faces = faces[:,:,[0,3-axis,axis]]
    faces[:,:,2] *= side
    a,b,c = faces.transpose(1,0,2)
    dx,dy,dz = (b-a).T
    ex,ey,ez = (c-a).T
    det = dx*ey-dy*ex
    det[np.abs(det)<1.e-8] = np.inf
    xmin = faces[:,:,0].min(axis=1)
    xmax = faces[:,:,0].max(axis=1)
    ymin = faces[:,:,1].min(axis=1)
    ymax = faces[:,:,1].max(axis=1)
    sampled = []
    for i in range(1,len(path)):
        start,end = np.array(path[i-1]),np.array(path[i])
        steps = int(math.ceil(np.linalg.norm(end-start)/.85))
        for x,y in np.linspace(start,end,steps+1)[int(i>1):]:
            near = np.where((xmin<=x)&(xmax>=x)&(ymin<=y)&(ymax>=y)&np.isfinite(det))[0]
            rx,ry = x-a[near,0],y-a[near,1]
            s = (rx*ey[near]-ry*ex[near])/det[near]
            t = (ry*dx[near]-rx*dy[near])/det[near]
            z = (a[near,2]+s*dz[near]+t*ez[near])[(s>=0)&(t>=0)&(s+t<=1)]
            if len(z) and z.max()>0:
                sampled.append([x,y,z.max()] if axis==2 else [x,side*z.max(),y])
    return np.asarray(sampled)


def cap(body):
    """Recessed fuel filler, brushed lip and six fasteners on the right blade."""
    normal = np.array([-.085,1.,.708])
    normal /= np.linalg.norm(normal)
    vertical = np.cross([1,0,0],normal)
    vertical /= np.linalg.norm(vertical)
    tangent = np.cross(normal,vertical)
    hub = np.array([-65.,72.44,96.4])
    def ring(center,inner,outer,h1,h2,finish,segments=48):
        theta = np.linspace(0,math.tau,segments+1)[:,None]
        radial = np.cos(theta)*tangent + np.sin(theta)*vertical
        v = np.vstack((center+normal*h1+inner*radial,center+normal*h2+outer*radial))
        normals = (outer-inner)*normal-(h2-h1)*radial
        faces = []
        for i in range(segments):
            j = i+segments+1
            faces.extend(((i,i+1,j),(i+1,j,j+1)))
        body.add('Fuel_Filler',finish,v.tolist(),np.vstack((normals,normals)).tolist(),faces)
    ring(hub,.001,4.2,.36,.36,ALLOY)
    ring(hub,4.2,4.65,.36,.4,INK)
    ring(hub,4.65,4.93,.4,.56,BRIGHT)
    ring(hub,4.93,6.,.56,.56,ALLOY)
    ring(hub,6.,6.4,.56,.17,BRIGHT)
    ring(hub,6.4,6.55,.17,-1.4,INK)
    for theta in np.arange(6)*math.tau/6.:
        ring(hub+5.5*(math.cos(theta)*tangent+math.sin(theta)*vertical),.001,.24,.59,.59,INK,8)


def backing(body):
    """Restore the source two-sided glass and close the radiator cavities."""
    vertices,indices = body.parts['Glass'][WINDOW]
    p = np.array(vertices)
    back = np.asarray(indices).reshape(-1,3)[:,::-1]
    body.add('Trim',INK,(p[:,:3]-.12*p[:,3:]).tolist(),(-p[:,3:]).tolist(),back.tolist())
    def shield(a,b,c,d,normal):
        body.add('Trim',INK,[a,b,c,d],[normal]*4,[(0,1,2),(1,2,3)])
    # The source has no dashboard or engine. Recess the cowl and engine
    # covers beneath the window rebates to stop grazing views of the road.
    shield((81,-73,76),(81,73,76),(148,-73,76),(148,73,76),(0,0,1))
    shield((-164,-55,87),(-164,55,87),(-53,-55,107),(-53,55,107),(-.18,0,1))
    shield((212,-47,20),(212,47,20),(212,-47,58),(212,47,58),(1,0,0))
    for s in (-1,1):
        shield((-193,34*s,50),(-178,81*s,50),(-193,34*s,70),(-178,81*s,70),(-1,.32*s,0))
        shield((205,49*s,23),(181,80*s,23),(205,49*s,52),(181,80*s,52),(1,.77*s,0))
        # Four fine, stepped vanes following the original intake rake.
        for z in (32.,36.5,41.,45.5):
            y0 = 54.+(z-32.)*.17
            y1 = 80.+(z-32.)*.14
            x0 = 213.-(z-32.)*.1
            x1 = 191.-(z-32.)*.18
            corners = [(x0,y0*s,z),(x1,y1*s,z),(x0-5,y0*s,z+.69),(x1-5,y1*s,z+.69)]
            body.add('Side_Blades',WINDOW,corners,[(.14,.115*s,1)]*4,[(0,1,2),(1,2,3)])
            rail(body,corners[:2],(0,0,1),.22,WINDOW,'Side_Blades')


def details(body):
    top = (0,0,1)
    cap(body)
    backing(body)
    # Third stop light just under the rear glazing perimeter.
    brake = project(body,'Glass',WINDOW,[(-62,-20),(-63,0),(-62,20)],2)
    rail(body,brake,top,.63,TAIL,'Taillights')
    brake[:,2] += .46
    rail(body,brake,top,.35,STOP,'Taillights')
    # Door returns and lower swage line. The handle pocket is already in the
    # original topology. Avoid drawing a second line over the carbon blade.
    for side in (-1,1):
        outer = (0,side,0)
        for line in (
            [(77.2,84.5),(81,84.3),(83,83.9),(84.7,80),(86,73),(86,61),(85,45),(83,34),(81,30.5),
             (77,28.5),(68,28),(45,28),(10,28.2),(-17,28.7),(-24.6,30.52)],
            [(-24,87.8),(-25.6,83.5),(-30,79),(-35,76),(-38.3,75.16)],
        ):
            rail(body,project(body,'Shell',PAINT,line,1,side),outer,.24)
        hood = [(217.3,42.1),(195,50),(170,55.5),(146,59.8),(119.5,61.5)]
        rail(body,project(body,'Shell',PAINT,[(x,y*side) for x,y in hood],2),top,.21)
    # Thin windshield seals and the original curved quarter-glass contour.
    vertices,indices = body.parts['Glass'][WINDOW]
    p = np.asarray(vertices)[:,:3]
    f = np.asarray(indices).reshape(-1,3)
    key = np.round(p,3)
    _,ids,weld = np.unique(key,axis=0,return_index=True,return_inverse=True)
    sides = np.vstack((f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]))
    edges,count = np.unique(np.sort(weld.ravel()[sides],axis=1),axis=0,return_counts=True)
    for a,b in p[ids[edges[count==1]]]:
        lateral = max(a[0],b[0])<75 and min(a[0],b[0])>-49
        rail(body,[a,b],(0,1,0) if lateral else top,.46,INK,'Glass_Seals')
    # Wipers follow the windshield crown. One rubber blade and one offset arm.
    for line in ([(113,-58),(121,-42),(126,-20),(127,0)],
                 [(125,4),(122,24),(118,39),(111,56)]):
        blade = project(body,'Glass',WINDOW,line,2)
        blade[:,2] += .33
        rail(body,blade,top,.46,INK,'Wipers')
        arm = blade[:len(blade)//2].copy()
        arm[:,0] += np.linspace(3.,0.,len(arm))
        arm[:,2] += .6
        rail(body,arm,top,.36,INK,'Wipers')


def export():
    body = Mesh()
    for k,(p,n,uv,faces) in enumerate(data()):
        parts = islands(p,uv if k==0 else None,faces)
        assert len(parts) == (108,60)[k]
        level(p,n)
        sectors = defaultdict(list)
        for i,fs in enumerate(parts):
            if k==0:
                sectors[body_slot(i)].extend(fs)
            else:
                for name,finish,indices in trim_slots(i,fs):
                    sectors[(name,finish)].extend(indices)
        if k==0:
            p,n,faces = subdivide(p,n,faces)
        for (name,finish),indices in sectors.items():
            if k==0:
                indices = (np.array(indices)[:,None]*4+np.arange(4)).ravel()
            ids,local = np.unique(faces[indices].ravel(),return_inverse=True)
            body.add(name,finish,p[ids].tolist(),n[ids].tolist(),local.reshape(-1,3).tolist())
    details(body)
    fit_wells(body,8,265.,34.4)
    path = ROOT/'Content/Art/Car8.jdmesh'
    temp = path.with_suffix('.writing')
    body.write(temp)
    temp.replace(path)


if __name__=='__main__':
    export()
