"""Surface construction in metres. Rigid hardware is kept off soft-joint folds."""
from geometry import *
from pathlib import Path
import json
from face_detail import eyes, auricle, vertebrae

parts=json.loads((Path(__file__).with_name('parts')/'kestrel.json').read_text())
SKIN=(24,'a3684e')
HAIR=(25,'231d1c')
WEB=(17,'383735')
TRIM=(6,'675c4e')


def curved_panel(mat,path,width,axis=(1,0,0),edge=None):
    path=list(map(V,path));vs=[];fs=[]
    for i,p in enumerate(path):
        tangent=(path[min(i+1,len(path)-1)]-path[max(i-1,0)]).normalized()
        u=V(axis)
        u=(u-tangent*u.dot(tangent)).normalized()
        vs.extend((p-u*width/2,p+u*width/2))
        if i:fs.append((2*i-2,2*i-1,2*i+1,2*i))
    geom(mat,vs,fs,True)
    if edge:
        for j in range(2):strand(edge,vs[j::2],.0019,5)


def contour(v):
    # Sculpt in head space before subdivision. Blend each change through
    # adjacent loops without moving the tear ducts or separating the lips.
    x,y,z=v
    if z>-.027 or y<1.495:return v
    fade=min(1.,(-.027-z)/.085)*min(1.,(y-1.495)/.026)
    def falloff(a,b,w,h):
        return math.exp(-((abs(x)-a)/w)**2-((y-b)/h)**2)*fade
    bridge=falloff(0,1.612,.0081,.025)
    tip=falloff(0,1.600,.0125,.0102)
    wing=falloff(.0133,1.595,.0085,.0064)
    mouth=falloff(0,1.565,.036,.0191)
    groove=falloff(.021,1.586,.0041,.009)
    arch=falloff(.031,1.646,.021,.0062)
    hollow=falloff(.041,1.579,.018,.017)
    malar=falloff(.041,1.609,.018,.012)
    chin=falloff(.005,1.54,.026,.0094)
    jaw=falloff(.044,1.554,.032,.033)
    # Crisp bridge, lean cheeks, softened lower lid and slightly asymmetric
    # nasolabial folds. All heights are in the same metres as the eyelid rig.
    brow=falloff(.021,1.644,.0191,.0079)
    fold=falloff(.017+.33*max(0,1.596-y),1.58,.00365,.0154)
    subnasal=falloff(.008,1.589,.017,.0035)
    temple=falloff(.064,1.645,.014,.024)
    philtrum=falloff(0,1.581,.0037,.007)
    cup=falloff(0,1.554,.024,.00356)
    z+=.00483*mouth+.00397*hollow+.00154*groove+.00042*chin
    z+=.0013*fold+.0027*subnasal+.0011*philtrum+.00191*cup+.0009*temple
    z-=.0054*bridge+.00489*tip+.00105*wing+.00105*arch+.00462*malar+.00128*brow
    y+=.00131*tip-.00121*chin+.00089*malar+.00179*mouth-.0007*brow
    y+=math.tanh(x/.012)*(.00051*mouth+.00046*arch)
    # Round the lip line instead of dragging the mouth corners down.
    y+=.0022*falloff(.022,1.569,.008,.007)
    z-=.00116*falloff(.009,1.564,.015,.004)
    z-=.00147*falloff(.0076,1.573,.0082,.0042)
    z+=.00049*falloff(.024,1.568,.0055,.0039)
    y+=.00084*falloff(.0079,1.575,.0089,.0037)
    y-=.00078*falloff(.021,1.575,.0061,.0038)
    # Flatten the infraorbital shelf and soften the edge of the cheek.
    z-=.00124*falloff(.029,1.623,.023,.0056)
    z+=.00089*falloff(.05,1.611,.016,.009)
    x*=1.-.133*jaw+.059*mouth-.102*wing-.036*hollow+.039*malar
    x+=.00049*tip-.00066*bridge+.00061*mouth
    return (x,y,z)


