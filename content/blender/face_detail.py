"""Eyelid folds, wet line, tapered lashes and a ceramic behind-ear insert."""
from geometry import *


def eyes(side, skin_point, strand):
    brown=(25,'281914')
    x=side*.0312
    # The sclera, iris and pupil have different curvatures. Tuck the limbus
    # just under the lid, above the centre of the palpebral opening.
    center=(x,1.6331,-.12675)
    ellipsoid((26,'f0decf'),center,(.0136,.01193,.01348),36,22)
    ellipsoid((27,'74422a'),(x,1.6342,-.13904),(.00606,.00606,.00188),28,17)
    ellipsoid((27,'170d09'),(x,1.6342,-.14048),(.0035,.00355,.00067),24,14)
    ellipsoid((28,'deb693'),(x-.00211,1.63553,-.14111),(.00043,.00031,.00016),12,8)
    ellipsoid((28,'fdf2da'),(x-.00152,1.63569,-.14118),(.00021,.00031,.00012),10,6)

    def lid(t, upper):
        curve=sin(pi*t)**.81
        px=.017+.0294*t
        py=1.63269+.00133*t+(.00313 if upper else -.00368)*curve
        py+=(-.0005 if upper else -.00021)*sin(t*tau)
        pz=-.14224+.0097*t-.00463*curve
        return V((side*px,py,pz))
    for upper in (True,False):
        rim=[lid(k/40,upper)for k in range(41)]
        # Construct the full wedge of skin from the orbital edge to the
        # conjunctiva. The two end loops converge at the canthi.
        grid=[];faces=[];m=8
        for j,p in enumerate(rim):
            t=j/40
            width=sin(pi*t)**.43
            border=skin_point(p.x,p.y+(.00534 if upper else -.0041)*width,.00022)
            for k in range(m):
                u=k/(m-1)
                q=p.lerp(border,u)
                q.z-=(.0008 if upper else .00057)*sin(pi*u)*width
                grid.append(q)
                if j and k:
                    a=j*m+k
                    faces.append((a-m-1,a-m,a,a-1))
        geom((24,'86523a' if upper else '8f563c'),grid,faces,True)
        def edge(offset):
            return [grid[j*m+offset]for j in range(41)]
        def taper(width):
            return [.00008+width*sin(pi*i/40)**.59 for i in range(41)]
        if upper:
            strand((24,'67362a'),edge(6),taper(.00026),6)
            strand(brown,edge(0),taper(.00037),6)
            for j in range(36):
                t=.16+.82*j/36
                a=lid(t,True)
                flick=V((side*(.00055+.00075*t),.00047,-.001-.00058*t))
                strand(brown,[a,a+flick*.5,a+flick+V((side*.00033,.00067,0))],
                       [.000124,.000086,.000018],4)
        else:
            strand((24,'9c634f'),[p+V((0,.00012,-.00024)) for p in rim],taper(.00019),6)
            strand((24,'804d3b'),edge(6),taper(.00014),5)
    ellipsoid((24,'9a5143'),(side*.0186,1.63272,-.1422),(.00148,.00072,.00049),14,9)


def auricle(side, skin, strand):
    # Behind the pinna, with the cable entering the implant under the hair.
    # Body vertices outside the orbital mesh have not been scaled laterally.
    def contact(y,z,lift=.0019):
        hit=skin.ray_cast((side*.16,y,z),(-side,0,0),.155)[0]
        if hit is None:
            return V((side*.059,y,z))
        return hit+V((side*lift,0,0))
    rail=[contact(y,z,.00173) for y,z in
        [(1.633,-.046),(1.623,-.033),(1.616,-.028),(1.607,-.027),
         (1.597,-.029),(1.587,-.03),(1.575,-.027),(1.565,-.021),(1.559,-.016)]]
    strand((22,'362d28'),rail,[.00337,.0039,.00424,.0047,.00385,.0031,.0029,.0038,.0048],11)
    strand((6,'78614d'),[p+V((side*.0029,0,0))for p in rail],.00085,6)
    for j in (2,6):
        p=rail[j]
        tube((3,'c2b598'),p,p+V((side*.005,0,0)),.00485,16,.00411)
        tube((2,'40362b'),p+V((side*.005,0,0)),p+V((side*.0053,0,0)),.00184,9)
    # Fitted neck plate. Follow the actual local cross section at each height.
    layers=[(1.579,-.028,.002),(1.572,-.024,.007),(1.566,-.023,.010),
            (1.56,-.022,.016),(1.55,-.021,.022),(1.534,-.021,.027),
            (1.519,-.025,.023),(1.503,-.024,.020),(1.491,-.026,.014)]
    points=[];faces=[]
    for j,(y,z,w) in enumerate(layers):
        for i in range(13):
            u=i/6-1
            q=contact(y,z+w*u,.0031+.0007*(1-u*u))
            points.append(q)
            if i and j:
                a=j*13+i
                faces.append((a-14,a-1,a,a-13))
    geom((3,'bcb09a'),points,faces,True)
    for i in (0,12):
        strand((22,'393836'),points[i::13],.00112,7)
    strand((6,'85755d'),[p+V((side*.00044,0,0))for p in points[5::13]],.00082,7)
    for j in (4,5,6):
        p=points[j*13+3]
        tube((22,'484138'),p,p+V((side*.001,0,0)),.00196,12)
        tube((6,'625341'),p+V((side*.001,0,0)),p+V((side*.00144,0,0)),.00121,10)
