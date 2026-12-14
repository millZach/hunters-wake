"""Wind-swept firs and jointed basalt for the station perimeter."""
from array import array
from geometry import Random, V, tube, blender, geom, mesh, tau, sin, cos
from collections import defaultdict

# Groups use the same UV island from the pine twig scan. Keep the directions
# of each spray in 3-D, rather than rotating a tree toward the player.
sprays = defaultdict(lambda: ([], [], array("f")))
shades = ("223b2d", "263d2e", "294234", "243e35", "314835", "3d543a")


def spray(a, b, wing, color, flip):
    verts, faces, coords = sprays[color]
    offset = len(verts)
    # Narrow the distal edge even when projected to a single pixel.
    verts.extend(blender(p) for p in (a-wing, a+wing, b+wing*.57, b-wing*.57))
    faces.append((offset, offset+1, offset+2, offset+3))
    left, right = (.013, .232) if flip else (.232, .013)
    coords.extend((left,.554, right,.554, right,.969, left,.969))


def finish_forest():
    for color, (vertices, indices, coords) in sprays.items():
        tree = mesh("SHORE_needle_"+color, vertices, indices, (32,color))
        uv = tree.data.uv_layers.new(name="Needles")
        uv.data.foreach_set("uv", coords)
    sprays.clear()


def fir(x, h, z, height, near=False):
    random = Random((round(x*92) << 16) ^ round(z*153) ^ round(h*21))
    roll = random.uniform
    up = V((0,1,0))
    wind = V((roll(-.085,.018),0,roll(-.018,.046)))
    root = V((x,h,z))
    def stem(t):
        return root+height*(up*t+wind*(t*t*.52+t*.48))
    bark = (5,random.choice(("4a3c32","483830","463b35","342f29")))
    radius = height*roll(.011,.019)
    if near:
        tube(bark,stem(-.08),stem(.52),radius,7,radius*.62,caps=False)
        tube(bark,stem(.52),stem(.997),radius*.62,6,.011,caps=False)
    else:
        tube(bark,stem(-.08),stem(.98),radius,4,.008,caps=False)
    crown = roll(.12,.39) if near else roll(.065,.27)
    width = height*roll(.136,.234)
    count = random.randint(10,14) if near else random.randint(6,8)
    family = random.randrange(3)
    theta = roll(0,tau)
    for k in range(count):
        t = k/count
        elevation = crown+(.96-crown)*t
        reach = width*(1.-.87*t**1.36)*roll(.78,1.19)
        # Spiral whorls, sparse toward the lower trunk. A few broken boughs
        # are left attached below the living crown on the exposed side.
        spokes = random.randint(4,6) if near else 5
        theta += roll(1.48,2.72)
        for j in range(spokes):
            if random.random() < (.14 if t<.17 else .055):
                continue
            az = theta+tau*j/spokes+roll(-.185,.185)
            d = V((cos(az),0,sin(az)))
            side = V((-d.z,0,d.x))
            length = reach*roll(.64,1.21)
            start = stem(elevation+roll(-.026,.026))
            slope = roll(-.69,-.18)+t*.53
            end = start+length*(d+up*slope)
            rise = height*(.009+.031*t)
            color = shades[min(5,family+int(t*2)+random.randint(0,1))]
            if near:
                if k<count-3:
                    tube(bark,start,end,radius*.21,3,.009,caps=False)
                for side_id in (-1,1):
                    for f in (.18,.47):
                        a = start.lerp(end,f)
                        b = a+length*(d*roll(.28,.53)+side*side_id*roll(.15,.37))
                        b.y += slope*length*.55+roll(-.03,.02)*height
                        half = (up*roll(.097,.205)+side*side_id*.087)*(length+.13)
                        spray(a,b,half,color,side_id==1)
            wing = (.28*up+side*roll(-.18,.18))*(length+height*.029)
            if not near:
                wing*=1.46
                end+=d*length*.14
            spray(start if not near else start.lerp(end,.16),end+up*rise,wing,color,k%2)
            if near and random.random()<.8:
                spray(start.lerp(end,.47),end+up*rise+d*.115,
                      (side*.18+up*.024)*length,color,j%2)
    tip=stem(1.005)
    for i in range(2):
        spray(stem(.77),tip,V((1-i,0,i))*.025*height,shades[family+2],i)
    if near:
        for i in range(random.randint(3,9)):
            p=stem(roll(.068,crown))
            a=roll(0,tau)
            tube(bark,p,p+width*V((.46*cos(a),roll(-.44,.04),.46*sin(a))),.032,4,.007,caps=False)


def basalt(center, scale, seed, small=False):
    # Fracture planes follow a common bedding direction. Sharp cut faces meet
    # narrower weathered bevels along the cap and tidal undercut.
    r=Random(seed)
    n=r.randint(5,8)
    yaw=r.uniform(-.43,.53)
    pattern=[(yaw+tau*(i+r.uniform(-.18,.18))/n, r.uniform(.72,1.24)) for i in range(n)]
    coords=[]
    faces=[]
    cap=[]
    lean=r.uniform(-.24,.07)
    cut=r.uniform(-.25,.12)
    c=V(center)
    for j,(h,rad) in enumerate(((-1.,.82),(-.53,1.04),(.45,.985),(.74,.87),(.85,.72))):
        for i,(a,radius) in enumerate(pattern):
            run=radius*rad*r.uniform(.94,1.06)
            u=run*cos(a)
            v=run*sin(a)
            y=h+u*cut+v*.086+r.uniform(-.094,.094)
            coords.append(c+V(((u+lean*y)*scale[0],y*scale[1],(v+y*.05)*scale[2])))
            if j:
                k=(j-1)*n
                l=(i+1)%n
                faces.append((k+i,k+n+i,k+n+l,k+l))
    cap.append(tuple(reversed(range(4*n,5*n))))
    stone=r.choice(("444743","484e4e","373b39","414747","404546","464944"))
    geom((4,stone),coords,faces,small)
    geom((4,r.choice(("565953","49504a","484c48"))),coords,cap,False)


def talus():
    r=Random(7292602)
    # Keep the fairway and the silhouette of the settlement open.
    for i in range(145):
        x=r.uniform(-46,-20)
        z=r.uniform(-36,35)
        if -12<z<17 or (x>-31 and -17<z<21):
            continue
        scale=r.uniform(.35,3.7)
        basalt((x,-.91,z),(1.21*scale,scale*.78,.84*scale),i*43+14)
        if scale>2.6 and r.random()<.52:
            fir(x,scale*.43-1,z,r.uniform(3.1,8.8),True)
    for i in range(230):
        if i%3==0:
            x,z=r.uniform(22.45,26.2),r.uniform(-32,28)
        else:
            x,z=r.uniform(-23,26),r.choice((-1.,1.))*r.uniform(25.14,29.11)-2
        scale=r.uniform(.25,2.67)
        basalt((x,-.56,z),(scale,scale*.85,scale*.93),i*73+25)
        for j in range(3):
            s=scale*r.uniform(.12,.35)
            basalt((x+r.uniform(-1.9,1.9),-.24,z+r.uniform(-1.9,1.9)),(1.2*s,.73*s,s),i*7+j,True)
