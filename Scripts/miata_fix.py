"""Blender background export of Lexyc16's open NA. See References/Vehicles/Credits.md.
Coordinates are centimetres at the axle midpoint. Never edit the archived source.
"""
from pathlib import Path
import sys, hashlib
import bpy
from mathutils import Vector as V, Matrix
from math import pi, sin, cos, sqrt
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Scripts'))
from carart_mesh import Mesh, PAINT, NAVY, INK, TIRE, WINDOW, ALLOY, BRIGHT, TAIL, STOP, LAMP, GOLD
from fleet_clearance import fit_wells
from export_fleet import islands

X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
TAU=2*pi
def group(obj,mat,b):
    x,y,z,a,d,h=b
    if obj.startswith('Circle.'):return None
    if obj.startswith('Cube.007'):
        # Retain the hinged lids. The old conical reflectors are replaced
        # by new front-facing sealed beams on the raised assembly.
        return ('Headlight_Lids',PAINT) if mat==2 else None
    if mat==2:
        if x>209 or a<113:return ('Door_L' if x>209 else 'Door_R'),PAINT
        if y>-2:return 'Rear_Bumper',PAINT
        if d<-192 and z<60:return 'Front_Bumper',PAINT
        if d<-203:return 'Nose',PAINT
        if d<-129:return 'Bonnet',PAINT
        if y>-130 and d>33:return 'Quarters',PAINT
        if z>97:return 'Fuel_Door',PAINT
        return 'Fenders',PAINT
    if mat==1:
        if z>99 and h>105 and a-x<11:return 'Mirror_Glass',ALLOY
        if 60<z<61 and h>110:return 'Bucket_Seats',TIRE
        if z>80 and y<-120:return 'Dashboard',INK
        return ('Rocker_Trim',INK) if h<65 else ('Cockpit',TIRE)
    if mat==4:return None # overlapping second windshield shell
    if mat==10:return 'Windshield',WINDOW
    if mat==12:
        if 18<y<30:return 'Rear_Lenses',TAIL
        if y>30:return 'High_Brake',STOP
        if y<-210:return 'Front_Signals',BRIGHT
        if y>4:return 'Side_Reflectors',TAIL
        return 'Indicators',GOLD
    if mat==13:return 'Door_Handles',BRIGHT
    return 'Inner_Structure',INK

def refine(points,normals,faces):
    # Hermite midpoint on smooth shared edges. Keep hard seams and open
    # panel boundaries straight, so neighboring parts still meet precisely.
    edge={}
    for a,b,c in faces:
        for i,j in [(a,b),(b,c),(c,a)]:
            key=(min(i,j),max(i,j))
            edge[key]=edge.get(key,0)+1
    mids={}
    def mid(a,b):
        key=(min(a,b),max(a,b))
        if key in mids:return mids[key]
        p,q=points[a],points[b]
        n,m=normals[a],normals[b]
        v=q-p
        center=(p+q)*.5
        if edge[key]==2 and n.dot(m)>.82 and v.length>0:
            offset=(m*v.dot(m)-n*v.dot(n))*.125
            if offset.length<min(.42,v.length*.065):center+=offset
        mids[key]=len(points)
        points.append(center)
        normals.append((n+m).normalized() if n.dot(m)>-.999 else n)
        return mids[key]
    out=[]
    for a,b,c in faces:
        i,j,k=mid(a,b),mid(b,c),mid(c,a)
        out.extend([(a,i,k),(i,b,j),(k,j,c),(i,j,k)])
    return out

