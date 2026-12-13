"""A flooded caldera, cloud-wrapped ridges and a sheltered stand of coastal fir."""
from geometry import *


def fir(x,h,z,height,near=False):
    # Each whorl droops independently around the stem. The long edge of the
    # branch alternates with small rising tips to keep a ragged silhouette.
    ink=rng.choice(('1c3128','263935','293a34','222d2a','243329','2d4137','172824'))
    lean=rnd(-.092,.032)
    if near:
        tube((21,'423631'),(x,h-.36,z),(x+lean*height,h+.96*height,z),height*.018,5,.014)
    layers=11 if near else 7
    count=15 if near else 10
    width=height*rnd(.096,.161)
    verts=[];faces=[]
    start=rnd(.085,.225) if near else .015
    for k in range(layers):
        t=k/layers
        y=start+(.936-start)*t
        base=h+height*y
        radius=width*(1.08-.86*t)*rnd(.74,1.14)
        ix=len(verts)
        verts.append((x+height*lean*(y+.075),base+height*(.189-.072*t),z))
        ids=[]
        for i in range(count):
            a=tau*i/count+2.4*k
            r=radius*rnd(.80,1.29) if i%2 else radius*rnd(.26,.58)
            yy=base+height*rnd(-.047,.05)-r*.29
            ids.append(len(verts))
            verts.append((x+cos(a)*r+lean*y*height,yy,z+sin(a)*r))
            if near and i%2:
                # Small sprays at the ends of nearby branches.
                tip=(x+cos(a)*r*1.05+lean*y*height,yy-.054*height,z+sin(a)*r*1.05)
                q=len(verts)-1
                verts.append(tip)
                faces.append((ids[i-1],q,q+1))
        for i,j in enumerate(ids):
            faces.append((ix,ids[(i+1)%count],j))
    geom((5,ink),verts,faces,True)


def field(frequency):
    values=[rng.random()-.5 for _ in range(frequency)]
    def at(u):
        v=(u%1)*frequency
        j=int(v)
        k=v-j
        k=k*k*(3-2*k)
        return values[j%frequency]*(1-k)+values[(j+1)%frequency]*k
    return at


def ridges():
    # Continuous periodic noise gives the caldera a coherent drainage pattern.
    # Keep increasing frequencies progressively smaller towards the skyline.
    for layer,(radius,count,steps) in enumerate([(76,382,13),(132,500,15),(218,610,18)]):
        noise=[field(n) for n in (6,13,27,55,105,195,375)]
        primary=field(8)
        grid=[];faces=[]
        def height(u):
            return sum(g(u)*amp for g,amp in zip(noise,(.245,.136,.081,.053,.031,.019,.012)))
        for i in range(count):
            u=i/count
            a=tau*u
            angle=u+.003*sin(38*a)
            d=radius*(1+.22*primary(u)+.069*sin(5*a+layer))
            for j in range(steps+1):
                t=j/steps
                slope=height(angle+.024*(1-t)+.002*sin(21*t+19*a))
                crest=max(.082,(.128,.205,.265)[layer]+slope)
                s=.57+.43*t
                distance=d*s+radius*(.013*sin(39*a-9*t)+.005*sin(67*a+t*16))
                rock=(sin(13*a+10*t)+.48*sin(38*a-17*t)+.27*sin(91*a+20*t))
                y=-5+(5+d*crest)*(t**1.08)+(.012*radius*rock+rnd(-.36,.36))*sin(pi*t)
                grid.append(V((cos(a)*distance,y,sin(a)*distance)))
        for i in range(count):
            for j in range(steps):
                k=i*(steps+1)+j
                l=((i+1)%count)*(steps+1)+j
                faces.extend([(k,l,l+1),(l+1,k+1,k)])
                if layer==0 and j>=2 and rng.random()<.39 and -.65<grid[k].y<15:
                    p=grid[k].lerp(grid[l],rng.random())
                    fir(p.x,p.y-1.05,p.z,rnd(3.2,8.8)*(1-.23*j/steps))
        geom((4,('343e3b','42494b','4a5053')[layer]),grid,faces,True)


def scarp(origin,tangent,inland,length,scale,bias):
    # Eroded basalt shelves behind the outer columns. Sample the same surface
    # for the planting sites so that the firs hug the irregular rock.
    profile=[field(n) for n in (5,11,29,67)]
    rows=19; columns=136
    verts=[];faces=[]
    for i in range(columns+1):
        u=i/columns
        height=scale*(.94+sum(g(u)*amp for g,amp in zip(profile,(.77,.5,.21,.09))))
        for j in range(rows+1):
            v=j/rows
            t=2*v
            terrace=min(t,1)+.116*sin(3.4*t)
            shelf=2.12*math.tanh(6*(v-.49))
            q=3.25+8.2*v+shelf+3.5*profile[1](u+.038*v)+1.6*profile[2](u-.04*v)+rnd(-.2,.18)
            p=V(origin)+V(tangent)*(length*u)+V(inland)*q
            p.y=-3+height*terrace+3.8*v+1.42*profile[2](u+v*.17)+.6*sin(v*22+u*25)+rnd(-.24,.24)
            verts.append(p)
            if j>=10 and rng.random()<.051:
                fir(p.x,p.y-.85,p.z,rnd(4.,10.6)*bias,True)
            if i and j:
                k=len(verts)-1
                faces.append((k-rows-2,k-1,k,k-rows-1))
    geom((4,'424642'),verts,faces,True)


def fjord():
    set_group("RIDGE")
    ridges()
    set_group("SHORE")
    scarp((20.9,0,-41),(0,0,1),(1,0,0),80,11.1,1.02)
    scarp((-19,0,20),(1,0,0),(0,0,1),56,8.3,.87)
    scarp((-19,0,-24),(1,0,0),(0,0,-1),56,6.5,.84)
    for i in range(82):
        x=rnd(-39,-20);z=rnd(-31,33)
        if abs(z+13)<3 or (abs(z)<20 and x>-32) or abs(z-6.6)<9:continue
        scale=rnd(.65,3.8)
        ellipsoid((4,'3b4343'),(x,-1,z),(1.3*scale,.84*scale,scale),11,7,.21,True)
        if scale>2.8 and rng.random()<.7:
            fir(x,scale*.55-1,z,rnd(3.7,8.6),True)
    # Debris and windblown sedge by the flood line.
    for i in range(260):
        z=rnd(-23,19)
        x=rng.choice([rnd(-14.8,-14.2),rnd(19.7,21)])
        r=rnd(.028,.23)
        ellipsoid((4,'494d42'),(x,.01,z),(r,r*.5,r*.83),5,3,.17,False)
        if i%3:continue
        for _ in range(8):
            dx=rnd(-.17,.17);dz=rnd(-.18,.18)
            geom((9,'62623e'),[(x+dx,.0,z+dz),(x+dx+.034,.0,z+dz),
                (x+dx-.12,rnd(.12,.48),z+dz+dx)],[(0,1,2)])
