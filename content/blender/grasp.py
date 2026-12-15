"""Two corrective poses for the shell hands. Positions here are in millimetres.

The hand frame follows the diagonal across the knuckles. Positive axes run
along the open fingers, out of the back of the hand, and toward the thumb.
Keep the original surface topology, including the growth rings on the nails.
"""
import numpy as np
from casque import path_sample
from palms import fingers

# Right hand in Blender coordinates. Reflect the other hand before posing.
_FRAME=np.array(((0.,0.,-1.),(.838,.546,0.),(-.546,.838,0.)))
_FRAME/=np.linalg.norm(_FRAME,axis=1)[:,None]
_WRIST=np.array((405.,65.,678.))


def _unit(v):
    return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1.e-9)


def _paths(i,source):
    # Maintain the web between the first two rows of knuckles. The thumb
    # opposes the long fingers and lies across the first two curled pads.
    if i==4:
        return ([source[0],(44,-3,54),(62,-28,89),(73,-62,107),
                 (77,-78,111),(96,-102,104),(110,-111,88)],
                [source[0],(44,-5,54),(52,-29,87),(41,-69,101),
                 (42,-93,92),(55,-125,64),(80,-139,43)])
    r=(65.,23.,-18.,-56.)[i]
    k=(0.,3.,1.,-6.)[i]
    tip=(0.,1.,-3.,-16.)[i]
    fold=[source[0],source[1],(106,4,r+9),(151,1,r+13),(176,-10,r+17),
          (201,-34,r+20),(213,-56,r+20),(214,-93-tip,r+19),(209,-110-tip,r+17)]
    hold=[source[0],source[1],(106,-3,r+3),(148+k,-27,r+2),(155+k,-57,r),
          (142+k,-91,r),(121,-109-k,r-1),(84-tip,-107-k,r-2),(67-tip,-91-k,r-4)]
    return fold,hold


def _curve(keys):
    # Pair the same anatomical points on each curve and carry the local
    # cross section to the new tangent. All five paths have rounded ends.
    return np.array([path_sample(keys,k/6) for k in range(6*(len(keys)-1)+1)])


def _basis(axis,path):
    # Parallel transport keeps the cross sections of the opposed thumb
    # from flipping as its tangent passes the longitudinal wrist axis.
    tangent=_unit(np.gradient(path,axis=0))
    span=[]
    for t in tangent:
        axis=_unit(axis-t*np.dot(t,axis))
        span.append(axis)
    return np.stack((tangent,np.cross(span,tangent),span),axis=1)


def _closest(p,path):
    # Projection including the small amount of material beyond each pad.
    delta=np.diff(path,axis=0)
    best=np.full(len(p),np.inf)
    segment=np.zeros(len(p),dtype=int)
    fraction=np.zeros(len(p))
    for j,(q,d) in enumerate(zip(path,delta)):
        rel=p-q
        u=np.clip(np.sum(rel*d,axis=1)/(d@d),0.,1.)
        d2=np.sum((rel-u[:,None]*d)**2,axis=1)
        take=d2<best
        best[take]=d2[take]
        segment[take]=j
        fraction[take]=u[take]
    return segment,fraction[:,None],best


def _pose(points,edges=None):
    side=np.sign(points[:,0])
    mirror=np.stack((side,np.ones(len(side)),np.ones(len(side))),axis=1)
    p=(points*mirror*1000.-_WRIST)@_FRAME.T
    candidates=[]
    weights=[]
    for i,knots in enumerate(fingers()):
        rest=(np.array(knots)[:,[0,2,1]]*(1,-1,1)-_WRIST)@_FRAME.T
        fold,held=_paths(i,rest)
        base=_curve(rest)
        seg,t,dist=_closest(p,base)
        def sample(path):
            return (1-t)*path[seg]+t*path[seg+1]
        axis=(1,0,0) if i==4 else (0,0,1)
        def frame(path):
            axes=_basis(axis,path)
            return axes[seg]*(1.-t[:,:,None])+axes[seg+1]*t[:,:,None]
        local=np.einsum('nij,nj->ni',frame(base),p-sample(base))
        def bend(keys):
            curve=_curve(keys)
            return sample(curve)+np.einsum('nji,nj->ni',frame(curve),local)
        candidates.append((bend(fold),bend(held)))
        # Blend influences through the web, then keep adjacent nails
        # independent even where their silhouettes touch in the open pose.
        weights.append(dist)
    weights=np.array(weights)
    softness=np.interp(p[:,0],[37.,93.,132.],[233.,79.,27.])
    weight=np.exp(-(weights-weights.min(axis=0))/softness)
    weight/=weight.sum(axis=0)
    # Diffuse across the connected skin, never across the air between
    # adjacent fingers. This softens the web while preserving each pad.
    if edges is not None:
        a,b=edges.T
        count=np.bincount(a,minlength=len(p))
        for _ in range(33):
            near=np.stack([np.bincount(a,weights=row[b],minlength=len(p)) for row in weight])
            weight=.31*weight+.69*near/np.maximum(1,count)
    moved=np.einsum('in,ijnk->jnk',weight,np.array(candidates))
    blend=np.clip((p[:,0]-22)/56.,0.,1.)
    moved=p+(moved-p)*(blend*blend*(3.-2.*blend))[:,None]
    if edges is not None:
        for _ in range(13):
            for frame in moved:
                mid=np.stack([np.bincount(a,weights=row[b],minlength=len(p)) for row in frame.T],axis=1)
                frame+=.44*(mid/count[:,None]-frame)
    # Let the pads conform to the shared socket, without losing their
    # thickness where the thumb crosses the curled index finger.
    centre=np.array((100.,-62.))
    rays=moved[1,:,:2]-centre
    r=np.linalg.norm(rays,axis=-1)
    target=np.interp(r,[0,18,33,39,52,74,500],[29.4,30.9,32.2,34.1,51,74,500])
    moved[1,:,:2]+=(_unit(rays)*(target-r)[:,None])
    return (moved@_FRAME+_WRIST)*mirror*.001


def grip_keys(ob):
    if not ob.name.startswith('ALI_glove_'):
        return
    points=np.empty(3*len(ob.data.vertices),dtype=np.float32)
    ob.data.vertices.foreach_get("co",points)
    edges=None
    if ob.name.endswith('_494048'):
        pairs=np.empty(2*len(ob.data.edges),dtype=np.int32)
        ob.data.edges.foreach_get("vertices",pairs)
        pairs=pairs.reshape(-1,2)
        edges=np.concatenate((pairs,pairs[:,::-1]))
    ob.shape_key_add(name="Open",from_mix=False)
    for name,pose in zip(("Fold","Grasp"),_pose(points.reshape(-1,3),edges)):
        key=ob.shape_key_add(name=name,from_mix=False)
        key.data.foreach_set("co",pose.astype(np.float32).ravel())
        key.value=0.