def neck_rings(head):
    """Extend the open perimeter of the face mesh under the coat.

    Share vertices through the junction for uninterrupted curvature and an
    unbroken shadow in profile. Generate new rings in the perimeter order.
    """
    edges=set()
    for face in head['f']:
        for i,b in enumerate(face):
            a=face[i-1]
            if (b,a) in edges:edges.remove((b,a))
            else:edges.add((a,b))
    if len(edges)!=48 or any(head['v'][i][1]>1.49 for i,_ in edges):
        raise ValueError("Unexpected boundary of the head mesh")
    original=[contour(v)for v in head['v']]
    points=original[:]
    faces=list(head['f'])
    last={i:i for i,_ in edges}
    ring=sorted(edges)
    for j in range(1,6):
        current={};t=j/5
        for i,_ in ring:
            x,y,z=original[i]
            a=math.atan2(x*.68,-z-.023)
            front=max(0.,cos(a))
            h=.0057*math.exp(-((abs(a)-.57)/.164)**2)
            x=x*(1.-t)+t*(.128+h)*sin(a)
            y=y*(1.-t)+t*(1.379+.019*front)
            z=z*(1.-t)+t*(-.025-(.079+h)*cos(a))
            current[i]=len(points)
            points.append((x,y,z))
        for a,b in ring:
            faces.append((last[b],last[a],current[a],current[b]))
        last=current
    return points,faces


def face():
    # Derived CC0 facial topology. Mouth and eye rims retain full resolution.
    head=parts['face']
    points,faces=neck_rings(head)
    # The source's conversion to forward -Z reversed the winding. Reverse
    # both the polygons and their UV corners once, before subdivision.
    ob=mesh("CYB_head_24_Pigment",[blender(v)for v in points],
            [f[::-1] for f in faces],SKIN,[True]*len(faces))
    layer=ob.data.uv_layers.new(name='Head')
    for poly,coords in zip(ob.data.polygons,head['uv']):
        if coords:
            for i,uv in zip(poly.loop_indices,reversed(coords)):
                layer.data[i].uv=uv
    color=ob.data.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
    for i,rgb in enumerate(head['rgb']):
        color.data[i].color=tuple((c/255)**2 for c in rgb)+(1,)
    for i in range(len(head['rgb']),len(points)):
        color.data[i].color=(.203,.088,.047,1.)
    # Smooth only the face before binding. Preserve the fine orbital and lip loops.
    bpy.context.view_layer.objects.active=ob
    ob.select_set(True)
    mod=ob.modifiers.new("Facial contours","SUBSURF")
    mod.levels=1
    bpy.ops.object.modifier_apply(modifier=mod.name)
    ob.select_set(False)
    # Intersect the actual smoothed surface for roots, brows and temples.
    # This also keeps the fine hair details attached after facial proportion edits.
    from mathutils.bvhtree import BVHTree
    skin=BVHTree.FromPolygons([(v.co.x,v.co.z,-v.co.y) for v in ob.data.vertices],
                              [tuple(p.vertices) for p in ob.data.polygons])
    def skin_point(x,y,lift):
        q=skin.ray_cast((x,y,-.34),(0,0,1),.31)[0]
        if q is None:
            raise ValueError("No surface at the brow")
        return q+V((0,0,-lift))
    for side in (-1,1):
        eyes(side,skin_point,strand,skin,ob.data)
        # Brows follow the orbital ridge. Keep a thin copper accent at the temple.
        rand=Random(791+side)
        def brow(t,offset=0,lift=.00031):
            x=.0106+.046*t
            y=1.64472+.00538*sin(t*2.33)-.00418*t**4+.00046*side*t+offset
            return skin_point(side*x,y,lift)
        for i in range(364):
            t=rand.uniform(.0,1.)
            q=t**1.5
            slope=.013+.064*t+rand.uniform(.006,.026)
            root=rand.gauss(-.00134,.00112)*(1.-.79*q)
            span=rand.uniform(.00241,.00445)*(1.-.83*q)
            radius=rand.uniform(.000082,.000164)*(1.-.48*q)
            strand((25,rand.choice(('443024','35241a','251914','3c2c20'))),
                   [brow(t,root,.000079),brow(t+slope*.43,root+span*.66,.00054),
                    brow(t+slope,root+span,.00027)],
                   [radius,radius*.81,.000015],3)
        # Fine inlaid copper trace between the outer brow and a small implant.
        trace=[skin_point(side*(.052+.013*t/18),1.628-.0028*sin(t*pi/18)+.005*t/18,.00039)
               for t in range(19)]
        strand((6,'966e52'),trace,[.00019+.00026*t/18 for t in range(19)],6)
        pt=trace[-1]
        ellipsoid((6,'77634c'),pt,(.0023,.0029,.003),14,9)
        ellipsoid((23,'c89051'),pt+V((side*.00103,0,-.0032)),(.00063,.00117,.00043),10,6)
        auricle(side,skin,strand)
    # Dark mouth interior is visible through the lip line in profile.
    ellipsoid((24,'381a16'),(.0005,1.5693,-.147),(.0211,.0046,.0051),28,12)
    vertebrae(skin,strand)
    hair(skin)


