"""Mesh tools used by the station, in engine metres (x, height, z).

Batch static geometry by surface to keep the exported triangle lists compact.
Blender coordinates are converted at the object boundary, before glTF export.
"""
import math
from math import cos, sin, tau, pi, sqrt
from random import Random
from collections import defaultdict
import bpy
from mathutils import Vector as V

rng = Random(41609)
rnd = rng.uniform
materials = {}
groups = defaultdict(lambda: [[], [], []])
texcoords = defaultdict(list)
prefix = "SITE"
# Surface numbers are shared with the procedural wet-material shader.
CON = (0, '848578')
LIGHT = (0, 'a6a48e')
EARTH = (0, '595c54')
TREAD = (1, '8c4827')
RUST = (1, 'b25426')
RAIL = (48, 'e8782a')
PAINT = (3, '77807d')
METAL = (2, '40494b')
DARK = (2, '252b2d')
STEEL = (6, '899395')
RUBBER = (22, '1a2020')
GLASS = (10, '344345')
YELLOW = (11, 'e3a439')
WHITE = (19, 'd8d4bd')
AMBER = (7, 'ffdba2')
MINT = (8, '80ffd6')
SIGNAL = (23, 'ffa753')


def blender(v):
    return (v[0], -v[2], v[1])


def material(code):
    if code not in materials:
        n, color = code
        m = bpy.data.materials.new(f'm{n:02}_{color}')
        m.diffuse_color = tuple((int(color[i:i+2], 16)/255)**2.2 for i in (0, 2, 4))+(1,)
        if n in (1, 2, 6, 48, 49):
            m.metallic, m.roughness = .71, .32
        materials[code] = m
    return materials[code]


def set_group(name):
    global prefix
    prefix = name


def geom(code, pts, faces, smooth=False, uv=None, wrap=False):
    coords, indices, flags = groups[prefix, code]
    n = len(coords)
    # Painted castings carry corner and rim distances. Plain infill of
    # the same colour can share their mesh but has no exposed edge.
    if code[0]==54 and uv is None:
        uv=[(1.,.5)]*len(pts)
    if uv is not None:
        # glTF has a top-left origin. Keep the seam on the last face of a
        # closed ring without duplicating the vertex or splitting its normal.
        layer=texcoords[prefix,code]
        if len(uv)!=len(pts) or (n and not layer):
            raise ValueError(f"Inconsistent parameterization {prefix} {code}")
        for face in faces:
            seam=wrap and any(uv[i][0]>.5 for i in face)
            for i in face:
                u,v=uv[i]
                layer.extend((1. if seam and u==0. else u,1.-v))
    elif (prefix,code) in texcoords:
        raise ValueError(f"Missing parameterization {prefix} {code}")
    coords.extend(blender(v) for v in pts)
    indices.extend(tuple(n+i for i in f) for f in faces)
    flags.extend([smooth]*len(faces))


