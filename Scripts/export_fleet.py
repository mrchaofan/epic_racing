"""Blender 5.2: export the additional CC BY models, see References/Vehicles/Credits.md.
Run at project root: Blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python Scripts/export_fleet.py
"""
from collections import defaultdict
from pathlib import Path
from mathutils import Matrix
import bpy
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet_clearance import fit_wells,blend_body_normals
from carart_mesh import Mesh,PAINT,INK,TIRE,WINDOW,ALLOY,BRIGHT,TAIL,STOP,LAMP,GOLD

ROOT=Path(__file__).resolve().parents[1]
# Artist space varies across these files. Measured axle midpoint, wheel centre
# and wheelbase fix the scale, without including mirrors in the body width.
SPECS={
    1:('GT-R-R34',1.7709,-.78475,.50025,1.9267,266.5,32.6,140.,139.2),
    2:('911-930',-1.093,-.183,-1.3151,1.8019,227.1,31.8,133.,128.),
    3:('RX7-FD',1.6227,-.8930,-.9403,1.6411,242.5,31.4,150.,145.5),
    4:('Supra',-3.88,0,30.256,260.73,255.,32.6,.964,.975),
    5:('NSX-NA1',0,-.8914,.7197,1.7133,253.,31.6,148.,146.5),
    7:('Mustang-67',0,-15.53,25.96,285.16,274.3,33.4,.932,.995),
    9:('Civic-R',4.8728,0,-.2663,1.8522,270.,33.2,145.,145.),
    10:('Demon',-.020,0,-.6107,-3.07,295.1,36.,99.,101.),
    11:('Elise',0,-.020,.3503,-2.46,230.,30.3,97.,94.),
}

def r34(k,b):
    x,y,z,X,Y,Z=b
    if k in (13,14):return None # artist's wheels
    if k in (8,15,16):return 'Badges',{8:ALLOY,15:INK,16:TAIL}[k]
    if y>.56 and z>.96:return 'GT_Wing',PAINT if k==2 else INK
    if k==2:
        if y>-1.23 and Y<-.99:return 'Mirrors',PAINT
        if y>-.59 and Y<-.4:return 'Handles',PAINT
        if y>.7:return 'Rear_Bumper',PAINT
        if y>.3:return 'Trunk',PAINT
        return 'Shell',PAINT
    if k==4:return 'Taillights',STOP if Z>.93 else TAIL
    if k==10 and z<.53:return 'Exhaust',ALLOY
    if k==7 and y>.7:return 'Indicators',TAIL
    return {3:('Headlights',LAMP),5:('Grilles',INK),6:('Glass',WINDOW),7:('Indicators',GOLD),
            9:('Trim',INK),10:('Chrome',BRIGHT),11:('Grilles',INK),12:('Reflectors',ALLOY)}.get(k)

def rx7(k,b):
    x,y,z,X,Y,Z=b
    if k>=26:return None
    if k==10:
        if y>.25 and Z>-.53:return 'GT_Wing',PAINT
        if y<-2.26:return 'Front_Bumper',PAINT
        if y>-1.1 and Y<-.94:return 'Mirrors',PAINT
        return 'Shell',PAINT
    if k==12 and z>-.65:return 'Glass',WINDOW
    if k==12 and y>.37 and Z>-.66:return 'Taillights',STOP
    if k==14 and y>.30:return 'Taillights',TAIL
    if k==17 and y>.30:return 'Taillights',STOP
    if k==18 and y>.30:return 'Taillights',TAIL
    return {5:('Headlights',LAMP),6:('Headlights',INK),7:('Headlights',BRIGHT),
            8:('Pop_Up_Lids',PAINT),11:('Trim',INK),12:('Trim',INK),13:('Indicators',LAMP),
            14:('Reflectors',ALLOY),15:('Taillights',TAIL),16:('Taillights',STOP),
            17:('Indicators',GOLD),18:('Chrome',ALLOY),19:('Trim',TIRE),21:('Glass',WINDOW),
            22:('Panel_Gaps',INK),24:('Exhaust',ALLOY)}.get(k)

