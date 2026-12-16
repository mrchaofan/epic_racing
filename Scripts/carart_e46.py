"""Blender 5.2, background mode, from project root.
BMW M3 E46 by Márcio Meireles / MMC Works, CC BY 4.0. Attribution and
source URL in References/Vehicles/Credits.md. Modified, not factory CAD.
"""
from pathlib import Path
from math import exp, sin, cos, sqrt, pi, hypot
import sys
import struct
import zlib
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'Scripts'))
from carart_mesh import Mesh, PAINT, NAVY, INK, TIRE, WINDOW, ALLOY, BRIGHT, TAIL, STOP, LAMP, RIM, GOLD

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(ROOT/'References/Vehicles/M3-E46.glb'))
body = Mesh()
# Donor submeshes retained per mounting point, in original import numbering.
parts = {
    'Unibody':{INK:[8,10,71,73,87,89], PAINT:[40]},
    'Doors':{PAINT:[12,46,65,67,69]},
    'FrontBumper':{PAINT:[20,42,44],INK:[22,24,91]},
    'RearBumper':{PAINT:[28]},
    'Bonnet':{PAINT:[26], INK:[59,182,184]},
    'Decklid':{PAINT:[34,51]},
    'Fenders':{PAINT:[30], BRIGHT:[48,49], INK:[240,244], ALLOY:[242,246,248,250]},
    'Sills':{NAVY:[32]},
    'Roof':{PAINT:[36,38]},
    'Grille':{ALLOY:[53], INK:[55,57]},
    'Mirrors':{PAINT:[61], INK:[63]},
    'Glass':{WINDOW:[129,133,137,149],INK:[131,135,139,147]},
    # Both exterior skins are clear glass, including the fog lamps. Retain
    # the donor's concave high beam and fog reflectors, convex low beam and
    # rolled bezels. 169/176 are nested duplicate shells for a glass shader.
    'FrontOptics':{WINDOW:[151,16],INK:[18,154,156,160,173], ALLOY:[158], GOLD:[152,162], BRIGHT:[180]},
    'Projectors':{ALLOY:[14,171], INK:[166], BRIGHT:[168,175], GOLD:[164,178]},
    'RearOptics':{STOP:[256,259,264], BRIGHT:[257,265], LAMP:[260]},
    'Wipers':{INK:[267,269,271,273,276,278,280,282,284,286,289,291,293]},
    'Interior':{INK:[186,188,190,192,194,196,198,200,202,204]},
}

def convert(p):
    # The donor has turned front wheels. Establish datums at the average hub,
    # then use simulated track and new rolling assemblies.
    x = (-p.y-.117)*90.4
    y = -p.x*92.8
    z = p.z*92.0+71.1
    side = 1 if y>=0 else -1
    axle = 136.55 if x>=0 else -136.55
    dx = x-axle
    # New flare blended into both wings and bumper cheeks.
    lateral=max(0.,min(1.,(abs(y)-51)/31))
    y+=side*5.15*lateral*exp(-(dx/52)**2-((z-48)/40)**2)
    span=hypot(dx,max(0,z-33.1))
    if span>1:
        inside=max(0.,min(1.,(abs(y)-27.)/19.))
        reserve=44.5 if abs(y)<74 else 42.8
        # Remap the OEM aperture, preserving panel order and seam radii.
        delta=max(0.,reserve-span+0.23*(span-39))*inside*max(0.,min(1.,(span-17.)/9.))
        x+=delta*dx/span
        z+=delta*max(0,z-33.1)/span
    return Vector((x,y,z))

