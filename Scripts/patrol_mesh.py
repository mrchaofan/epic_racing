"""Generate an independent five-door patrol shell from Car9 (see References/Vehicles)."""
from pathlib import Path
import struct
import sys
import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Scripts'))
from carart_mesh import Mesh, PAINT, INK

ART = ROOT/'Content'/'Art'
LIMITS = {'Trim':14600, 'Fog_Lamps':640, 'Taillights':2950, 'Headlights':3270,
          'Shell':53000, 'Badges':2020, 'Grilles':6700, 'Glass':6300}


def door_seams(points):
    x, y, z = points.T
    # The Civic's rear shut line slopes toward the wheel arch. The front
    # line bows back toward the mirror. X and Z are in body-local cm.
    rear = -72. - .77*(z-27.)
    front = 91. - .15*np.maximum(0., z-46.)
    sides = (np.abs(y)>69.) & (z>25.) & (z<105.)
    return sides & ((np.abs(x-rear)<9.) | (np.abs(x+25.)<11.) | (np.abs(x-front)<9.))


def simplify(label, points, faces):
    target = LIMITS.get(label, len(faces))
    if len(faces) <= target:
        return points, faces
    # Carry custom corner normals over to the lower-detail surface.
    mesh = bpy.data.meshes.new(label)
    blender_faces = faces[:,::-1]
    mesh.from_pydata(points[:,:3].tolist(), [], blender_faces.tolist())
    mesh.polygons.foreach_set('use_smooth', np.ones(len(mesh.polygons),dtype=bool))
    mesh.normals_split_custom_set_from_vertices(points[:,3:].tolist())
    paint = label == 'Shell'
    if paint:
        # Blender's split normals are relative to the surrounding faces.
        # Store the authored vectors in body space before changing topology.
        source_normals = mesh.attributes.new('PaintNormal','FLOAT_VECTOR','CORNER')
        source_normals.data.foreach_set('vector', points[blender_faces,3:].reshape(-1))
    obj = bpy.data.objects.new(label,mesh)
    bpy.context.collection.objects.link(obj)
    weld = obj.modifiers.new('Weld coincident boundaries','WELD')
    weld.merge_threshold = .0001
    reduce = obj.modifiers.new('Keep profile','DECIMATE')
    reduce.ratio = target/len(faces)
    reduce.use_collapse_triangulate = True
    if paint:
        keep = obj.vertex_groups.new(name='Door seams')
        keep.add(np.flatnonzero(door_seams(points[:,:3])).tolist(),1.,'REPLACE')
        reduce.vertex_group = keep.name
        reduce.invert_vertex_group = True
    graph = bpy.context.evaluated_depsgraph_get()
    evaluated = obj.evaluated_get(graph)
    surface = evaluated.data
    xyz = np.empty(3*len(surface.vertices),dtype='f')
    ids = np.empty(len(surface.loops),dtype=np.int32)
    normals = np.empty(3*len(surface.loops),dtype='f')
    surface.vertices.foreach_get('co', xyz)
    surface.loops.foreach_get('vertex_index',ids)
    surface.corner_normals.foreach_get('vector',normals)
    xyz = xyz.reshape(-1,3)[ids]
    normals = normals.reshape(-1,3)
    if paint:
        source_normals = np.empty_like(normals)
        surface.attributes['PaintNormal'].data.foreach_get('vector', source_normals.reshape(-1))
        keep = door_seams(xyz)
        normals[keep] = source_normals[keep]
    corners = np.column_stack((xyz, normals))
    corners[:,3:] = np.round(corners[:,3:],4)
    verts,inv = np.unique(corners,axis=0,return_inverse=True)
    return verts,inv.reshape(-1,3)


def add_part(name, kind, vertices, triangles):
    if not len(triangles):
        return
    ids,remap = np.unique(triangles, return_inverse=True)
    points = vertices[ids]
    output.add(name,kind,points[:,:3].tolist(),points[:,3:].tolist(),remap.reshape(-1,3).tolist())


bpy.ops.wm.read_factory_settings(use_empty=True)
output = Mesh()
with (ART/'Car9.jdmesh').open('rb') as src:
    tag,n = struct.unpack('<4sI',src.read(8))
    assert tag == b'JD01'
    for _ in range(n):
        name,kind,p,t = struct.unpack('<32sIII',src.read(44))
        name = name.rstrip(b'\0').decode('ascii')
        vertices = np.fromfile(src,'<f4',p*6).reshape(-1,6)
        triangles = np.fromfile(src,'<u4',t).reshape(-1,3)
        if name == 'GT_Wing':
            continue
        vertices,triangles = simplify(name,vertices,triangles)
        if kind != PAINT:
            add_part(name,INK if name=='Red_Trim' else kind,vertices,triangles)
            continue
        # Per-face charts prevent interpolation between the two legible sides.
        x,y,z = vertices[triangles,:3].mean(axis=1).T
        hood = (x>88)&(np.abs(y)<66)&(z>58)
        rear = (x<-181)&(np.abs(y)<66)
        for label,mask in [('Hood',hood), ('Hatch',rear),
                           ('Driver',~(hood|rear)&(y<0)), ('Passenger',~(hood|rear)&(y>=0))]:
            add_part(label,kind,vertices,triangles[mask])
destination = ART/'Patrol.jdmesh'
temp = destination.with_suffix('.writing')
output.write(temp)
temp.replace(destination)
