"""Wind-swept firs and jointed basalt for the station perimeter."""
from array import array
from geometry import Random, V, tube, strand, blender, geom, mesh, tau, sin, cos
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
    """Choose a growth habit per tree, independently of terrain generation."""
    random = Random((round(x*92) << 16) ^ round(z*153) ^ round(h*21))
    roll = random.uniform
    up = V((0,1,0))
    root = V((x,h,z))
    # Exposed crowns have grown away from the same prevailing wind
    # that carries the rain. The sheltered trees have several leaders.
    exposure = random.random()
    snag = exposure < .064
    swept = .064 <= exposure < .311
    cedar = .311 <= exposure < .627
    angle = roll(-.49,.98) if swept else roll(0,tau)
    lean = roll(.174,.334) if swept else roll(.024,.136)
    wind = V((cos(angle),0,sin(angle)))
    across = V((-wind.z,0,wind.x))
    crook = roll(-.071,.071)
    bark = (5,random.choice(("4a3c32","483830","463b35","342f29")))
    radius = height*roll(.011,.020)
    if snag:
        height *= roll(.57,.92)
        bark = (5,random.choice(("918775","67665a","686052")))
    levels = (-.11,.163,.45,.72,.995) if near else (-.09,.49,.993)
    spine = [root+height*(up*t+wind*lean*t*(.313+.687*t)+across*(crook*t*(1.-t)*2.))
             for t in levels]
    def stem(t):
        # Attach limbs to the piecewise trunk actually sent to the GPU.
        j = next((i for i in range(1,len(levels)) if t<=levels[i]),len(levels)-1)
        return spine[j-1].lerp(spine[j],(t-levels[j-1])/(levels[j]-levels[j-1]))
    if near:
        strand(bark,spine,[radius*1.22,radius*.961,radius*.73,radius*.433,
                           radius*(.312 if snag else .077)],6)
    else:
        strand(bark,spine,[radius,radius*.62,radius*.097],4)
    if snag:
        # Shattered tops retain a pale splinter and the stout ends of
        # older limbs. Leave clear space between their last few forks.
        tip=stem(.99)
        tube((5,'a58f6d'),tip,tip+height*(up*.046+.014*across),radius*.311,5,.003)
        for j in range(11 if near else 6):
            a=j*2.4+roll(-.31,.31)
            run=roll(.041,.192)*height
            start=stem(.21+.71*random.random())
            end=start+run*V((cos(a),roll(-.66,.38),sin(a)))
            tube(bark,start,end,radius*.28,4,.009,caps=False)
            if near and j%2:
                tube(bark,start.lerp(end,.72),end+up*.29*run,.017,3,.004,caps=False)
        return
    base = roll(.146,.29) if cedar else roll(.264,.52) if swept else roll(.124,.44)
    span = height*(roll(.231,.321) if cedar else roll(.146,.233))
    count = random.randint(10,14) if near else random.randint(6,8)
    family = random.randrange(2) if cedar else random.randrange(1,4)
    theta = roll(0,tau)
    for k in range(count):
        t = k/count
        elevation = base+(.986-base)*t
        # Long outer curtains on cedar, a narrower conical spruce crown,
        # and a hollow windward face on the most exposed trees.
        profile = 1.-.87*t**(.94 if cedar else 1.43)
        reach = span*profile*roll(.84,1.17)
        spokes = random.randint(4,6) if near else 5
        theta += roll(1.48,2.72)
        for j in range(spokes):
            az = theta+tau*j/spokes+roll(-.207,.207)
            d = V((cos(az),0,sin(az)))
            shelter = d.dot(wind)
            if random.random() < (.154 if t<.17 else .046)+(.43 if swept and shelter<-.42 else 0.):
                continue
            if swept:
                d = (d+wind*roll(.27,.68)).normalized()
            side = V((-d.z,0,d.x))
            length = reach*roll(.77,1.17)*(1.+(.52 if swept else .103)*shelter)
            start = stem(elevation+roll(-.027,.027))
            slope = roll(-.47,-.131)+t*.5
            if cedar:
                slope = roll(-.47,-.214)+t*.216
            if swept:
                slope += .13*shelter
            mid = start+length*(.54*d+up*(.43*slope-.114)+roll(-.095,.095)*side)
            end = start+length*(d+up*slope)
            lift = .057 if cedar else .187
            tip = end+length*(.235*d+up*(lift+.19*t))
            color = shades[min(5,family+int(t*1.72)+random.randint(0,1))]
            if near:
                if k<count-2:
                    if length>.99:
                        strand(bark,[start,mid,end],[.209*radius,.109*radius,.006],3)
                    else:
                        mid=start.lerp(end,.54)
                        tube(bark,start,end,radius*.169,3,.006,caps=False)
                for side_id in (-1,1):
                    for f in (.282,.83,1.28):
                        a = start.lerp(mid,f) if f<1 else mid.lerp(end,f-1.)
                        part = .63-.23*f
                        run = length*part*roll(.83,1.35)
                        hang = roll(.26,.81) if cedar else roll(-.21,.27)
                        b = a+run*(d*roll(.52,.961)+side*side_id*roll(.45,.911))
                        b.y += run*(slope*.48-hang)
                        half = (up*roll(.194,.363)+side*side_id*.23)*(run+height*.011)
                        spray(a,b,half,color,side_id==1)
                spray(mid,tip,(side*.23+up*roll(-.19,.14))*length,color,j%2)
            wing = (up*roll(.219,.358)+side*roll(-.293,.266))*(length+height*.024)
            if not near:
                wing *= 1.37
            spray(start,tip,wing,color,k%2)
    # A short crown spike, with a second leader on spreading cedars.
    tip = stem(1.017)
    for i in range(2):
        spray(stem(.789),tip,V((1-i,0,i))*.033*height,shades[family+2],i)
    if cedar:
        foot=stem(.416)
        bend=stem(.613)+across*.39*span
        head=stem(roll(.82,.958))+across*.56*span
        strand(bark,[foot,bend,head],[radius*.51,radius*.31,.009],4)
        for j in range(12 if near else 6):
            f=roll(.1,.958)
            start=bend.lerp(head,f)
            d=V((sin(j*2.4),0,cos(j*2.4)))
            end=start+(d+up*(f-.67))*span*(.51-.376*f)
            spray(start,end,up*span*(.168-.092*f),shades[family+1],j%2)
    if near:
        for i in range(random.randint(3,8)):
            p=stem(roll(.068,base))
            a=roll(0,tau)
            stub=span*roll(.172,.572)
            tube(bark,p,p+stub*V((cos(a),roll(-.88,.124),sin(a))),.028,4,.006,caps=False)