points=[]; polys=[]
for name, finishes in parts.items():
    for mat, ids in finishes.items():
        for i in ids:
            obj = bpy.data.objects['Object_'+str(i)]
            mesh = obj.data
            if len(mesh.polygons)>3100 and mat in (INK,ALLOY,GOLD,LAMP) and i not in (131,135,139,166):
                mod=obj.modifiers.new('Visible surface LOD','DECIMATE')
                mod.ratio=max(.18,2700./len(mesh.polygons))
                obj=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
                mesh=obj.data
            mw=obj.matrix_world.copy()
            rot=mw.to_3x3().inverted().transposed()
            verts=[convert(mw@v.co) for v in mesh.vertices]
            # Recess the lens assemblies behind the sloped polycarbonate
            # cover, but keep both visible at three-quarter viewing angles.
            if i in (164,166,168,171,173,175):
                for v in verts:
                    v.x+=3.3 if i in (166,168) else 4.8
            if i in (8,10,71,73,87,89):
                # Set the donor floor and inner liner inboard of the swept tire.
                for v in verts:
                    if abs(abs(v.x)-136.55)<56. and v.z<77.:
                        v.y=max(-44.,min(44.,v.y))
            normals=[]
            for v in mesh.vertices:
                n=rot@v.normal
                normals.append((-n.y,-n.x,n.z))
            faces=[tuple(p.vertices) for p in mesh.polygons]
            assert all(len(t)==3 for t in faces)
            body.add(name,mat,verts,normals,faces)
            if mat==PAINT or i in (32,133,256,259):
                start=len(points)
                points.extend(verts)
                polys.extend([(a+start,b+start,c+start) for a,b,c in faces])

skin=BVHTree.FromPolygons(points,polys,all_triangles=True)
def hit(p,d):
    return skin.ray_cast(p,d)[0]
def height(x,y):
    p=hit((x,y,200),(0,0,-1))
    return p.z if p else 0
if '--probe' in sys.argv:
    for x in [-223,-215,-207,-195,-190,-180,103,115,130,155,180,185,195]:
        print('top',x,[round(height(x,y),2) for y in (0,10,20,30,40,45,50,60)])
    for z in range(20,112,4):
        print('rear',z,[round((hit((-300,y,z),(1,0,0)) or Vector()).x,2) for y in (0,12,24,38,44,50,55,60,69,74)])
    for x in (-170,-155,-138,-124,-115,-95,-75,-56,-23,21,50,75,94):
        print('side',x,[round((hit((x,160,z),(0,-1,0)) or Vector()).y,2) for z in range(15,90,5)])

# Fixed blue livery projected by clipping donor panels in 3D. Bevel returns,
# door lines and hood apertures stay intact. The stripe widens as it runs aft.
def ribbon(parts, planes, offset, src=PAINT, color=NAVY, label="Livery"):
    output=[]; normals=[]; faces=[]
    for name in parts:
        verts,indices=body.parts[name][src]
        for i in range(0,len(indices),3):
            poly=[verts[j] for j in indices[i:i+3]]
            for plane in planes:
                clipped=[]
                if len(poly)<3: break
                a=poly[-1]
                va=plane(*a[:3])
                for b in poly:
                    vb=plane(*b[:3])
                    if (va>=0)!=(vb>=0):
                        t=va/(va-vb)
                        clipped.append(tuple(m+(n-m)*t for m,n in zip(a,b)))
                    if vb>=0:clipped.append(b)
                    a,va=b,vb
                poly=clipped
            if len(poly)<3:continue
            start=len(output)
            for x,y,z,nx,ny,nz in poly:
                dx,dy,dz=offset(x,y,z)
                output.append((x+dx,y+dy,z+dz))
                normals.append((nx,ny,nz))
            for j in range(2,len(poly)):
                faces.append((start,start+j-1,start+j))
    body.add(label,color,output,normals,faces)
for lo,hi in [(0.,18.7),(21.8,24.7)]:
    ribbon(['Doors','Unibody','Fenders'],
           [lambda x,y,z:z+0.222*x-34.5-lo, lambda x,y,z:34.5+hi-.26*x-z,
            lambda x,y,z:abs(y)-69,lambda x,y,z:98-x,lambda x,y,z:x+201],
           lambda x,y,z:(0,.175 if y>0 else -.175,0))
for lo,hi in [(-17.,-3.),(.1,3.4)]:
    ribbon(['Bonnet','Roof','Decklid'],
           [lambda x,y,z:y-lo,lambda x,y,z:hi-y,lambda x,y,z:z-78.,lambda x,y,z:x+225.8],
           lambda x,y,z:(0.,0.,.205))