def export():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    source=ROOT/'References/Vehicles/MX5-NA.glb'
    assert hashlib.sha256(source.read_bytes()).hexdigest()=='56e6c972b7236fff190d8bee36d32bbe3f3f17a89a00be7b9b6ce5681e569cf6'
    bpy.ops.import_scene.gltf(filepath=str(source),import_pack_images=False)
    body=Mesh()
    # Derived from centres of the four original tire meshes, not their AABB.
    scale=226.5/155.1964
    transform=Matrix(((0,-scale,0,-95.1813*scale),(-1.491,0,0,160.8312*1.491),
                      (0,0,1.511,29.3-64.8612*1.511),(0,0,0,1)))
    for obj in sorted(bpy.data.objects,key=lambda obj:obj.name):
        if obj.type!='MESH' or obj.name.startswith('Circle.'):continue
        m=obj.data
        mat=int(m.materials[0].name.split('.')[-1])
        mw=transform@obj.matrix_world
        nr=mw.to_3x3().inverted().transposed()
        for fs,bounds in islands(obj):
            section=group(obj.name,mat,bounds)
            if not section:continue
            label,slot=section
            points,normals,faces,ids=[],[],[],{}
            for f in fs:
                tri=[]
                for loop in f.loop_indices:
                    i=m.loops[loop].vertex_index
                    normal=(nr@m.corner_normals[loop].vector).normalized()
                    key=(i,tuple(round(v,5) for v in normal))
                    if key not in ids:
                        ids[key]=len(points)
                        p=mw@m.vertices[i].co
                        if label=='Headlight_Lids':
                            # Rotate around the trailing edge, including its normals.
                            pivot=V((139,0,72))
                            rotation=Matrix.Rotation(-.65,3,'Y')
                            p=pivot+rotation@(p-pivot)
                            normal=rotation@normal
                        points.append(p)
                        normals.append(normal)
                    tri.append(ids[key])
                faces.append(tri)
            if slot in (PAINT,WINDOW,TAIL) and len(faces)>100:
                faces=refine(points,normals,faces)
            body.add(label,slot,points,normals,faces)
    def grid(name,mat,ref,nu,nv,fn):
        pts=[];ns=[];faces=[]
        for j in range(nv+1):
            for i in range(nu+1):
                u=i/nu;v=j/nv
                p=fn(u,v)
                du=fn(min(u+.0001,1),v)-fn(max(u-.0001,0),v)
                dv=fn(u,min(v+.0001,1))-fn(u,max(v-.0001,0))
                n=du.cross(dv).normalized()
                direction=ref(p) if callable(ref) else ref
                if n.dot(direction)<0:n=-n
                if n.length<.01:n=direction.normalized()
                if i and j:
                    k=len(pts)
                    faces.extend([(k-nu-2,k-1,k),(k-nu-2,k,k-nu-1)])
                pts.append(p);ns.append(n)
        body.add(name,mat,pts,ns,faces)
    def ring(name,mat,o,a,b,inner,outer,crown=0):
        normal=a.cross(b).normalized()
        def disk(u,v):
            r=inner+v*(outer-inner)
            return o+(a*cos(TAU*u)+b*sin(TAU*u))*r+normal*crown*(1-(r/outer)**2)
        grid(name,mat,normal,56,5,disk)
    def tube(name,mat,a,b,radius,n=24):
        axis=(b-a).normalized()
        left=axis.orthogonal().normalized()
        up=axis.cross(left)
        grid(name,mat,lambda p:p-a,n,1,lambda u,v:a+(b-a)*v+radius*(left*cos(TAU*u)+up*sin(TAU*u)))
    def ellipsoid(name,mat,o,r):
        grid(name,mat,lambda p:p-o,36,20,lambda u,v:o+V((r[0]*cos(u*TAU)*sin(v*pi),
            r[1]*sin(u*TAU)*sin(v*pi),-r[2]*cos(v*pi))))
    def lettering(text,y,z,width):
        # Raised boot-lid lettering with a dark return and polished face.
        curve=bpy.data.curves.new('NA_Trim','FONT')
        curve.body=text
        curve.align_x='CENTER';curve.align_y='CENTER'
        curve.shear=.12;curve.extrude=.017;curve.bevel_depth=.009
        curve.bevel_resolution=2;curve.resolution_u=4
        obj=bpy.data.objects.new('Trim_Letters',curve)
        bpy.context.collection.objects.link(obj)
        bpy.context.view_layer.update()
        mesh=obj.to_mesh()
        mesh.calc_loop_triangles()
        scale=width/obj.dimensions.x
        for depth,material in ((.0,INK),(.13,BRIGHT)):
            vs=[];ns=[]
            for vert in mesh.vertices:
                fx,fy,fz=vert.co
                yy=y+fx*scale
                zz=z+fy*scale-(.14 if material==INK else 0)
                xx=-187.8+.00237*yy**2+.09*(zz-71)-fz*scale-depth
                vs.append((xx,yy,zz))
                nx,ny,nz=vert.normal
                ns.append((-nz,nx,ny))
            body.add('Tail_Scripts',material,vs,ns,[tuple(t.vertices) for t in mesh.loop_triangles])
        obj.to_mesh_clear()
        bpy.data.objects.remove(obj,do_unlink=True)
    def detail():
        for s in (-1,1):
            # Multi-part flip-up housings. A separate bright rim keeps the
            # contour readable in daylight when the bulb is not blooming.
            c=V((168.3,49.85*s,73.55))
            grid('Headlamp_Buckets',INK,X,10,8,lambda u,v:c+Y*(u-.5)*26.5+Z*(v-.5)*19.6+X*(.65-v*1.6))
            for d in (-1,1):
                grid('Headlamp_Buckets',INK,Y*d,12,4,lambda u,v:
                    V((139.2+u*28.9,49.85*s+(13.25+u*.14)*d,72-8.7*u+v*(1.5+19.1*u))))
            ring('Headlamp_Bezels',TIRE,c+1.0*X,Y,Z,.01,9.68)
            ring('Headlamp_Bezels',ALLOY,c+1.15*X,Y,Z,7.8,8.98,.5)
            ring('Sealed_Beams',BRIGHT,c+1.34*X,Y,Z,.01,7.91,1.6)
            ring('Sealed_Beams',LAMP,c+1.57*X,Y,Z,6.97,7.5,1.58)
            ring('Sealed_Beams',LAMP,c+2.72*X,Y,Z,.01,3.76,.68)
            for j in range(-5,6):
                h=sqrt(7.2**2-j*j)
                grid('Headlamp_Flutes',ALLOY,X,1,16,lambda u,v:
                     c+Y*(j+u*.093)+Z*((2*v-1)*h)+X*(3.07-1.6*((j*j+((2*v-1)*h)**2)/62.5)))
            # The stock lamp is curved in both axes. Keep the original
            # shell and let the NA lens material address its internal cells.
            # Closed roll hoops behind the individual seat cushions.
            center=V((-73,s*37,87))
            def arc(u):return Y*cos(u*pi)+Z*sin(u*pi)
            grid('Roll_Hoops',ALLOY,lambda p:p-center,44,16,lambda u,v:
                center+arc(u)*(17.+2.*cos(TAU*v))+X*2.*sin(TAU*v))
            for dy in (-17.,17.):
                tube('Roll_Hoops',ALLOY,center+Y*dy-Z*14,center+Y*dy,2.)

        # The donor has a tall empty US registration opening. Finish its
        # surround with a body-coloured recess and a low return on all edges.
        def inset(u,v):
            y=(u-.5)*42.
            return V((-186.43+.00075*y*y+1.22*(.5-v),y,73.28-v*19.41))
        grid('Plate_Recess',PAINT,-X,36,12,inset)
        for edge in (0.,1.):
            grid('Plate_Recess',PAINT,(edge-.5)*Y,18,2,
                lambda u,v:inset(edge,u)-v*X*1.6)
            grid('Plate_Recess',PAINT,(.5-edge)*Z,22,2,
                lambda u,v:inset(u,edge)-v*X*1.6)
        lettering('MX-5',-26.5,71.15,11.4)
        lettering('mazda',26.5,71.05,11.32)
        # Center trim, lock cylinder, recessed registration and rear outlet.
        ring('Lid_Lock',BRIGHT,V((-187.35,29,65)),-Y,Z,.01,1.45,.14)
        ring('Lid_Lock',INK,V((-187.59,29,65)),-Y,Z,.01,.64)
        tube('Exhaust',TIRE,V((-158,47,21)),V((-180,47,21)),4.12)
        tube('Exhaust',ALLOY,V((-180,47,21)),V((-185,47,21)),4.1)
        tube('Exhaust',INK,V((-185,47,21)),V((-181,47,21)),3.5)
        ring('Exhaust',BRIGHT,V((-185.1,47,21)),-Y,Z,3.55,4.1)
        ring('Exhaust',INK,V((-181.01,47,21)),-Y,Z,.01,3.56)
        ellipsoid('Rear_Silencer',TIRE,V((-160,15,24)),(14,41,8.6))
        # A curved return tucks the underside under the rear bumper.
        grid('Lower_Valance',INK,-X-Z,56,7,lambda u,v:
            V((-187+15*(u*2-1)**2+26*v,114*(u-.5),26.-8.5*v)))
        for s in (-1,1):
            tube('Roll_Hoops',INK,V((-73,s*37,86)),V((-102,s*43,83)),2.2)
        # Rear deck antenna, including the rubber mounting boot.
        ellipsoid('Antenna',INK,V((-140,55,84.2)),(2.6,2.2,1.96))
        tube('Antenna',INK,V((-140,55,84.7)),V((-143.6,55,108)),.28,10)
        # The cockpit is visible from behind. Helmet, visor, roll bar and
        # harness are physical meshes, independent of the exterior colour.
        o=V((-41,-37,102.5))
        ellipsoid('Driver',NAVY,V((-39,-37,73)),(15,20,23))
        ellipsoid('Driver',BRIGHT,o,(13.6,12.1,14.05))
        for s in (-1,1):
            shoulder=V((-35,-37+17*s,81))
            elbow=V((-19,-37+21*s,69))
            hand=V((-6,-37+12*s,79))
            tube('Driver',NAVY,shoulder,elbow,5.6)
            tube('Driver',NAVY,elbow,hand,4.7)
            ellipsoid('Driver',TIRE,hand,(4,3.5,4))
            ellipsoid('Driver',NAVY,elbow,(5.5,5.5,5.5))
        def helmet(u,v):
            a=(u-.5)*2.98
            b=(v-.5)*.64+.015
            return o+V((14*cos(a)*cos(b),12.5*sin(a)*cos(b),14.4*sin(b)))
        grid('Visor',INK,lambda p:p-o,40,10,helmet)
        grid('Driver',NAVY,lambda p:p-o,48,3,lambda u,v:
            o+V((13.8*cos(TAU*u)*cos(-.46+v*.17),12.3*sin(TAU*u)*cos(-.46+v*.17),14.3*sin(-.46+v*.17))))
        for s in (-1,1):
            ring('Visor_Hardware',ALLOY,o+Y*s*12.28,X,-Z*s,.005,1.45,.11)
            ring('Visor_Hardware',INK,o+Y*s*12.43,X,-Z*s,.005,.75,.06)
            grid('Helmet_Trim',NAVY,lambda p:p-o,36,4,lambda u,v:
                o+V((13.83*sin(pi*(u-.5))*cos(.15+.078*v),s*12.42*sin(.15+.078*v),
                      14.3*cos(pi*(u-.5))*cos(.15+.078*v))))
        # Inset mesh behind the mouth.
        for y in range(-31,32,2):
            h=sqrt(1-(y/33.)**2)*7.2
            tube('Intake',ALLOY,V((181-.004*y*y,y,32-h)),V((183-.004*y*y,y,32+h)),.14,6)
    detail()
    fit_wells(body,6,226.5,29.3)
    target=ROOT/'Content/Art/Car6.jdmesh'
    temp=target.with_suffix('.writing')
    body.write(temp)
    temp.replace(target)

if __name__=='__main__':export()