def nsx(k,b):
    x,y,z,X,Y,Z=b
    if 17<=k<=20 or k>=41 or k in (31,39):return None
    if k==4:
        if Y<-1.95:return 'Front_Bumper',PAINT
        if y>.2:return 'Rear_Bumper',PAINT
        if Z<.74:return 'Skirts',PAINT
        return 'Shell',PAINT
    return {5:('Glass',WINDOW),6:('Roof',INK),7:('Trim',INK),8:('Taillights',STOP),
            9:('Panel_Gaps',INK),11:('Pop_Up_Lids',PAINT),12:('Headlights',LAMP),
            13:('Headlights',INK),14:('Headlights',ALLOY),15:('Headlights',BRIGHT),
            22:('Mirrors',PAINT),23:('Mirrors',BRIGHT),25:('Panel_Gaps',INK),
            27:('Bumper_Trim',INK),29:('Exhaust',ALLOY),33:('Interior',INK),
            35:('Glass',WINDOW),36:('Indicators',GOLD),37:('Indicators',LAMP)}.get(k)

def supra(k,b):
    name,mat=k
    if name.startswith('W'):return None
    x,y,z,X,Y,Z=b
    if name.startswith('CarPaint'):return 'Shell',PAINT
    if name.startswith('Props') and X<-175 and z>80:return 'GT_Wing',INK
    if name.startswith('Interior'):return 'Interior',INK
    if mat=='GlassAdditive':return ('Headlights',LAMP) if x>100 else ('Taillights',TAIL)
    return {'GlowBack':('Taillights',STOP),'GlassK':('Glass',WINDOW),'GlowAvant':('Headlights',LAMP),
            'Grey':('Trim',ALLOY),'White':('Plate',INK)}.get(mat,('Trim',INK))

def turbo(k,b):
    x,y,z,X,Y,Z=b
    if k in (8,9):
        if y>.99 and z>-.98:return 'GT_Wing',PAINT if k==8 else INK
        if Y<-1.55:return 'Front_Bumper',PAINT if k==8 else INK
        return ('Shell',PAINT) if k==8 else ('Trim',INK)
    return {4:('Fog_Lamps',INK),5:('Fog_Lamps',LAMP),6:('Fog_Lamps',LAMP),
            10:('Taillights',TAIL),11:('Taillights',STOP),12:('Indicators',GOLD),
            13:('Reflector',TAIL),14:('Chrome',ALLOY),15:('Trim',INK),16:('Headlights',LAMP),
            17:('Indicators',GOLD),18:('Glass',WINDOW),20:('Stone_Guards',INK),
            22:('Rear_Bumper',INK),24:('Exhaust',ALLOY),26:('Wipers',INK),
            40:('Trim',INK),46:('Aerial',INK)}.get(k)

def mustang(k,b):
    name,mat=k
    if name.startswith(('Wheel','Brake','Tyre','Axle','NumberPlate')):return None
    if name.startswith('Headligh'):return 'Headlights',LAMP if mat.startswith(('Glass','Emissive')) else ALLOY
    # The source lenses are transparent. An opaque substitute would cover
    # the recessed reflectors and the horizontal light strips underneath.
    if name.startswith('TailLights.Glass'):return None
    if name.startswith('TailLight'):
        if 'Surround' in name:return 'Light_Bezels',INK
        if mat=='TailLightInsideDark':return 'Light_Bezels',INK
        return 'Taillights',STOP if 'emissive' in name or mat=='Material.001' else TAIL
    if name.startswith('BumperReflectors'):return 'Reflectors',TAIL
    if name.startswith('Wingmirror'):return 'Mirrors',ALLOY
    if name.startswith('Exhaust'):return 'Exhaust',ALLOY
    return {'Body':('Shell',PAINT),'Glass':('Glass',WINDOW),'Interior':('Interior',INK),
            'Chrome':('Chrome',ALLOY),'Door':('Doors',PAINT),'Bonnet':('Hood',PAINT),
            'Sideskirt':('Skirts',PAINT),'BumperFront':('Front_Bumper',PAINT),'Vent':('Vents',PAINT),
            'Tailgate':('Trunk',PAINT),'BumperRear':('Rear_Bumper',PAINT)}.get(mat,('Trim',INK))