def hair(skin):
    origin=V((0,1.644,-.046))
    def edge(a):
        # Curved roots with a shallow widow's peak and two low temples.
        return (1.59-.483*cos(a)+.026*cos(4*a)+.018*cos(11*a+.58)
                -.157*abs(sin(a))**4-.048*math.exp(-((abs(a)-.81)/.24)**2)
                +.0061*sin(57*a)+.014*sin(23*a)+.0085*cos(35*a+.7))
    def surface(direction,raise_by):
        d=direction.normalized()
        hit=skin.ray_cast(origin,d,.225)[0]
        if hit is None:hit=origin+d*.087
        return hit+d*raise_by
    def at(a,t,extra):
        return surface(V((sin(t)*sin(a),cos(t),-sin(t)*cos(a))),extra)
    n=184
    vs=[];fs=[];uv=[]
    for j in range(33):
        for i in range(n):
            a=tau*i/n-pi
            t=(j+.05)/32.05*edge(a)
            taper=max(0,min(1,(abs(a)-.89)*1.86))
            vs.append(at(a,t,-.00034+.00146*min(1,(32-j)*.18)))
            uv.append((.052+.788*(1-(j/32)**(4-2*taper)),.12+.86*taper))
            if j:
                l=(j-1)*n+i;k=(j-1)*n+(i+1)%n
                fs.append((l,k,k+n,l+n))
    fs.append(tuple(range(n)))
    # Carry the coverage and stubble length over the scalp. The colour at
    # the parting stays near the roots of the individual braids.
    cap=mesh('CYB_head_25_Scalp',[blender(v)for v in vs],fs,(25,'3e2a20'),[True]*len(fs))
    tex=cap.data.uv_layers.new(name='Root')
    for p in cap.data.polygons:
        for k in p.loop_indices:
            u,v=uv[cap.data.loops[k].vertex_index]
            tex.data[k].uv=(u,1.-v)
    rand=Random(1924)
    for i in range(1108):
        a=rand.uniform(-1.97,1.97)
        t=edge(a)
        start=rand.uniform(-.036,.021)+.014*max(0,abs(a)-.84)
        length=rand.uniform(.024,.053)
        path=[at(a+.031*sin(k*.87+i)+.014*k*(1 if a>0 else -1),
                 t+start-length*k,.00031+.00033*k) for k in range(5)]
        strand((25,rand.choice(('211815','2a1b16','31201b'))),path,
               [.000016,.000049,.000068,.00013,.000068],3)
    # Strays lie along the wet temples. Broader, flatter plaits leave
    # a fine track of scalp between the rows at the front of the head.
    for side in (-1,1):
        for j in range(83):
            a=side*rand.uniform(.65,1.49)
            t=edge(a)-rand.uniform(.004,.082)
            length=rand.uniform(.06,.373)
            path=[at(a+side*(.042*i/10+.029*sin(i*.76+.23*j)),t+length*i/10,
                     .0003+.00041*sin(pi*i/10))for i in range(11)]
            strand(HAIR,path,[.00009*(1-.86*i/10)for i in range(11)],3)
    # Sparse wisps cling to wet skin beyond the main hairline. Vary the
    # length and curvature by clump instead of cutting a continuous edge.
    for _ in range(154):
        a=rand.uniform(-1.1,1.1)
        t=edge(a)-.042
        wave=rand.uniform(.034,.113)
        length=rand.uniform(.05,.138)+.073*abs(a)
        sense=1 if a>0 else -1
        for j in range(rand.randint(1,4)):
            az=a+rand.gauss(0,.008)
            reach=length*rand.uniform(.78,1.16)
            path=[]
            for i in range(11):
                u=i/10
                offset=sense*wave*(.88*sin(3.68*u)+.91*u)+j*.0021*u
                path.append(at(az+offset,t+u*reach,.00032+.00046*sin(pi*u)))
            strand((25,rand.choice(('2a1915','35261e','523323'))),path,
                   [.000029+.000051*sin(pi*j/10)**.64 for j in range(11)],3)
    for i in range(-5,6):
        a=i*.254+.017*sin(i*3.74)
        t=edge(a)
        path=[]
        basis=[]
        theta=math.atan2(sin(t)*cos(a),cos(t))
        for j in range(72):
            u=j/71
            side=sin(a)*sin(t)*(.983-.877*u**3)+.011*sin(u*14+i*3.82)*sin(u*pi)
            radius=sqrt(max(.015,1.-side*side))
            phi=-theta+(2.098+theta)*u
            d=V((side,radius*cos(phi),radius*sin(phi)))
            p=surface(d,-.0013+(.00437+.00049*sin(14*u+i))*min(1.,u*8.1))
            path.append(p)
            basis.append(d)
        strand(HAIR,path,[.000161+.00316*min(1,j/8)for j in range(len(path))],7)
        for k in range(3):
            braided=[]
            for j,(p,d) in enumerate(zip(path,basis)):
                axis=(path[min(j+1,71)]-path[max(j-1,0)]).normalized()
                across=d.cross(axis).normalized()
                b=j*(1.51+.125*sin(3.62*i))+.46*sin(j*.41+i)+pi*i*.721+tau*k/3
                r=min(1.,(j+1)/8)*(.94+.116*sin(j*1.03+i)+.073*sin(i*1.37))
                braided.append(p+(.00424*across*sin(b)+.00216*d*cos(b))*r)
            strand((25,['3b281d','211815','473324'][k]),braided,
                   [.000126+.00256*min(1,j/8)for j in range(len(path))],5)
        # Root fibres drawn into the plait from each side leave a narrow,
        # non-uniform parting. Keep them very close to the skull.
        for j in range(2,104):
            u=.5*j/71
            phi=-theta+(2.098+theta)*u
            across=sin(a)*sin(t)*(.983-.877*u**3)
            for sign in (-1,1):
                width=rand.uniform(.062,.124)*(.94-.32*u)
                root=[]
                for l in range(5):
                    f=l/4
                    dx=across+sign*width*(1-f)
                    r=sqrt(max(.015,1.-dx*dx))
                    angle=phi+.049*f+.008*sin(f*4+j)
                    d=V((dx,r*cos(angle),r*sin(angle)))
                    root.append(surface(d,.00042+.00122*f+.00071*sin(pi*f)))
                strand((25,rand.choice(('1b1210','34241b','1d1612','453023'))),root,
                       [.000031,.000143,.000166,.000235,.000224],4)
        for j in range(31):
            l=rand.randint(1,54)
            length=rand.randint(4,12)
            strand((25,rand.choice(('432c21','291e15','211914'))),[p+d*(.0031+(.003+.00113*sin(l))*sin(pi*j/length))
                  for j,(p,d) in enumerate(zip(path[l:l+length],basis[l:l+length]))],.000123,3)
    # Smaller intertwined tresses follow the bun and break up the silhouette.
    for i in range(111):
        a=tau*i/111
        path=[]
        for j in range(18):
            u=j/17
            p=a-u*1.76+.081*cos(i+10*u)
            r=.032+.006*sin(pi*u)+.0045*cos(11*a+4*u)-.024*u**4
            path.append((r*cos(p),1.609+r*.89*sin(p)-.004*u,.027+.058*u))
        strand((25,rand.choice(('201919','33241c','30221d','4b3932'))),path,
               [.00054+.00132*sin(pi*j/17) for j in range(18)],5)
    for j in range(12):
        a=tau*j/12
        path=[(.028*cos(a),1.608+.021*sin(a),.025),
              (.028*cos(a),1.602+.023*sin(a),.054),
              (.021*cos(a-.65),1.595+.02*sin(a-.65),.071),
              (.01*cos(a-1.3),1.597+.01*sin(a-1.3),.08)]
        strand((25,'241b18' if j%3 else '372923'),path,[.007,.011,.012,.007])
    tube(WEB,(0,1.606,.034),(0,1.604,.045),.036,24)