def mesh(name, vs, fs, mat, flags=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(vs, [], fs)
    me.materials.append(material(mat))
    if flags and any(flags):
        me.polygons.foreach_set("use_smooth", flags)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    return ob


def flush():
    for (pre, mat), (vs, fs, smooth) in groups.items():
        if vs:
            ob=mesh(f"{pre}_{mat[0]:02}_{mat[1]}", vs, fs, mat, smooth)
            if (pre,mat) in texcoords:
                layer=ob.data.uv_layers.new(name="Surface")
                layer.data.foreach_set("uv",texcoords[pre,mat])


def marker(name, loc):
    ob = bpy.data.objects.new(name, None)
    ob.empty_display_type = 'ARROWS'
    ob.empty_display_size = .35
    ob.location = blender(loc)
    bpy.context.collection.objects.link(ob)


def block_pts(lo, hi):
    x, y, z = lo
    X, Y, Z = hi
    return [(x,y,z),(X,y,z),(X,y,Z),(x,y,Z),(x,Y,z),(X,Y,z),(X,Y,Z),(x,Y,Z)]


faces_box = [(0,1,2,3),(7,6,5,4),(0,4,5,1),(2,6,7,3),(0,3,7,4),(1,5,6,2)]


def collider(name, lo, hi, ramp=''):
    code = 'COL_RAMP_'+ramp+'_' if ramp else 'COL_BOX_'
    ob = mesh(code+name, [blender(v) for v in block_pts(lo, hi)], faces_box, (0,'ff00ff'))
    ob.display_type = 'WIRE'
    ob.show_in_front = False


def slab(mat, lo, hi, name=''):
    geom(mat, block_pts(lo, hi), faces_box)
    if name:
        collider(name, lo, hi)


def box(mat, center, size, yaw=0):
    c, s = V(center), V(size)/2
    if not yaw:
        slab(mat, c-s, c+s)
    else:
        pts = [(c.x+x*cos(yaw)-z*sin(yaw), c.y+y, c.z+x*sin(yaw)+z*cos(yaw))
               for x, y, z in block_pts(-s, s)]
        geom(mat, pts, faces_box)


def beam(mat, a, b, width, depth=None):
    """Rectangular strut, with local Y perpendicular to its side."""
    a, b = V(a), V(b)
    d = (b-a).normalized()
    u = d.cross(V((0,1,0)) if abs(d.y)<.98 else V((0,0,1))).normalized() * (width/2)
    v = u.cross(d).normalized() * ((depth if depth else width)/2)
    pts = [p+i*u+j*v for p in (a,b) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
    geom(mat, pts, [(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)])


def tube(mat, a, b, r, sides=8, end=None, caps=True, smooth=True):
    a,b=V(a),V(b)
    d=(b-a).normalized()
    u=d.cross(V((0,1,0)) if abs(d.y)<.92 else V((1,0,0))).normalized()
    v=d.cross(u)
    circle=[cos(tau*i/sides)*u+sin(tau*i/sides)*v for i in range(sides)]
    pts=[a+p*r for p in circle]+[b+p*(r if end is None else end) for p in circle]
    faces=[(i,(i+1)%sides,sides+(i+1)%sides,sides+i) for i in range(sides)]
    geom(mat,pts,faces,smooth)
    if caps:
        geom(mat,pts,[tuple(reversed(range(sides))),tuple(range(sides,2*sides))])


def strand(mat,path,radii,n=7,anchor=None):
    """Parallel-transport a continuous section without flipping along the path."""
    path=list(map(V,path))
    u=None
    vs=[];fs=[]
    for j,p in enumerate(path):
        tangent=(path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
        if u is None:
            u=tangent.cross(V((0,1,0)) if abs(tangent.y)<.9 else V((1,0,0)))
        u=(u-u.dot(tangent)*tangent).normalized()
        v=tangent.cross(u)
        r=radii[j] if isinstance(radii,(list,tuple)) else radii
        for i in range(n):
            a=i*tau/n
            vs.append(p+r*(cos(a)*u+sin(a)*v))
            if j:
                a=(j-1)*n+i;b=(j-1)*n+(i+1)%n
                fs.append((a,b,b+n,a+n))
    geom(mat,vs,fs,True,[anchor]*len(vs) if anchor is not None else None)


def cable(mat, a, b, sag, radius=.022, count=10):
    a,b=V(a),V(b)
    last=a
    for i in range(1,count+1):
        t=i/count
        p=a.lerp(b,t)-V((0,4*t*(1-t)*sag,0))
        tube(mat,last,p,radius,5,caps=False)
        last=p


def bead(mat, point, radius, length=None):
    """A rain bead hanging from an edge, with its narrow end attached."""
    p=V(point)
    h=length if length is not None else 2.45*radius
    vs=[];fs=[]
    for j,(height,width) in enumerate(((.096,.024),(.01,.27),(-.29,.67),
                                      (-.57,1.),(-.81,.86),(-.964,.42),(-1.,.019))):
        for i in range(8):
            a=tau*i/8
            vs.append(p+V((radius*width*cos(a),h*height,radius*width*sin(a))))
            if j:
                k=8*(j-1)+i;next_k=8*(j-1)+(i+1)%8
                fs.append((k,next_k,next_k+8,k+8))
    geom(mat,vs,fs,True)


def ellipsoid(mat, pos, scale, sides=12, rings=8, noise=0.0, smooth=True, tilt=0.0):
    pts=[]
    for j in range(1,rings):
        phi=pi*j/rings
        for i in range(sides):
            theta=tau*i/sides
            k=1+rnd(-noise,noise) if noise else 1
            x=cos(theta)*sin(phi)*scale[0]*k
            y=cos(phi)*scale[1]*k
            z=sin(theta)*sin(phi)*scale[2]*k
            pts.append((pos[0]+x,pos[1]+y*cos(tilt)-z*sin(tilt),pos[2]+z*cos(tilt)+y*sin(tilt)))
    n=len(pts)
    for s in (1,-1):
        pts.append((pos[0],pos[1]+s*scale[1]*cos(tilt),pos[2]+s*scale[1]*sin(tilt)))
    faces=[]
    for i in range(sides):
        a=i; b=(i+1)%sides
        faces.extend([(n,b,a),(n+1,n-sides+a,n-sides+b)])
        for j in range(rings-2):
            faces.append((a,b,b+sides,a+sides))
            a+=sides; b+=sides
    geom(mat,pts,faces,smooth)


def rails(a,b,n,mat=RAIL,thick=.033,height=1.04,mid=True):
    a,b=V(a),V(b)
    up=V((0,height,0))
    for i in range(n+1):
        p=a.lerp(b,i/n)
        tube(mat,p,p+up,thick,13)
        tube(METAL,p,p+up*.095,thick*1.65,10)
        if mat==RAIL:
            # Cast sleeves and a worn reducer around the welded junctions.
            tangent=(b-a).normalized()
            for y in (1.,.52) if mid else (1.,):
                u=p+up*y
                tube((48,'bd5826'),u-.071*tangent,u+.071*tangent,thick*(1.36 if y==1 else 1.08),13)
            tube((6,'605548'),p+up*.88,p+up*.922,thick*1.19,11)
    tube(mat,a+up,b+up,thick*1.18,16)
    if mid:
        tube(mat,a+.52*up,b+.52*up,thick*.76,12)
