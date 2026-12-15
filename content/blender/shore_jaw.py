"""Shorebear muzzle. Split the sculpt at the lips before fitting the teeth."""
from math import atan2, sin, cos, pi
from mathutils import Vector as V
import geometry as g

_SKIN=(17, '594030')
_GUM=(22, '492726')
_THROAT=(22, '1c1216')
_TONGUE=(22, '9f5a52')
_LIP=(22, '221916')
_IVORY=(22, 'd5bb8b')


def _rim(z):
    # The last portion sweeps under the chin, forward of the ruff.
    t=max(0.,min(1.,(z+1.272)/.159))
    return (.784-.005*sin(pi*t)+.018*t**3+
            .009*min(1.,max(0.,(-z-1.272)/.093))**3-
            2.93*max(0.,z+1.114))


def _divide():
    # Geometry batches are in Blender coordinates. Index both halves
    # independently so there is no shared normal across the mouth.
    rim=[]
    for (group,mat),(points,faces,flags) in list(g.groups.items()):
        if group!='BEAR_head' or not points:
            continue
        signed=[p[2]-_rim(.017-p[1]) for p in points]
        if min(signed)>0:
            continue
        halves=[([],[],[]),([],[],[])]
        ids=[{},{}]
        cut={}
        for face,smooth in zip(faces,flags):
            for half in (0,1):
                pts,tris,shading=halves[half]
                table=ids[half]
                poly=[]
                for i,a in enumerate(face):
                    b=face[(i+1)%len(face)]
                    if (signed[a]<0)==bool(half):
                        if a not in table:
                            table[a]=len(pts)
                            pts.append(points[a])
                        poly.append(table[a])
                    if (signed[a]<0)==(signed[b]<0):
                        continue
                    edge=min(a,b),max(a,b)
                    if edge not in cut:
                        t=signed[a]/(signed[a]-signed[b])
                        hit=V(points[a]).lerp(V(points[b]),t)
                        cut[edge]=hit
                        if mat==_SKIN:
                            rim.append(V((hit.x,hit.z,-hit.y)))
                    if edge not in table:
                        table[edge]=len(pts)
                        pts.append(tuple(cut[edge]))
                    poly.append(table[edge])
                if len(poly)>=3:
                    tris.append(tuple(poly))
                    shading.append(smooth)
        g.groups[group,mat]=halves[0]
        g.groups['BEAR_jaw',mat]=halves[1]
    if len(rim)<32:
        raise ValueError('Incomplete shorebear mouth')
    return sorted(rim,key=lambda p:atan2(p.x,p.z+1.202))


def _inside(rim,lower):
    # Fold the lip inward, with a dark return behind the teeth. The
    # perimeter stays welded to the parent sculpt in either pose.
    sign=1 if lower else -1
    n=len(rim)
    center=V((0,.773 if lower else .808,-1.206))
    last=rim
    for width,rise,mat in ((.037,.004,_LIP),(.084,-.001,_LIP),
                           (.21,-.006,_GUM),(.46,-.019,_THROAT),(.86,-.023,_THROAT)):
        row=[p.lerp(center,width)+V((0,rise*sign,0)) for p in rim]
        faces=[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)]
        g.geom(mat,last+row,[f if lower else f[::-1] for f in faces],True)
        last=row
    g.geom(_THROAT,last,[tuple(range(n))[::sign]])
    g.strand(_LIP,rim+[rim[0]],.0033,6)


def _tooth(p,sign,side,radius,length):
    # Enamel runs from a broad elliptical neck into a rounded, hooked end.
    s=V(p)
    path=[s+V((-side*radius*t*.31,sign*length*t,.44*length*t*t))
          for t in (-.32,.07,.51,.83,1.)]
    g.strand(_IVORY,path,[radius*u for u in (1.05,1.,.79,.43,.12)],9)


def split_jaw():
    rim=_divide()
    for lower in (False,True):
        sign=1 if lower else -1
        g.set_group('BEAR_jaw' if lower else 'BEAR_head')
        _inside(rim,lower)
        for side in (-1,1):
            for j in range(3):
                x=side*(.0065+j*.0126)
                z=(-1.307 if lower else -1.325)+.0033*j
                _tooth((x,.781 if lower else .787,z),sign,side,.0068,.012+.003*j)
            z=-1.284 if lower else -1.296
            _tooth((side*(.047 if lower else .064),.78 if lower else .786,z),
                   sign,side,.0128,.039 if lower else .053)
            for j in range(4):
                z=-1.237+j*.023
                _tooth((side*(.073+j*.003),.778+sign*.002,z),sign,side,.008,.013-.0012*j)
        if lower:
            g.ellipsoid(_TONGUE,(0,.773,-1.203),(.058,.025,.084),32,16)
            g.strand(_GUM,[(0,.797,-1.202),(0,.797,-1.226),
                           (0,.791,-1.263)],(.001,.002,.0001),5)
    g.set_group('BEAR_head')