ribbon(['RearBumper','FrontBumper'],[lambda x,y,z:35.5-z],lambda x,y,z:(.16 if x>0 else -.16,0.,-.095))

X,Y,Z=Vector((1,0,0)),Vector((0,1,0)),Vector((0,0,1))
def surface(part,mat,direction,n,m,func):
    points=[]; normals=[]; faces=[]
    for j in range(m+1):
        for i in range(n+1):
            u=i/n; v=j/m
            p=func(u,v)
            du=func(min(u+.001,1.),v)-func(max(u-.001,0.),v)
            dv=func(u,min(v+.001,1.))-func(u,max(v-.001,0.))
            normal=du.cross(dv).normalized()
            ref=direction(p) if callable(direction) else direction
            if normal.dot(ref)<0: normal=-normal
            index=len(points)
            points.append(tuple(p)); normals.append(tuple(normal))
            if i and j:
                faces.append((index-n-2,index-n-1,index))
                faces.append((index-n-2,index-1,index))
    body.add(part,mat,points,normals,faces)

def box(part,mat,center,x,y,z):
    axes=[x,y,z]
    for i in range(3):
        a,b,c=[axes[(i+j)%3] for j in range(3)]
        for s in (-1,1):
            surface(part,mat,s*a,1,1,lambda u,v:center+s*a+b*(2*u-1)+c*(2*v-1))

def pipe(part,mat,origin,axis,rad,cap):
    n=axis.normalized().cross(Z)
    w=axis.normalized().cross(n)
    def ring(u): return (n*cos(2*pi*u)+w*sin(2*pi*u))*rad
    surface(part,mat,lambda p:p-origin,32,1,lambda u,v:origin+axis*v+ring(u))
    surface(part,cap,axis,32,1,lambda u,v:origin+axis+ring(u)*max(.001,v))

# Close the return into the wheelhouse behind each arch. The donor floor
# was narrowed to allow full steering lock, leaving daylight at the sills.
for axle in (-136.55,136.55):
    for side in (-1.,1.):
        surface('Unibody',INK,side*Y,4,2,lambda u,v:
                Vector((axle+83.*(u-.5),side*43.8,15.5+54.*v)))
        for end in (-1.,1.):
            surface('Unibody',INK,-end*X,2,2,lambda u,v:
                    Vector((axle+end*41.5,side*(43.8+39.*u),16.+36.*v)))

for side in (-1.,1.):
    # Original GTR-inspired air extractors following the curved bonnet.
    for i in range(6):
        def vent(u,v):
            x=118.+7.7*i+4.*u+v*6.2
            y=side*(24.+v*25.)
            return Vector((x,y,height(x,y)+.26+.98*u))
        surface('Extractors',INK,Z,3,12,vent)
        surface('Extractors',NAVY,Z,3,12,lambda u,v:vent(.69+.31*u,v)+.16*Z)
        surface('Extractors',INK,X,2,12,lambda u,v:vent(1.,v)-1.47*u*Z)
    # Side exit outlets and skirt blades.
    box('SillBlade',INK,Vector((0.,side*83.,15.8)),96.*X,8.*Y,1.35*Z)
    box('SillBlade',NAVY,Vector((-62.,side*85.,20.)),31.*X,4.*Y,3.85*Z)
    for x in (-83.,-72.):
        pipe('SideExit',ALLOY,Vector((x,side*77.,19.8)),side*16.2*Y,4.9,BRIGHT)
        pipe('SideExit',INK,Vector((x,side*92.7,19.8)),side*.8*Y,4.11,INK)
    # Uprights located from measured deck heights. Wing uses a dedicated component.
    center=Vector((-205.,side*49.,height(-205.,side*49.)))
    box('GT_Wing',INK,center+Z*1.2,10.*X+1.5*Z,3.8*Y,1.65*Z)
    box('GT_Wing',ALLOY,center+Z*14.2-X*3.2,5.3*X+Z,1.05*Y,Z*13.8-X*3.5)
    box('GT_Wing',INK,center+Z*14.2-X*4.,1.7*X+Z,1.3*Y,Z*13.8-X*3.5)
    for z in [7,12,17,22]:
        pipe('GT_Wing',INK,center+Z*z-X*(z*.25),1.56*side*Y,1.21,INK)
    box('GT_Wing',INK,Vector((-209.,side*92.,134.)),17.4*X-Z*2,1.04*Y,6.7*Z+.94*X)
    for d in (-4.,.8,5.6):
        box('GT_Wing',BRIGHT,Vector((-209.+d,side*93.14,134.)),1.38*X,.16*Y,3.82*Z-2.1*X)

