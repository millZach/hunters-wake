"""Store short-range geometric occlusion in vertex alpha before skin binding.

Both sides of a shell can face out. Sampling opposing hemispheres also works
for an arm or a strap mirrored across the centreline of a hunter. No light,
camera, GPU or texture baking is involved in this geometry pass.
"""
from math import sin, cos, sqrt
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def accessibility(prefix, reach, samples=12):
    objects=[ob for ob in bpy.context.scene.objects if ob.type=='MESH' and ob.name.startswith(prefix+'_')]
    vertices=[];faces=[]
    for ob in objects:
        offset=len(vertices)
        vertices.extend(v.co.copy() for v in ob.data.vertices)
        faces.extend(tuple(i+offset for i in poly.vertices) for poly in ob.data.polygons)
    tree=BVHTree.FromPolygons(vertices,faces)
    probes=[]
    for k in range(samples):
        z=sqrt((k+.5)/samples)
        r=sqrt(1-z*z)
        probes.append((r*cos(2.39996323*k),r*sin(2.39996323*k),z))

    # The face is a continuous, outward-wound skin. The inner side of
    # a nostril may see an empty head cavity. Sampling that side would
    # wash out the outer shadow under the nose, lips and ears.
    skin=[]
    for k in range(36):
        z=sqrt((k+.5)/36)
        r=sqrt(1-z*z)
        skin.append((r*cos(2.39996323*k),r*sin(2.39996323*k),z))

    def exposure(vert,face):
        n=vert.normal
        if n.length_squared<.01:return 1.
        u=n.orthogonal().normalized()
        v=n.cross(u)
        a=vert.co+n*.00048
        b=vert.co-n*.00048
        pos=neg=0.
        if face:
            radius=.032
            for x,y,z in skin:
                f=tree.ray_cast(vert.co+n*.00026,u*x+v*y+n*z,radius)[3]
                if f is not None:pos+=(1-f/radius)**2
            return 1.-.986*pos/len(skin)
        for x,y,z in probes:
            d=u*x+v*y+n*z
            f=tree.ray_cast(a,d,reach)[3]
            g=tree.ray_cast(b,-d,reach)[3]
            if f is not None:pos+=(1-f/reach)**2
            if g is not None:neg+=(1-g/reach)**2
        return 1.-.93*min(pos,neg)/samples

    for ob in objects:
        me=ob.data
        code,hex_color=me.materials[0].name.split('_')[:2]
        if int(code[1:]) in (7,8,23,25,28):continue
        layer=me.color_attributes.active_color
        convert=layer is None
        if convert:
            layer=me.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
            base=tuple((int(hex_color[i:i+2],16)/255)**2 for i in (0,2,4))
        face=ob.name.startswith(("CYB_head_24_Pigment","ALI_head_27_","ALI_head_29_bcad9f",
                                 "ALI_head_29_94816d","ALI_head_29_504432","ALI_head_29_92816c",
                                 "ALI_head_31_292426"))
        values=[exposure(v,face) for v in me.vertices]
        # One ring of Jacobi smoothing tames quantization on smooth cheeks.
        total=[x*3 for x in values]
        count=[3]*len(values)
        for e in me.edges:
            i,j=e.vertices
            total[i]+=values[j];total[j]+=values[i]
            count[i]+=1;count[j]+=1
        for i,entry in enumerate(layer.data):
            rgb=base if convert else tuple(entry.color[:3])
            entry.color=rgb+(max(.085,total[i]/count[i]),)
    print('Surface contacts',prefix,len(vertices),flush=True)