def broken_shelf(center,scale,seed,small):
    """Weathered blocks along the quay. All distances are engine metres."""
    from intertidal import shell

    rand=Random(seed)
    roll=rand.uniform
    x,y,z=center
    sx,sy,sz=scale
    # A set of inclined joint planes cut through the bank. Rounding is local
    # to their intersections, so the beds have distinct long and short axes.
    course=roll(-.64,.21)
    tilt=roll(-.28,.15)
    step=roll(.09,.35)
    plane=roll(-.27,.19)
    joints=[]
    count=rand.randint(6,10)
    for j in range(count):
        a=course+tau*(j+roll(-.31,.31))/count
        joints.append((cos(a),sin(a),roll(-.23,.31),roll(.77,1.18)))
    stone=rand.choice(("555855","505654","515450","4d524f","565851","5a605c"))
    large=not small and sx>1.13
    n=28 if large else 13
    # Pair each toe break with a weathered shoulder at the top of the bed.
    levels=((-1.12,.81),(-.34,1.),(.08,1.021),(.26,.955),(.335,.982),
            (.49,.944),(.59,.976),(.687,.892),(.741,.824),(.79,.64),
            (.808,.42),(.829,.198))
    if not large:levels=levels[::2]
    pts=[]
    faces=[]
    for j,(height,extent) in enumerate(levels):
        for i in range(n):
            a=tau*i/n+course
            u,v=cos(a),sin(a)
            bounds=[(b-d*height)/max(.01,px*u+pz*v) for px,pz,d,b in joints]
            bounds.sort()
            # Short bevels catch skylight on the fracture boundaries.
            r=extent*(bounds[0]-.031*max(0.,1.-8.*(bounds[1]-bounds[0]))**2)
            r*=1.+.03*sin(8.*a+6.*height)+roll(-.022,.022)
            u*=r
            v*=r
            h=height+tilt*u+.158*v
            # Offset the two sides of a sloping crack, including on the cap.
            fault=u*1.32+.47*v+.126*sin(7.*v+course)+plane
            h+=step*(max(-1.,min(1.,fault*7.))-.25)
            h+=.047*sin(4.4*v-5.2*u+course)+.039*sin(7.*v+3.*height)+roll(-.023,.023)
            pts.append(V((x+(u+.14*h)*sx,y+h*sy,z+(v+.07*h)*sz)))
            if j:
                k=(j-1)*n+i
                l=(j-1)*n+(i+1)%n
                faces.append((k,k+n,l+n,l))
    # Move the whole stone if any edge would stick into the playing area.
    if x>21:
        shift=V((max(0.,21.055-min(p.x for p in pts)),0,0))
    elif z>20:
        shift=V((0,0,max(0.,20.055-min(p.z for p in pts))))
    else:
        shift=V((0,0,min(0.,-24.055-max(p.z for p in pts))))
    pts=[p+shift for p in pts]
    # Close the crown inside the last ring, avoiding a flat n-gon.
    last=len(pts)-n
    top=sum(pts[-n:],V())/n
    top.y+=.033*sy
    pts.append(top)
    faces.extend((last+i,last+n,last+(i+1)%n)for i in range(n))
    geom((4,stone),pts,faces,True)

    if not large:return
    # Stranded barnacles gather on the faces below the last high tide.
    rand.shuffle(faces)
    for face in faces:
        a,b,c=(pts[j] for j in face[:3])
        p=(a+b+c)/3
        if not (.021<p.y<.65) or (p.x<21.16 and -24.16<p.z<20.16):continue
        normal=(b-a).cross(c-a).normalized()
        if -.22<normal.y<.71:
            for _ in range(rand.randint(3,7)):
                root=p+(a-p)*roll(-.15,.38)+(c-p)*roll(-.2,.4)
                shell(root,normal,roll(.012,.033),[rand.random()for _ in range(18)])
            break


def basalt(center, scale, seed, small=False):
    x,_,z=center
    if -20.<x<28. and (x>21. or abs(z+2.)>22.) and scale[0]>.61:
        broken_shelf(center,scale,seed,small)
        return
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
