"""Fractured apron in metres. Its bearing surface stays at the motor's y=0."""
from math import ceil
from geometry import V, Random, collider, geom, slab, CON


def split_slab(bound, sites, centre):
    """Clip a bay to the perpendicular bisectors of the other split sites."""
    patch=list(bound)
    for point in sites:
        if point is centre:
            continue
        plane=point-centre
        origin=(point+centre)*.5
        edges=[]
        for a,b in zip(patch,patch[1:]+patch[:1]):
            da,db=(a-origin).dot(plane),(b-origin).dot(plane)
            if da<=0:
                edges.append(a)
            if (da<=0)!=(db<=0):
                edges.append(a.lerp(b,da/(da-db)))
        patch=edges
    return [v for i,v in enumerate(patch) if (v-patch[i-1]).length>.003]


def fault(a,b,bounds,sites):
    # A common keyed polyline defines both sides, even if reached from
    # opposite ends. Formwork joints stay straight between adjacent pours.
    key=lambda p:(round(p.x*1000),round(p.z*1000))
    if key(a)>key(b):
        return list(reversed(fault(b,a,bounds,sites)))
    d=b-a
    length=d.length
    axis=V((-d.z,0,d.x)).normalized()
    n=max(1,ceil(length*10.7))
    rand=Random(str((key(a),key(b))))
    joint=any(abs(a.dot(normal)-offset)<.0002 and abs(b.dot(normal)-offset)<.0002
              for normal,offset in bounds)
    points=[a]
    if joint:
        return [a.lerp(b,j/n) for j in range(n+1)]
    offset=0.
    for k in range(1,n):
        t=(k+rand.uniform(-.21,.21))/n
        radius=min(.096,.214*length*min(t,1.-t))
        offset=.46*offset+rand.uniform(-.712,.712)
        points.append(a.lerp(b,t)+axis*(offset*radius))
    points.append(b)
    # A sharp fracture can fold back across the fan of an acute corner.
    # Preserve the same broken line on both pieces and reduce its amplitude
    # until both crowns are consistently wound and inside the casting.
    centres=sorted(sites,key=lambda c:(c-(a+b)*.5).length)[:2]
    def distinct(path):
        for u,v in zip(path,path[1:]):
            for c in centres:
                if (u-c).cross(v-c).y*d.cross(c-a).y<=.0000001:
                    return False
        for p in path[1:-1]:
            for j,(normal,offset) in enumerate(bounds):
                if (p.dot(normal)-offset)*(1-2*(j%2))<0:
                    return False
        return True
    for _ in range(6):
        if distinct(points):
            return points
        points=[p-axis*(.5*(p-a).dot(axis)) for p in points]
    return [a.lerp(b,j/n) for j in range(n+1)]


def wedge(path,rand,centre):
    # A broken arris above darker, recessed aggregate. Only the crown
    # reaches the contact plane. Keep the two lips apart along the fracture.
    crown=[]
    rim=[]
    skirt=[]
    damage=rand.uniform(.58,1.28)
    for p in path:
        d=(centre-p).normalized()
        width=rand.uniform(.0018,.012)+.016*rand.random()**4
        chip=(rand.uniform(.006,.029)+.062*rand.random()**6)*damage
        fall=rand.uniform(.004,.018)*damage
        crown.append(p+d*(width+chip))
        rim.append(p+d*width-V((0,fall,0)))
        skirt.append(p+d*width-V((0,.046,0)))
    n=len(path)
    cap=[(n,i,(i+1)%n) for i in range(n)]
    band=[(i,n+i,n+(i+1)%n,(i+1)%n) for i in range(n)]
    geom((0,rand.choice(('7d8075','7f8376','858579','808275','81857b'))),crown+[centre],cap)
    geom((0,'675f4e'),crown+rim,band)
    geom((0,'383930'),rim+skirt,band)


def pavement():
    """The inner pour is intact. Freeze and wave damage follow the four edges."""
    collider('apron',(-15,-1.6,-24),(21,0,20))
    slab((0,'242822'),(-15,-1.6,-24),(21,-.042,20))
    geom(CON,[(-13,0,-22),(-13,0,18),(19,0,18),(19,0,-22)],[(0,1,2,3)])
    rand=Random(5189045)
    for origin,run,count in (((-15,0,-24),(0,0,44),17),((21,0,20),(0,0,-44),17),
                             ((-13,0,20),(32,0,0),11),((19,0,-24),(-32,0,0),11)):
        start=V(origin)
        a=V(run)/count
        # Traverse the long side of each bay with the dock on the right.
        b=V((a.z,0,-a.x)).normalized()*2.
        for j in range(count):
            p=start+j*a
            rect=[p,p+a,p+a+b,p+b]
            bounds=[(v.normalized(),q.dot(v.normalized())) for v in (a,b) for q in (p,p+a+b)]
            sites=[]
            for _ in range(rand.randint(2,8)):
                seed=p+a*rand.uniform(.087,.913)+b*rand.uniform(.091,.909)
                if all((seed-v).length>.438 for v in sites):
                    sites.append(seed)
            for site in sites:
                patch=split_slab(rect,sites,site)
                outline=[]
                for v,w in zip(patch,patch[1:]+patch[:1]):
                    outline.extend(fault(v,w,bounds,sites)[:-1])
                wedge(outline,rand,site)
