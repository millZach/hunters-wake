"""Bind the two hunters in Blender. Joint order is also used by the runtime."""
import bpy
from geometry import blender

def skeleton(alien):
    joints=[
        ('pelvis',-1,(0,.866,.062 if alien else .008)),
        ('spine',0,(0,1.061,.041 if alien else .014)),
        ('chest',1,(0,1.26,-.009)),
        ('neck',2,(0,1.436,-.035)),
        ('head',3,(0,1.6 if alien else 1.545,-.104 if alien else -.045)),
    ]
    for side in (-1,1):
        first=len(joints)
        suffix='.R' if side<0 else '.L'
        joints.extend([
            ('clavicle'+suffix,2,(side*.082,1.397,0)),
            ('upper_arm'+suffix,first,(side*(.251 if alien else .198),1.375,-.008)),
            ('forearm'+suffix,first+1,(side*(.353 if alien else .262),1.076 if alien else 1.13,.064 if alien else .022)),
            ('hand'+suffix,first+2,(side*(.405 if alien else .288),.678 if alien else .89,-.065 if alien else -.055))
        ])
    for side in (-1,1):
        first=len(joints)
        suffix='.R' if side<0 else '.L'
        joints.extend([
            ('thigh'+suffix,0,(side*.112,.873,.08 if alien else .009)),
            ('lower_leg'+suffix,first,(side*(.201 if alien else .129),.555 if alien else .478,-.091 if alien else -.042)),
            ('ankle'+suffix,first+1,(side*(.187 if alien else .143),.296 if alien else .118,.155 if alien else .024)),
            ('foot'+suffix,first+2,(side*(.216 if alien else .144),.085 if alien else .055,-.027 if alien else -.098))
        ])
    if not alien:
        joints=[(name,parent,(x*.872,y,z)) if i>=5 else (name,parent,(x,y,z))
                for i,(name,parent,(x,y,z)) in enumerate(joints)]
    return joints


def transition(y,center,width,upper,lower):
    t=max(0.,min(1.,.5+.5*(y-center)/width))
    t=t*t*(3-2*t)
    return [(upper,t),(lower,1-t)]


def weights(tag,p,alien):
    x,y,z=p.x,p.z,-p.y
    left=x>0
    if tag=='head':
        # The tip of the casque lies below the jaw hinge. Both the
        # mandible and the eye rims belong to the same rigid shell.
        if alien:
            height=transition(y,1.546,.038,4,3)[0][1]
            shell=transition(-z,.154,.052,4,3)[0][1]
            head=1-(1-height)*(1-shell)
            return [(4,head),(3,1-head)]
        return transition(y,1.526,.038,4,3)
    if tag=='gular':
        # Blend the mobile throat behind the jaw into the sternum.
        neck=transition(y,1.455,.096,3,2)[0][1]
        head=transition(y,1.532,.085,4,3)[0][1]
        return [(4,head),(3,neck*(1-head)),(2,(1-neck)*(1-head))]
    if tag=='cape':
        # The long anterior rays turn with the face. Those over the
        # clavicle anchor closer to the torso to avoid folding into the arm.
        side=max(0.,min(1.,(abs(x)-.106)/.131))
        return transition(y,1.483+.18*side,.173-.043*side,4,2)
    if tag=='cuff':
        return [(11 if left else 7,1.)]
    if tag in ('arm','glove'):
        i=9 if left else 5
        if y>1.34:return transition(y,1.415,.061,i,i+1)
        if y>(.86 if alien else 1.006):
            return transition(y,1.076 if alien else 1.13,.073,i+1,i+2)
        if not alien and tag=='arm' and y>.891:return [(i+2,1.)]
        return transition(y,.678 if alien else .881,.036 if alien else .028,i+2,i+3)
    if tag=='leg':
        i=17 if left else 13
        if y>.763:return transition(y,.866 if alien else .865,.096 if alien else .066,0,i)
        if y>(.405 if alien else .275):
            return transition(y,.555 if alien else .478,.078,i,i+1)
        if not alien or y>.166:
            return transition(y,.296 if alien else .118,.043,i+1,i+2)
        return transition(y,.102,.036,i+2,i+3)
    if tag=='belt':return [(0,1)]
    if y>1.42:return transition(y,1.513,.072,3,2)
    if y>1.15:return transition(y,1.246,.132,2,1)
    return transition(y,1.072,.125,1,0)


def bind(code):
    alien=code=='ALI'
    joints=skeleton(alien)
    skeleton_data=bpy.data.armatures.new(code+' skeleton')
    rig=bpy.data.objects.new(code+' skeleton',skeleton_data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bones=[]
    for i,(name,parent,pivot) in enumerate(joints):
        bone=skeleton_data.edit_bones.new(f'UT{i:02}_{name}_{code}')
        bone.head=blender(pivot)
        nxt=next((j[2] for j in joints if j[1]==i),None)
        if nxt is None:
            x,y,z=pivot
            nxt=(x,y+.13,z) if i==4 else (x,y-.105,z-.06) if i in (8,12) else (x,.038,-.215)
        bone.tail=blender(nxt)
        if parent>=0:bone.parent=bones[parent]
        bones.append(bone)
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.select_set(False)
    for ob in list(bpy.context.scene.objects):
        if ob.type!='MESH' or not ob.name.startswith(code+'_'):continue
        tag=ob.name.split('_')[1]
        if alien and tag=='glove':
            from grasp import grip_keys
            grip_keys(ob)
        ob.parent=rig
        modifier=ob.modifiers.new('Hunter skin','ARMATURE')
        modifier.object=rig
        groups=[ob.vertex_groups.new(name=f'UT{i:02}_{name}_{code}') for i,(name,_,_) in enumerate(joints)]
        batches={}
        for v in ob.data.vertices:
            for index,weight in weights(tag,v.co,alien):
                if weight>.0005:
                    batches.setdefault((index,round(weight,4)),[]).append(v.index)
        for (index,weight),indices in batches.items():
            groups[index].add(indices,weight,'REPLACE')
