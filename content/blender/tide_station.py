"""Rebuild with tools/build.ps1 -Reexport. No image or video rendering is needed."""
from pathlib import Path
import sys
import bpy

folder = Path(__file__).resolve().parent
sys.path.insert(0, str(folder))
from geometry import marker, flush, set_group
from headland import fjord
from causeway import causeway
from coast import finish_forest
from station import deck, details
from actors import kestrel, mantle, equipment
from rig import bind
from contact import accessibility

if not bpy.app.background:
    raise RuntimeError("Run with blender -b --factory-startup in a separate process")
bpy.ops.wm.read_factory_settings(use_empty=True)
root = folder.parents[1]
art = root/'out'/'art'
art.mkdir(exist_ok=True,parents=True)
set_group("STATION")
deck()
set_group("APRON")
details()
fjord()
causeway()
finish_forest()
kestrel()
mantle()
equipment()
flush()
# Tailor Kestrel's jacket, limbs and webbing to the narrow shoulder profile.
# Joint pivots follow the same lateral adjustment in rig.skeleton.
for ob in bpy.context.scene.objects:
    if ob.type=='MESH' and ob.name.startswith('CYB_') and not ob.name.startswith('CYB_head'):
        for v in ob.data.vertices:
            v.co.x*=.872
        ob.data.update()
for prefix,radius in (('CYB',.088),('ALI',.107),('CELL',.097),('COVER',.16)):
    accessibility(prefix,radius)
bind("CYB")
bind("ALI")
for name, xyz in (
    ('SPAWN_S',(-3,0,16)),('SPAWN_N',(5,0,-20)),
    ('CELL0',(-2,0,11)),('CELL1',(4,0,-15)),('CELL2',(7.5,0,-2))
):
    marker(name, xyz)

# Keep working copies private. The interchange file contains geometry and markers only.
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(art/'Tide Station.blend'),compress=True)
target = root/'content'/'tide-station.glb'
result = bpy.ops.export_scene.gltf(
    filepath=str(target),export_format='GLB',export_yup=True,
    export_animations=False,export_cameras=False,export_lights=False,
    export_skins=True,export_vertex_color="ACTIVE",export_texcoords=True,export_normals=True,
    export_materials='EXPORT',export_extras=False,export_apply=False)
if 'FINISHED' not in result:
    raise RuntimeError("glTF export failed")
print(f"Station saved, {target.stat().st_size:,} bytes.")
