"""Export the first two hunters without rebuilding the station or the second pair."""
from pathlib import Path
import sys
import math
import bpy

folder = Path(__file__).resolve().parent
sys.path.insert(0,str(folder))
from geometry import flush, material
from contact import accessibility
from rig import bind
from rook import rook, profile, bell, window
from sail import sail

if not bpy.app.background:
    raise RuntimeError("Run this in a separate Blender background process")
root=folder.parents[1]
art=root/'out'/'art'
art.mkdir(exist_ok=True,parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0


def palette(ob,person):
    # The rain shell and the shell plates share base shaders with the other
    # hunters. Their actual pigments are unique to this pair.
    source=ob.data.materials[0].name
    kind,hexadecimal=int(source[1:3]),source[4:10]
    rgb=[int(hexadecimal[i:i+2],16)for i in (0,2,4)]
    l=sum(a*b for a,b in zip(rgb,(.299,.587,.114)))
    if person:
        if kind!=40 or hexadecimal=='494945':return
        color=(l*.66,l*.676,l*.629)
    else:
        if kind==29:
            color=(l*.568,l*.55,l*.436) if l<113 else (l*.981,l*.934,l*.789)
        elif kind==31 and not ob.name.startswith(('ALI_gular','ALI_head')):
            color=(l*1.395+6,l*1.414+8,l*1.19)
        elif kind==17:
            color=(l*1.04,l,l*.81)
        else:return
    ob.data.materials[0]=material((kind,''.join(f'{max(0,min(255,int(c))):02x}' for c in color)))


def fit(ob):
    name=ob.name
    person=name.startswith("CYB_")
    if name.startswith("ALI_cape"):
        ob.name=name=name.replace("ALI_cape","ALI_head")
    part=name.split('_')[1]
    palette(ob,person)
    for vert in ob.data.vertices:
        x,y,z=vert.co.x,vert.co.z,-vert.co.y
        if person:
            if part=='head':
                x,y,z=profile(x,y,z)
            else:
                if part=='glove':
                    z=-.055+(z+.136)*.94
                    y=.89+(y-.887)*.915
                    x=math.copysign(.288+(abs(x)-.282)*.908,x)
                x*=.872
                broad=bell((y-1.365)/.192)
                x*=1.+.091*broad
                if part in ('body','mack'):z*=1.+.078*broad
        else:
            if part in ('gular','head'):
                lift=window(1.278,1.575,y)
                y+=.059*lift
                z-=.012*lift
                x*=1.-.083*lift
            # Trim the muscular envelope around the existing rig so the
            # toes, palms and the two hunters' grips stay interchangeable.
            if part in ('body','gular','belt'):
                cinch=.256*bell((y-1.09)/.286)+.082*bell((y-.844)/.143)
                x*=1.-cinch
                z*=1.-cinch*.69
            if part=='arm':
                u=window(.683,1.043,y)
                x=math.copysign((.263+(abs(x)-.271)*(1.-.126*u))-.022*u*window(1.44,1.28,y),x)
                z=(z-.025)*(1.-.242*u)+.025
            if part=='leg':
                z*=1.-.109*window(.264,.518,y)
                x*=1.-.093*window(.307,.549,y)
            z-=.033*window(1.233,1.685,y)
        vert.co=(x,-z,y)
    ob.data.update()
    if not ob.data.vertices or not ob.data.polygons:
        raise ValueError(f"Empty original hunter mesh {name}")


rook()
sail()
flush()
for obj in bpy.context.scene.objects:
    if obj.type=='MESH':fit(obj)
for code in ('CYB','ALI'):
    accessibility(code,.093 if code=='CYB' else .14,12)
    bind(code)
    for obj in bpy.context.scene.objects:
        if obj.type=='MESH' and obj.name.startswith(code+'_'):
            obj.name=('ROO' if code=='CYB' else 'SAI')+obj.name[3:]
bpy.context.view_layer.update()
print("Rigged original pair",sum(len(obj.data.vertices)for obj in bpy.context.scene.objects if obj.type=='MESH'),flush=True)
bpy.ops.wm.save_as_mainfile(filepath=str(art/'Rook and Sail.blend'),compress=True)
output=root/'content'/'original-hunters.glb'
result=bpy.ops.export_scene.gltf(
    filepath=str(output),export_format='GLB',export_yup=True,
    export_animations=False,export_cameras=False,export_lights=False,
    export_skins=True,export_morph=True,export_morph_normal=True,
    export_vertex_color='ACTIVE',export_texcoords=True,
    export_normals=True,export_materials='EXPORT',export_extras=False,export_apply=False)
if 'FINISHED' not in result:
    raise RuntimeError('Original pair export failed')
print(f'{output.name} saved, {output.stat().st_size:,} bytes.')