def civic(k,b):
    x,y,z,X,Y,Z=b
    if k in (4,5,6):
        if x>5.90 and z>.25:return 'GT_Wing',PAINT
        if X<3.8 and z>-.09:return 'Headlights',LAMP
        return 'Shell',PAINT
    if k in (8,9,10):
        if x>6. and z>.22:return 'GT_Wing',INK
        return 'Trim',INK
    if k==11 and X<3.6 and z<-.18 and Z>-.25:return 'Fog_Lamps',LAMP
    if k in (46,48,54,57,61):return 'Badges',BRIGHT
    if k in (55,62):return 'Badges',TAIL
    return {7:('Glass',WINDOW),11:('Red_Trim',TAIL),12:('Fog_Lamps',LAMP),13:('Taillights',STOP),
            14:('Taillights',TAIL),15:('Headlights',LAMP),39:('Exhaust',ALLOY),
            40:('Exhaust',INK),50:('Grilles',INK),52:('Grilles',INK),59:('Grilles',INK),
            64:('Plates',INK)}.get(k)

def demon(k,b):
    x,y,z,X,Y,Z=b
    if k==5:
        if Y<-2.2 and z>.01:return 'GT_Wing',INK
        if y>2:return 'Front_Bumper',PAINT
        return 'Shell',PAINT
    if k==13 and y>-1.1:return 'Door_Handles',ALLOY
    if k==14 and Y<-2:return 'Rear_Chrome',ALLOY
    if k==14 and y>1.7:return 'Headlights',LAMP
    return {6:('Glass',WINDOW),7:('Grilles',INK),9:('Trim',INK),10:('Fuel_Cap',INK),
            12:('Trim',INK),13:('Taillights',STOP),14:('Chrome',ALLOY),
            15:('GT_Wing',INK),16:('Skirts',INK)}.get(k)

def elise(k,b):
    name,mat=k
    if name.startswith(('LOTUS:Layer2_','LOTUS:Layer11_')) or mat in ('CAR.logo','CAR.ecusson','CAR.plaque'):return None
    if mat=='CAR.carros':
        if 'Layer7_' in name:return 'Door_L',PAINT
        if 'Layer8_' in name:return 'Door_R',PAINT
        return 'Shell',PAINT
    if mat.startswith('CAR.lamp-avant'):return 'Headlights',LAMP
    if mat.endswith('arr-orange'):return 'Indicators',GOLD
    if mat.startswith('CAR.lamp-arr'):return 'Taillights',STOP if 'rouge' in mat else TAIL
    return {'CAR.chrome':('Chrome',ALLOY),'CAR.mirroir':('Mirrors',ALLOY),
            'CAR.verre':('Glass',WINDOW),'CAR.feu':('Taillights',STOP),
            'CAR.feu-2':('Indicators',GOLD),'CAR.gris':('Interior',TIRE)}.get(mat,('Trim',INK))

def islands(obj):
    """Use position welds for classification only, retaining seams and custom normals."""
    m=obj.data
    verts=[obj.matrix_world@v.co for v in m.vertices]
    groups={}
    parent=list(range(len(verts)))
    def find(v):
        while parent[v]!=v:
            parent[v]=parent[parent[v]]
            v=parent[v]
        return v
    for i,p in enumerate(verts):
        key=tuple(round(c,5) for c in p)
        parent[i]=groups.setdefault(key,i)
    for f in m.polygons:
        a,b,c=f.vertices
        parent[find(a)]=find(b)
        parent[find(b)]=find(c)
    bins=defaultdict(list)
    for f in m.polygons:bins[find(f.vertices[0])].append(f)
    for fs in bins.values():
        pts=[verts[i] for face in fs for i in face.vertices]
        bounds=[a for pair in zip(*[(min(s),max(s)) for s in zip(*pts)]) for a in pair]
        yield fs,bounds