def wing(u,v,d):
    y=u*2.-1.
    return Vector((-224.+v*29.+2.*y*y,y*92.,131.+2.*y*y+4.2*(1.-v)**2-v+d*(1.3+2.4*sin(pi*v))))
for s in (-1.,1.):
    surface('GT_Wing',NAVY if s>0 else INK,Z*s,36,16,lambda u,v:wing(u,v,s*.5))
    surface('GT_Wing',BRIGHT if s<0 else INK,X*s,36,1,lambda u,v:wing(u,1. if s>0 else 0.,v-.5))

# Independent lower diffuser bridges the previous rear exhaust openings.
box('Diffuser',INK,Vector((-215.,0.,23.6)),11.5*X-4.*Z,65.*Y,7.85*Z)
for k in range(-3,4):
    box('Diffuser',INK,Vector((-216.,k*17.,18.4)),11.*X-4.*Z,.89*Y,7.25*Z)
for s in (-1.,1.):
    box('Diffuser',TAIL,Vector((-231.,s*52.,47.)),1.25*X,7.*Y+s*1.36*X,1.36*Z)

def splitter(u,v):
    y=2*u-1
    return Vector((214.-23.*y**4-v*17.,y*86.,14.+.25*y*y))
surface('AirDam',INK,Z,42,2,splitter)
surface('AirDam',INK,X,42,1,lambda u,v:splitter(u,0)-Z*v*3.)
# The frontal kidney insert and rear lid are badged with JD's original two slashes.
for x,z,s in [(-226.8,94.,-1.)]:
    pipe('Badges',BRIGHT,Vector((x,0,z)),X*s,4.34,BRIGHT)
    pipe('Badges',INK,Vector((x,0,z)),X*s*1.22,3.94,INK)
    for y in (-.94,.94):
        box('Badges',BRIGHT,Vector((x+s*1.39,y,z)),X*.18,Y*.49,Z*2.3-Y*.88)
