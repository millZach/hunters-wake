"""Sculpt a continuous hand from the wrist to the five fingertips.

The modelling field is in millimetres. Only the final watertight skin and
small keratin details enter the game. There is no runtime meshing.
"""
from functools import lru_cache
import numpy as np
from geometry import V, geom, strand, sin, cos, tau, pi
from casque import path_sample


class Skin:
    def __init__(self):
        self.step=3.2
        self.axes=[np.arange(a,b,self.step) for a,b in
                   [(264,529),(329,794),(-224,61)]]
        self.distance=np.full([len(a)for a in self.axes],64.)

    def add(self,a,b,r0,r1,blend,stretch=(1.,1.,1.)):
        """Union a tapered capsule with the existing surface in its local bounds."""
        a,b,stretch=map(np.asarray,(a,b,stretch))
        pad=(max(r0,r1)+blend+4)*stretch
        lo=np.minimum(a,b)-pad
        hi=np.maximum(a,b)+pad
        box=tuple(slice(np.searchsorted(axis,u),np.searchsorted(axis,v))
                  for axis,u,v in zip(self.axes,lo,hi))
        xyz=np.ix_(*(axis[indices]for axis,indices in zip(self.axes,box)))
        delta=(b-a)/stretch
        offset=[(p-q)/s for p,q,s in zip(xyz,a,stretch)]
        t=np.clip(sum(d*p for d,p in zip(delta,offset))/max(1.e-8,delta@delta),0.,1.)
        dist=np.sqrt(sum((p-t*d)**2 for p,d in zip(offset,delta)))-r0-(r1-r0)*t
        old=self.distance[box]
        join=np.maximum(0.,blend-np.abs(dist-old))
        old[:]=np.minimum(old,dist)-.25*join**2/blend

    def ball(self,center,radii,blend=6):
        r=min(radii)
        self.add(center,center,r,r,blend,np.asarray(radii)/r)

    def trace(self):
        # Surface nets. One vertex in each straddling cell, at the centroid
        # of its edge intersections. Each sign change makes a single quad.
        field=self.distance
        neg=field<0
        ids=np.arange(field.size).reshape(field.shape)
        cells=[];positions=[]
        for axis in range(3):
            i=np.nonzero(np.diff(neg,axis=axis))
            j=list(i)
            j[axis]=j[axis]+1
            t=field[i]/(field[i]-field[tuple(j)])
            edge=np.array(i,dtype=float)
            edge[axis]+=t
            y,z=(ids.strides[(axis+k)%3]//ids.itemsize for k in (1,2))
            base=ids[i]
            loop=np.array([base-y-z,base-z,base,base-y]).T
            loop[~neg[i]]=loop[~neg[i],::-1]
            cells.append(loop)
            positions.append(edge.T)
        corners=np.vstack(cells)
        samples=np.vstack(positions)
        indices=np.unique(corners,return_inverse=True)[1].reshape(-1,4)
        flat=indices.ravel()
        weights=np.bincount(flat)
        pos=np.stack([np.bincount(flat,weights=np.repeat(column,4))/weights
                      for column in samples.T],axis=1)
        pos=pos*self.step+np.array([a[0]for a in self.axes])
        # A short relaxation removes voxel stair steps on the pads.
        for _ in range(2):
            neighbours=np.roll(indices,1,axis=1).ravel()
            smooth=np.stack([np.bincount(flat,weights=column[neighbours])/weights
                             for column in pos.T],axis=1)
            pos=.61*pos+.39*smooth
        return pos*.001,indices


def fingers():
    # Independent arcs through the metacarpals and three finger joints.
    for j in range(4):
        x=374+21.5*j
        z=-126+33*j
        length=(.932,1.,.966,.823)[j]
        width=(.973,1.,.929,.816)[j]
        curl=(31,44,61,70)[j]
        fan=(j-1.53)*10.8
        yield [(399+.28*(x-390),659,z*.62-24,22*width),
               (x,604,z,23.8*width),(x+fan,572,z-6,20.6*width),
               (x+fan+3,598-77*length,z-22,17.1*width),
               (x+fan+3,598-104*length,z-32,18.5*width),
               (x+fan-5,594-134*length,z-40,15.*width),
               (x+fan-12,592-156*length,z-43,16.2*width),
               (x+fan-curl*.67,591-193*length,z-45,12*width),
               (x+fan-curl,590-208*length,z-38,11*width)]
    yield [(407,657,-88,27),(376,634,-110,29),(343,608,-132,25),
           (318,575,-149,21),(313,558,-155,21.7),(310,534,-162,16),
           (319,514,-171,13)]


@lru_cache(maxsize=1)
def skin():
    sculpt=Skin()
    # The carpal arch flares towards the knuckles. Connect the knuckle bases
    # with a narrow, soft web and let it taper between the separate digits.
    sculpt.ball((405,657,-65),(34,69,44))
    sculpt.ball((408,613,-72),(31,55,64),11)
    sculpt.ball((387,609,-112),(28,45,34),9)
    sculpt.ball((431,609,-35),(23,42,29),11)
    paths=list(fingers())
    for j,knots in enumerate(paths):
        curve=[path_sample(knots,k/3) for k in range(3*(len(knots)-1)+1)]
        for k,(a,b) in enumerate(zip(curve,curve[1:])):
            sculpt.add(a[:3],b[:3],a[3],b[3],8.1 if k<5 else 2.6)
        if j<3:
            p,q=knots[2],paths[j+1][2]
            sculpt.ball(((p[0]+q[0])*.5,574-(j==1)*6,(p[2]+q[2])*.5),(14,31,22),8)
        else:
            sculpt.ball((349,588,-129),(24,24,19),11)
        # An extensor from the wrist over the broad, asymmetrical knuckle.
        if j!=4:
            x,y,z,r=knots[1]
            a=(434+.86*j,683,-91+j*18)
            b=(x+r*.82,y+14,z+2)
            sculpt.add(a,b,4.76,6.44,7)
            sculpt.ball((x+r*.58,y,z),(12,21,16),6)
    points,faces=sculpt.trace()
    edges=np.stack((faces,np.roll(faces,-1,axis=1)),axis=-1).reshape(-1,2)
    count=np.unique(np.sort(edges,axis=1),axis=0,return_counts=True)[1]
    if np.any(count!=2) or len(points)-len(count)+len(faces)!=2:
        raise ValueError("Check the finger webs for pinching or gaps")
    return points,faces


def grasp(s):
    import geometry as g
    old=g.prefix
    g.set_group("ALI_glove")
    try:
        _hand(s)
    finally:
        g.set_group(old)


def _hand(s):
    vertices,faces=skin()
    if s<0:faces=faces[:,::-1]
    geom((31,'494048'),(vertices*[s,1,1]).tolist(),faces.tolist(),True)
    for j,path in enumerate(fingers()):
        def at(t):
            x,y,z,r=path_sample(path,t)
            return V((s*x*.001,y*.001,z*.001)),r*.001
        # Hard growth continues over the soft distal pad. The rim and
        # growth grooves run down the length of the curved nail.
        end=len(path)-1
        pad,r=at(end)
        joint=at(end-.87)[0]
        axis=(pad-joint).normalized()
        up=V((s*.75,-.31,-.54))
        side=axis.cross(up).normalized()
        up=side.cross(axis)
        rings=[]
        for i in range(18):
            t=i/17
            height=(.63-.38*t)*r
            radius=(1.-.897*t**1.42)*r
            center=pad+axis*(.035*t-.011)+up*height
            row=[]
            for k in range(18):
                a=tau*k/18
                ridge=1+.065*sin(7*a+t*.83)
                row.append(center+radius*ridge*(.53*cos(a)*up+.93*sin(a)*side))
            rings.append(row)
        faces=[(a*18+k,a*18+(k+1)%18,(a+1)*18+(k+1)%18,(a+1)*18+k)
               for a in range(17)for k in range(18)]
        faces.append(tuple(range(306,324)))
        geom((29,'79624d'),[p for row in rings for p in row],faces,True)
        strand((31,'695046'),rings[3]+rings[3][:1],.00066,5)
        # Fine lateral skin creases over the bent knuckles. Vary their
        # separation instead of marking joints with disks.
        for n in ((2,4,6) if j<4 else (2,4)):
            base,r=at(n)
            tangent=(at(n+.21)[0]-at(n-.21)[0]).normalized()
            lateral=V((s*.78,0,-.42)).cross(tangent).normalized()
            back=tangent.cross(lateral)
            for k in (-1,0,1):
                fold=[]
                for t in range(17):
                    a=(t-8)*.141
                    p=base+tangent*r*(k*.302+.09*cos(3*a+n))
                    fold.append(p+r*(1.016-.036*abs(k))*(back*cos(a)+lateral*sin(a)))
                strand((31,'32282a') if k==0 else (31,'5b4744'),fold,
                       [.00013+.00081*sin(pi*i/16)for i in range(17)],5)