def export(index):
    if index==6:
        import miata_fix
        return miata_fix.export()
    if index==8:
        import audi_fix
        return audi_fix.export()
    name,cx,cy,cz,wb,base,radius,wide,high=SPECS[index]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(ROOT/'References/Vehicles'/(name+'.glb')),import_pack_images=False)
    body=Mesh()
    mapping=Matrix(((0,-base/wb,0,cy*base/wb),(-wide,0,0,cx*wide),(0,0,high,radius-high*cz),(0,0,0,1)))
    if index==11:
        # The source file is posed with both doors open 45 degrees.
        for label in ('LOTUS:Layer7','LOTUS:Layer8'):
            hinge=bpy.data.objects[label]
            hinge.rotation_mode='QUATERNION'
            hinge.rotation_quaternion=(1,0,0,0)
            hinge.location=(0,0,0)
        bpy.context.view_layer.update()
    if index in (4,9):
        sign=-1 if index==9 else 1
        mapping=Matrix(((sign*base/wb,0,0,-cx*sign*base/wb),(0,-sign*wide,0,cy*sign*wide),(0,0,high,radius-high*cz),(0,0,0,1)))
    elif wb<0:
        mapping[1][0]=wide
        mapping[1][3]=-cx*wide
    classify={1:r34,2:turbo,3:rx7,4:supra,5:nsx,7:mustang,9:civic,10:demon,11:elise}[index]
    for obj in sorted(bpy.data.objects,key=lambda o:o.name):
        if obj.type!='MESH':continue
        m=obj.data
        if index in (4,7,11):
            key=(obj.name,m.materials[0].name)
            if index!=4 and classify(key,None) is None:continue
        else:
            key=int(obj.name.split('_')[1])
        # Keep the native glTF exterior and its corner normals. Independent
        # collapses of split panels opened seams and broke clearcoat highlights.
        if index==9 and not (4<=key<=15 or key in (39,40,46,48,50,52,54,55,57,59,61,62,64)):continue
        coords=mapping@obj.matrix_world
        normal_map=coords.to_3x3().inverted().transposed()
        parts=defaultdict(list)
        for fs,b in ([(m.polygons,None)] if index in (7,11) else islands(obj)):
            part=classify(key,b)
            if part is None:continue
            if index==10 and key==5:
                for f in fs:
                    px,py,pz=coords@f.center
                    inner=(abs(px)-147.55)**2+(pz-36)**2<40**2 and abs(py)<84
                    parts[('Wheel_Wells',INK) if inner else part].append(f)
            else:parts[part].extend(fs)
        for (label,slot),fs in parts.items():
            indices={}
            points,normals,faces=[],[],[]
            for f in fs:
                tri=[]
                for j in f.loop_indices:
                    vertex=m.loops[j].vertex_index
                    n=m.corner_normals[j].vector
                    identity=(vertex,tuple(n))
                    if identity not in indices:
                        indices[identity]=len(points)
                        p=coords@m.vertices[vertex].co
                        assert abs(p.x)<265 and abs(p.y)<116 and -2<p.z<154, (key,tuple(p))
                        points.append(tuple(p))
                        normals.append(tuple((normal_map@n).normalized()))
                    tri.append(indices[identity])
                faces.append(tri)
            body.add(label,slot,points,normals,faces)
    assert 'Shell' in body.parts and 'Taillights' in body.parts
    if index not in (9,11):blend_body_normals(body)
    fit_wells(body,index,base,radius)
    target=ROOT/'Content/Art'/('Car%d.jdmesh'%index)
    temp=target.with_suffix('.writing')
    body.write(temp)
    temp.replace(target)

if __name__=='__main__':
    selected=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    for car in (map(int,selected) if selected else range(1,12)):export(car)
