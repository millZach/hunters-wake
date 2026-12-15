"""Build and inspect the shared island library in an empty Blender process."""
import sys
from pathlib import Path
import bpy

if not bpy.app.background:
    raise RuntimeError("Build the island with blender -b")
folder=Path(__file__).resolve().parent
sys.path.insert(0,str(folder))
from geometry import flush
import woodland
import shorebear
import gloam
import fieldcamp
import tideglass
import rainbreak
import orrery
import hall_steps
import bower

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
root=folder.parents[1]
art=root/'out'/'art'
art.mkdir(parents=True,exist_ok=True)

woodland.build()
shorebear.build()
fieldcamp.build()
tideglass.build()
rainbreak.build()
orrery.build()
hall_steps.build()
bower.build()
gloam.build()
flush()
bpy.context.view_layer.update()
# Keep all origins local in the export. Instances on the island are laid
# out by the shared world seed instead of duplicating any Blender meshes.
target=root/'content'/'wilds.glb'
result=bpy.ops.export_scene.gltf(
    filepath=str(target),export_format='GLB',export_yup=True,
    export_animations=False,export_skins=False,export_cameras=False,
    export_lights=False,export_texcoords=True,export_normals=True,
    export_materials='EXPORT',export_extras=False,export_apply=False)
if 'FINISHED' not in result:raise RuntimeError('Island glTF export failed')
# Space out the assets in the editable model library so it opens cleanly.
group={}
for ob in bpy.context.scene.objects:
    if ob.type!='MESH':continue
    name=ob.name.split('_')[0]
    if name=='CACHE':name+='_'+ob.name.split('_')[1]
    if name.startswith(('FIR','PINE','SNAG','CEDAR')):name=name[:-1]
    idx=group.setdefault(name,len(group))
    ob.location.x+=(idx%6-2)*14
    ob.location.y+=(idx//6-2)*14
    ob.select_set(False)
bpy.ops.wm.save_as_mainfile(filepath=str(art/'Wild Island.blend'),compress=True)
print('Island groups',list(group.keys()))
print(f"{target.name} saved, {target.stat().st_size:,} bytes.")
