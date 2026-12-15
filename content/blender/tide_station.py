"""Rebuild with tools/build.ps1 -Reexport. No image or video rendering is needed."""
from pathlib import Path
import math
import sys
import bpy

folder = Path(__file__).resolve().parent
sys.path.insert(0, str(folder))
from geometry import marker, flush, set_group
from headland import fjord
from tidelands import tidelands
from causeway import causeway
from coast import finish_forest
from station import deck, details
from outfitting import tide_beacon
from relay import receiver_grille
from actors import kestrel, mantle, equipment
from rig import bind
from heirlooms import hunt_gear
from contact import accessibility

if not bpy.app.background:
    raise RuntimeError("Run with blender -b --factory-startup in a separate process")
bpy.ops.wm.read_factory_settings(use_empty=True)
root = folder.parents[1]
art = root/'out'/'art'
art.mkdir(exist_ok=True,parents=True)
# Character edits can bypass both the scenery generator and its export.
cast_only = '--actors-only' in sys.argv
station_only = '--station-only' in sys.argv
if station_only and cast_only:
    raise ValueError("Choose either --actors-only or --station-only")
if not cast_only:
    set_group("STATION")
    deck()
    set_group("APRON")
    details()
    fjord()
    causeway()
    finish_forest()
    tidelands()
    equipment()
    beacon=(1.8,3.60,-2)
    tide_beacon(beacon)
    receiver_grille(beacon)
    for name, xyz in (
        ('SPAWN_S',(-3,0,16)),('SPAWN_N',(5,0,-20)),
        ('CELL0',(-2,0,11)),('CELL1',(4,0,-15)),('CELL2',(7.5,0,-2)),
        ('CELL3',(-9.65,0,3.51)),('CELL4',(11.65,0,-7.51)),('BEACON',beacon)
    ):
        marker(name, xyz)

if not station_only:
    kestrel()
    mantle()
    hunt_gear()
flush()
# Tailor Kestrel's jacket, limbs and webbing to the narrow shoulder profile.
# Joint pivots follow the same lateral adjustment in rig.skeleton.
for ob in bpy.context.scene.objects:
    if ob.type=='MESH' and ob.name.startswith(('ALI_head','ALI_cape','ALI_gular')):
        # Lift the crown and taper the transition to the anchored gill tips.
        # Both surfaces share this rest-space profile before the skin binds.
        for v in ob.data.vertices:
            t=max(0.,min(1.,(v.co.z-1.278)/.297))
            t=t*t*(3.-2.*t)
            v.co.z+=.059*t
            v.co.y+=.012*t
            v.co.x*=1.-.083*t
        ob.data.update()
    if ob.type=='MESH' and ob.name.startswith('CYB_') and not ob.name.startswith('CYB_head'):
        for v in ob.data.vertices:
            if ob.name.startswith('CYB_glove'):
                # Fit the glove to the neutral wrist before binding all hand hardware.
                v.co.y=.055+(v.co.y-.136)*.94
                v.co.z=.89+(v.co.z-.887)*.915
                v.co.x=math.copysign(.288+(abs(v.co.x)-.282)*.908,v.co.x)
            v.co.x*=.872
        ob.data.update()
if not station_only:
    accessibility("CYB",.088)
    accessibility("ALI",.161,16)
    for prop in ("PRISM","SPUR"):
        accessibility(prop,.038,20)
if not cast_only:
    accessibility("CELL",.097)
    accessibility("COVER",.16)
    accessibility("CRADLE",.048,10)
    for component in ("POD","VANE","LAMELLA","LOCK","EXCHANGE","WELL","SHUTTER"):
        accessibility(component,.026)
    accessibility("CARGO",.132,10)
    accessibility("SERVICE",.144,8)
    accessibility("HOUSES",.15,10)
    accessibility("INTERTIDAL",.08,7)
    accessibility("VAULT",.16,10)
    accessibility("NAVE",.196,10)
if not station_only:
    bind("CYB")
    bind("ALI")

def export(filename, actors):
    bpy.context.view_layer.update()
    for ob in bpy.context.scene.objects:
        hunter = ob.type == 'ARMATURE' or ob.name.startswith(('ALI_', 'CYB_', 'PRISM_', 'SPUR_'))
        ob.select_set(hunter == actors)
    target = root/'content'/filename
    result = bpy.ops.export_scene.gltf(
        filepath=str(target),export_format='GLB',export_yup=True,use_selection=True,
        export_animations=False,export_cameras=False,export_lights=False,
        export_skins=actors,export_morph=True,export_morph_normal=True,
        export_vertex_color="ACTIVE",export_texcoords=True,export_normals=True,
        export_materials='EXPORT',export_extras=False,export_apply=False)
    if 'FINISHED' not in result:
        raise RuntimeError("glTF export failed for "+filename)
    print(f"{filename} saved, {target.stat().st_size:,} bytes.")


bpy.context.preferences.filepaths.save_version=0
if not cast_only:
    scene_file = 'Station.blend' if station_only else 'Tide Station.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(art/scene_file),compress=True)
    export('tide-station.glb',False)
else:
    bpy.ops.wm.save_as_mainfile(filepath=str(art/'Hunters.blend'),compress=True)
if not station_only:
    export('hunters.glb',True)