def glove(s):
    g=parts['glove']
    # Bend progressively from knuckle to fingertip. Keep the two sensor
    # fingers together and curl the shorter pair into the palm. The left hand
    # has a loose resting grip. The webbing above each knuckle stays intact.
    def knuckle(x,y,z):
        if y<.764:
            digit=0 if z<-.188 else 1 if z<-.158 else 2 if z<-.13 else 3
            height=(.762,.763,.761,.759)[digit]
            d=max(0,height-y)
            bend=(.045,.083,.51,.64)[digit] if s>0 else (.34,.46,.55,.62)[digit]
            angle=bend*min(1,d/.052)
            dx=x-.293
            x=.293+dx*cos(angle)-d*sin(angle)
            y=height-d*cos(angle)-dx*sin(angle)
            z+=(.0105,-.0014,-.004,-.009)[digit]*min(1,d/.056)
        return s*x,y,z
    geom((22,'383633'),[knuckle(*p) for p in g['v']],g['f'],True)
    # Soft guards, stitched channels and ribs follow the back of the glove.
    for i in range(4):
        x=(.306,.314,.315,.307)[i]
        z=(-.200,-.174,-.148,-.124)[i]
        base=.788+.004*i
        ellipsoid((22,'242626'),(s*x,base,z),(.0098,.021,.0118),16,10)
        for j in (-1,0,1):
            strand((22,'615a50'),[(s*(x+.008),base+j*.006,z-.0065),
                (s*(x+.0105),base+j*.006+.001,z),(s*(x+.008),base+j*.006,z+.0065)],.00133)
        strand((22,'534d44'),[(s*(x+.004),base+.014,z),(s*(.318-.004*abs(i-1)),.817,z),
                          (s*.315,.846,z*.77-.029),(s*.308,.869,z*.58-.053)],.00215)
    for i in range(6):
        strand((17,'a28665'),[(s*.317,.816+.005*i,-.176),(s*.316,.819+.005*i,-.175)],.0006)
    if s>0:
        box((22,'1d2020'),(.317,.849,-.165),(.0055,.024,.035))
        box((3,'54504a'),(.320,.849,-.165),(.002,.021,.032))
        for j in range(3):
            box((23,'eab27b'),(.322,.847,-.172+.006*j),(.0011,.007+j*.002,.002))
    tube(WEB,(s*.285,.88,-.137),(s*.283,.892,-.132),.046,20,.05)
    box(DARK,(s*.332,.907,-.126),(.014,.034,.055))
    box((23,'c78c43'),(s*.34,.909,-.13),(.003,.003,.023))


def roll():
    # Cinched canvas roll with raised binding stitches, coiled ends and buckles.
    for s in (-1,1):
        for k in range(4):
            r=.016+.014*k
            rim=[(s*.175,1.055+r*cos(j*tau/32),.177+r*sin(j*tau/32))for j in range(33)]
            strand((17,'554239' if k%2 else '312721'),rim,.0047,7)
        for a in (.099,.129):
            path=[(s*a,1.055+.076*cos(j*tau/36),.177+.076*sin(j*tau/36))for j in range(37)]
            strand((17,'785640'),path,.0034,6)
        box(TRIM,(s*.115,1.062,.254),(.045,.032,.013))
        box(WEB,(s*.115,1.062,.262),(.029,.02,.007))
    for i in range(21):
        x=-.167+.016*i
        strand((17,'745742'),[(x,1.031,.247),(x+.008,1.031,.248)],.0014,5)