box('Registration',INK,Vector((-226.5,0.,78.1)),1.49*X,26.*Y,7.53*Z)
box('Registration',BRIGHT,Vector((-228.05,0.,78.1)),.13*X,25.25*Y,6.92*Z)
box('Registration',NAVY,Vector((-228.23,0.,78.1)),.12*X,24.7*Y,6.41*Z)
for i,glyph in enumerate(('001111000100001000011000101110','111101000110001100011000111110','000000000011111000000000000000','100101001010010111110001000010','011101000011110100011000101110')):
    for j,pixel in enumerate(glyph):
        if pixel=='1':
            box('Registration',BRIGHT,Vector((-228.45,(i-2)*8.5+(j%5-2)*1.35,82.-j//5*1.55)),X*.13,Y*.71,Z*.79)

# Narrow heater traces follow the actual rear window surface. The lamp
# optics now use the original curved surfaces with projected texture maps.
for j in range(10):
    h=108.7+j*2.48
    ribbon(['Glass'],[lambda x,y,z:z-h,lambda x,y,z:h+.076-z,lambda x,y,z:-104.-x,
                      lambda x,y,z:54.-abs(y)],lambda x,y,z:(-.12,0.,.18),WINDOW,ALLOY,'Defroster')
for side in (-1.,1.):
    surface('MirrorGlass',WINDOW,-X,36,2,lambda u,v:Vector((35.6,side*89.55,98.75))+
            ((Y*side-X*.128)*cos(2*pi*u)*6.8+Z*sin(2*pi*u)*4.72)*max(v,.001))
# The textured roundel is installed on the bonnet in FCarArt, with no
# secondary placeholder badge protruding from beneath its edge.
target=Path(sys.argv[-1]) if '--' in sys.argv else ROOT/'Content/Art/Car0.jdmesh'
body.write(target)

# Reuse the unsteered donor wheel. The source's rear rotor centre was offset
# from the rim by ~6 mm, which is apparent as wobble once these parts spin.
wheel = Mesh()
for i,part,mat in [(230,'Rim',RIM),(223,'Rotor',ALLOY),(224,'Rotor',BRIGHT),
                   (226,'Rotor',INK),(228,'Rotor',INK),(236,'Caliper',GOLD)]:
    obj=bpy.data.objects['Object_'+str(i)]
    matrix=obj.matrix_world.copy()
    rot=matrix.to_3x3().inverted().transposed()
    mesh=obj.data
    raw=[matrix@v.co for v in mesh.vertices]
    if i in (230,223):
        cy,cz=[(min(axis)+max(axis))*.5 for axis in zip(*(p.yz for p in raw))]
    if i==230:
        cx=(min(p.x for p in raw)+max(p.x for p in raw))*.5
    scale=84.1 if i==230 else 85.6
    depth=0. if i==230 else 1.4
    vertices=[(-(p.y-cy)*scale, -(p.x-cx)*90.9+depth, (p.z-cz)*scale) for p in raw]
    normals=[]
    for v in mesh.vertices:
        n=rot@v.normal
        normals.append((-n.y/scale,-n.x/90.9,n.z/scale))
    assert max(abs(y) for x,y,z in vertices) <= 13.6
    assert max(hypot(x,z) for x,y,z in vertices) < 25.1
    wheel.add(part,mat,vertices,normals,[tuple(p.vertices) for p in mesh.polygons])
wheel.write(target.with_name('E46Wheel.jdmesh'))

# Baked local self-occlusion, independent of parked orientation or time of day.
# The transferable JD01 mesh format remains unchanged. Tie the optional byte
# stream to this exact export so older or third-party bodywork works unchanged.
sections=[(name,m,v,idx) for name,part in body.parts.items() for m,(v,idx) in part.items() if idx]
verts=[]; faces=[]
for name,m,v,idx in sections:
    if m==WINDOW or name in ('Livery','Defroster','GT_Wing'): continue
    offset=len(verts)
    verts.extend(row[:3] for row in v)
    faces.extend((idx[i]+offset,idx[i+1]+offset,idx[i+2]+offset) for i in range(0,len(idx),3))
tree=BVHTree.FromPolygons(verts,faces,all_triangles=True)
samples=[]
for i in range(24):
    z=sqrt((i+.5)/24)
    theta=i*pi*(3-sqrt(5))
    radius=sqrt(1-z*z)
    samples.append((cos(theta)*radius,sin(theta)*radius,z))
def occlusion(row):
    p=Vector(row[:3]); n=Vector(row[3:])
    if n.length_squared<.5:return 255
    x=n.orthogonal().normalized()
    y=n.cross(x)
    p+=n*.135
    attenuation=0.
    for u,v,w in samples:
        distance=tree.ray_cast(p,x*u+y*v+n*w,21.)[3]
        if distance is not None:
            attenuation+=1/(1+distance*.138)
    return round(255*(1.-.72*attenuation/len(samples)))
with target.with_suffix('.jdao').open('wb') as buf:
    buf.write(struct.pack('<4sI',b'AO01',zlib.crc32(target.read_bytes())))
    for name,m,v,idx in sections:
        if m in (PAINT,NAVY) and name!='GT_Wing':
            buf.write(bytes(map(occlusion,v)))
        else:buf.write(bytes([255])*len(v))
print('Wrote E46 local occlusion',target.with_suffix('.jdao'))
