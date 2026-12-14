"""Weathered shore shelves. Shared decimated sources keep the level GLB small."""
import math
from pathlib import Path
import bpy
from mathutils import Matrix, Vector
from random import Random
from geometry import blender, material


def bank_anchors(collection):
    """Place roots on the final exposed rock, including the overlapping scans."""
    from mathutils.bvhtree import BVHTree
    from geometry import groups

    points=[]
    faces=[]
    def add(verts,polys):
        start=len(points)
        points.extend(verts)
        faces.extend(tuple(start+i for i in face) for face in polys)
    for (group,material),(verts,polys,_) in groups.items():
        if group=="SHORE" and material[0]==4:
            add(verts,polys)
    for ob in collection.objects:
        if ob.name.startswith('SHORE_coast_rocks'):
            add((ob.matrix_world@v.co for v in ob.data.vertices),(p.vertices for p in ob.data.polygons))
    bank=BVHTree.FromPolygons(points,faces)
    rand=Random(540199)
    r=rand.uniform
    # Keep wind-bent shrubs on the high shelves and ferns in clumps below.
    sectors=((21.65,-22.68,0,1,43),(18.43,20.75,-1,0,33),(-14.33,-24.77,1,0,33))
    for x,z,dx,dz,length in sectors:
        for j in range(int(length*.84)):
            t=(j+r(.12,.96))/.84
            distance=r(.08,3.52)
            for k in range(rand.randint(3,7)):
                a=x+dx*t+dz*distance+r(-.64,.64)
                b=z+dz*t-dx*distance+r(-.58,.58)
                clearance=max(a-21,abs(b+2.)-22)
                if clearance<.75:continue
                hit,n,_,_=bank.ray_cast((a,-b,15.),(0,0,-1.),16.)
                if hit is None or n.z<.52 or hit.z<.716:continue
                scale=min(clearance*.86,r(.676,1.9) if k else r(1.45,2.38))
                yield (a,hit.z-.049*scale,b),scale,k==0 or (k==3 and hit.z>2.7)


def tidelands():
    sources = Path(__file__).resolve().parent / "parts" / "tidelands.glb"
    bpy.ops.import_scene.gltf(filepath=str(sources), merge_vertices=True)
    library = {}
    for ob in list(bpy.context.selected_objects):
        code = (42, '8e9390') if ob.name=='coast_rocks_01' else (
            (43, '868884') if ob.name=='coast_rocks_05' else
            (44, '5b704d') if ob.name.startswith('fern') else (45, '708557'))
        if not ob.data.uv_layers:
            raise ValueError("The shore mesh has lost its UV coordinates")
        ob.data.materials.clear()
        ob.data.materials.append(material(code))
        library[ob.name] = ob.data
        bpy.data.objects.remove(ob,do_unlink=True)

    rand = Random(412073)
    r = rand.uniform
    pick = rand.choice
    collection = bpy.data.collections.new("Tide pools")
    bpy.context.scene.collection.children.link(collection)

    def place(asset,position,scale,yaw,pitch=0.,roll=0.):
        ob=bpy.data.objects.new("SHORE_"+asset,library[asset])
        collection.objects.link(ob)
        dims=(scale,scale,scale) if isinstance(scale,float) else scale
        transform=(Matrix.Translation(blender(position)) @ Matrix.Rotation(yaw,4,'Z')
                   @ Matrix.Rotation(pitch,4,'X') @ Matrix.Rotation(roll,4,'Y')
                   @ Matrix.Diagonal((*dims,1.)))
        ob.matrix_world=transform
        return transform

    def plant(p,s,shrub=False):
        name=('shrub_03_' if shrub else 'fern_02_')+pick('abcd')
        place(name,p,float(s),r(0.,math.tau),r(-.25,.25),r(-.18,.18))

    def scatter(asset,transform,count):
        # Root each plant in an upward-facing crevice of the actual scan.
        mesh=library[asset]
        for _ in range(count):
            for trial in range(17):
                tri=rand.randrange(len(mesh.polygons))
                face=mesh.polygons[tri]
                if face.normal.z<.53:
                    continue
                x,z,y=transform @ face.center
                if y<.62 or y>11.2:
                    continue
                plant((x,y-.057,-z),r(.68,1.26)*(1 if y<1.3 else 1.79),trial%3==1)
                break

    for p,size,yaw,pitch in (
        ((29.93,3.24,-3.1),(.99,.57,1.89),-1.57,.571),
        ((5.,2.85,28.67),(.88,.49,1.56),math.pi,.447),
        ((3.8,2.42,-32.14),(.774,.52,1.81),0.,.489)):
        slab=place("coast_rocks_01",p,size,yaw,pitch)
        scatter("coast_rocks_01",slab,39)

    # Broken bedding under the roost, and tumbled blocks where the banks
    # meet the tidal basin. Nothing extends onto the playable concrete.
    for i in range(40):
        if i<7:
            x,z=-32.93+r(-1.84,1.3),-14.11+6.93*i
            if abs(z-6.6)<4.83:x,z=-30.1,1.99
            s=r(1.32,2.31)
            if abs(z-6.6)<5.:s=1.18
        elif i<14:
            x,z=r(24.66,27.),-24.7+(i-7)*7.3
            s=r(1.57,2.12)
        elif i<28:
            x,z=-20.8+(i%7)*7.7,(-2+(-1 if i%2 else 1)*r(25.7,27.1))
            s=r(1.58,2.45)
        else:
            x,z=-25.39+r(-1.89,1.41),(-8.5 if i%2 else 16.1)+r(-3.24,3.24)
            s=r(.54,1.66)
        mat=place("coast_rocks_05",(x,-.416,z),(s,s*r(.7,1.01),s*r(1.03,1.8)),
                  r(-math.pi,math.pi),r(-.25,.27),r(-.21,.22))
        scatter("coast_rocks_05",mat,2 if s<1.4 else 4)

    # Salt-tolerant plants in cracks and around the footings. Keep the
    # player-height silhouette and the stash locations unobscured.
    for side in (-1,1):
        for x in (-10.61,-.19,4.21,14.58):
            for j in range(rand.randint(2,4)):
                root=(x+r(-.66,.66),-.006,-2+side*r(4.15,4.37))
                plant(root,r(.35,.83),j==1)
        for j in range(11):
            plant((r(-14.91,-14.71),-.015,-2+side*r(.1,21.5)),r(.27,.64),j%2==0)

    # Resolve all anchors before adding leaves to the collection.
    for p,scale,shrub in list(bank_anchors(collection)):
        plant(p,scale,shrub)
