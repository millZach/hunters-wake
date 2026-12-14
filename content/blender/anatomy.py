"""Surface construction in metres. Rigid hardware is kept off soft-joint folds."""
from geometry import *
from pathlib import Path
import json
from face_detail import eyes, auricle

parts=json.loads((Path(__file__).with_name('parts')/'kestrel.json').read_text())
SKIN=(24,'a3684e')
HAIR=(25,'231d1c')
SEAM=(17,'624233')
STITCH=(17,'b39872')
WEB=(17,'383735')
TRIM=(6,'675c4e')


def strand(mat,path,radii,n=7):
    """Parallel-transport a continuous section without flipping along the path."""
    path=list(map(V,path))
    u=None
    vs=[];fs=[]
    for j,p in enumerate(path):
        tangent=(path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
        if u is None:
            u=tangent.cross(V((0,1,0)) if abs(tangent.y)<.9 else V((1,0,0)))
        u=(u-u.dot(tangent)*tangent).normalized()
        v=tangent.cross(u)
        r=radii[j] if isinstance(radii,(list,tuple)) else radii
        for i in range(n):
            a=i*tau/n
            vs.append(p+r*(cos(a)*u+sin(a)*v))
            if j:
                a=(j-1)*n+i;b=(j-1)*n+(i+1)%n
                fs.append((a,b,b+n,a+n))
    geom(mat,vs,fs,True)


def garment(mat,rings,n=38,side=1,fold=.006,steps=6,seed=17,cap=True,welt=False):
    """Loft fabric over anatomical sections with compression folds and seams."""
    vs=[];fs=[]
    mids=[list(row) for row in rings]
    for j in range((len(rings)-1)*steps+1):
        u=j/steps
        i=min(len(rings)-2,int(u))
        h=u-i
        a,b,c,d=[mids[max(0,min(ix,len(rings)-1))] for ix in (i-1,i,i+1,i+2)]
        def cubic(t):
            p,q,r,s=a[t],b[t],c[t],d[t]
            return q+.5*h*((r-p)+h*(2*p-5*q+4*r-s+h*(-p+3*q-3*r+s)))
        y,x,z,w,depth=[cubic(t) for t in range(5)]
        for k in range(n):
            theta=tau*k/n
            wave=sin(89*y+5*sin(theta+seed)+2.1*sin(3*theta+y*12))
            tuck=sin(22*y+4*sin(2*theta-.8)+seed)
            # Structural folds concentrate at compression points and taper off at the seam.
            pressure=.56+.52*sin(pi*h)**2
            pressure*=.78+.22*cos(15*y-3*theta+seed)
            crease=fold*(.45*wave+.57*tuck+.29*sin(7*theta+y*24)+.17*sin(15*theta+seed+8*y))
            crease+=pressure*fold*(.32-.97*math.exp(-((wave+.79)*2.68)**2))
            if mat[0]==40:
                # Long wrinkles fan out from tension points at the armhole
                # and oblique fastening. Compress the cloth beside the elbow.
                bend=.5+.5*sin(2*theta+9*y+seed)
                compression=.41+math.exp(-((y-1.129)*12)**2)
                seam=math.cos(y*126+6.1*sin(theta+4*y)+4.25*sin(2*theta-13*y))
                crease+=compression*(.0026*seam-.0068*math.exp(-((seam+.67)*4)**2))
                crease+=.0041*sin(6.1*theta+18*y+seed)*bend+.0023*cos(11*theta-28*y)
            vs.append((side*(x+(w+crease)*cos(theta)),y+.1*crease,z+(depth+crease)*sin(theta)))
            if j:
                a0=(j-1)*n+k;b0=(j-1)*n+(k+1)%n
                fs.append((a0,a0+n,b0+n,b0) if side==1 else (b0,b0+n,a0+n,a0))
    if cap:fs.extend([tuple(range(n)),tuple(reversed(range(len(vs)-n,len(vs))))])
    geom(mat,vs,fs,True)
    if welt:
        for j in (0,n//2):
            path=[V(p)+V((side*(.001 if j==0 else -.001),0,0))for p in vs[j::n]]
            strand((17,'4c382e'),path,.0038,6)
            for i in range(0,len(path)-1,2):
                offset=V((side*.002,0,-.002))
                strand((17,'94715a'),[path[i]+offset,path[i].lerp(path[i+1],.65)+offset],.0011,4)
    if not cap:
        for j in (3*steps,4*steps):
            rim=vs[n*j:n*(j+1)]
            strand((17,'583d31' if j==4*steps else '976850'),rim+[rim[0]],.0033,8)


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
    z+=.0031*mouth+.0029*hollow+.00129*groove+.0013*chin
    z-=.0033*bridge+.0026*tip+.00157*wing+.00186*arch+.00204*malar
    y+=.0007*tip-.0012*chin+.00042*malar
    y+=math.tanh(x/.012)*(.0009*mouth+.00055*arch)
    x*=1.-.066*jaw-.023*mouth+.022*wing
    x+=.00063*tip-.00054*bridge+.00068*mouth
    return (x,y,z)


def face():
    # Derived CC0 facial topology. Mouth and eye rims retain full resolution.
    head=parts['face']
    ob=mesh("CYB_head_24_Pigment",[blender(contour(v))for v in head['v']],head['f'],SKIN,[True]*len(head['f']))
    layer=ob.data.uv_layers.new(name='Head')
    for poly,coords in zip(ob.data.polygons,head['uv']):
        if coords:
            for i,uv in zip(poly.loop_indices,coords):
                layer.data[i].uv=uv
    color=ob.data.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
    for i,rgb in enumerate(head['rgb']):
        color.data[i].color=tuple((c/255)**2 for c in rgb)+(1,)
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
        eyes(side,skin_point,strand)
        # Brows follow the orbital ridge. Keep a thin copper accent at the temple.
        rand=Random(791+side)
        def brow(t,offset=0,lift=.00031):
            x=.0116+.0463*t
            y=1.6447+.0056*sin(t*2.42)-.0062*t**4+.00041*side*t+offset
            return skin_point(side*x,y,lift)
        for i in range(236):
            t=rand.uniform(.0,.96)
            q=t**1.5
            slope=.013+.064*t+rand.uniform(.006,.026)
            root=rand.gauss(-.00116,.00081)*(1.-q)
            span=rand.uniform(.00171,.00432)*(1.-q)
            radius=rand.uniform(.000089,.000196)*(1.-.36*q)
            strand((25,rand.choice(('443024','35241a','251914','3c2c20'))),
                   [brow(t,root,.000079),brow(t+slope*.43,root+span*.66,.00054),
                    brow(t+slope,root+span,.00027)],
                   [radius,radius*.81,.000015],3)
        # Fine inlaid copper trace between the outer brow and a small implant.
        trace=[skin_point(side*(.052+.013*t/18),1.628-.0028*sin(t*pi/18)+.005*t/18,.00039)
               for t in range(19)]
        strand((6,'966e52'),trace,[.00027+.00045*t/18 for t in range(19)],6)
        pt=trace[-1]
        ellipsoid((6,'77634c'),pt,(.0027,.0036,.0034),14,9)
        ellipsoid((23,'c89051'),pt+V((side*.00103,0,-.0032)),(.00063,.00117,.00043),10,6)
        auricle(side,skin,strand)
    # Dark mouth interior is visible through the lip line in profile.
    ellipsoid((24,'381a16'),(.0005,1.5679,-.156),(.021,.0042,.0054),28,12)
    hair(skin)


def hair(skin):
    origin=V((0,1.644,-.046))
    def edge(a):
        # Curved roots with a shallow widow's peak and two low temples.
        return (1.56-.562*cos(a)+.017*cos(6*a)+.018*cos(11*a+.58)
                -.251*abs(sin(a))**4-.068*math.exp(-((abs(a)-.81)/.21)**2)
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
            uv.append((.052+.93*(1-(j/32)**(5-2*taper)),.12+.86*taper))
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
    for i in range(930):
        a=rand.uniform(-1.82,1.82)
        t=edge(a)
        start=rand.uniform(-.022,.056)+.042*max(0,abs(a)-.84)
        length=rand.uniform(.024,.053)
        path=[at(a+.031*sin(k*.87+i)+.014*k*(1 if a>0 else -1),
                 t+start-length*k,.00047+.00047*k) for k in range(5)]
        strand((25,rand.choice(('211815','2a1b16','31201b'))),path,
               [.000027,.000078,.00013,.00018,.000094],3)
    for i in range(-8,9):
        a=i*.159+.008*sin(i*3.74)
        t=edge(a)
        path=[]
        basis=[]
        theta=math.atan2(sin(t)*cos(a),cos(t))
        for j in range(72):
            u=j/71
            side=sin(a)*sin(t)*(.983-.877*u**3)+.005*sin(u*14+i*3.82)*sin(u*pi)
            radius=sqrt(max(.015,1.-side*side))
            phi=-theta+(2.098+theta)*u
            d=V((side,radius*cos(phi),radius*sin(phi)))
            p=surface(d,.00059+.00451*min(1.,u*13))
            path.append(p)
            basis.append(d)
        strand(HAIR,path,[.00048+.00303*min(1,j/9)for j in range(len(path))],7)
        for k in range(3):
            braided=[]
            for j,(p,d) in enumerate(zip(path,basis)):
                axis=(path[min(j+1,71)]-path[max(j-1,0)]).normalized()
                across=d.cross(axis).normalized()
                b=j*1.71+pi*i+tau*k/3
                r=min(1.,(j+1)/8)*(.96+.098*sin(j*1.03+i))
                braided.append(p+(.0031*across*sin(b)+.0029*d*cos(b))*r)
            strand((25,['3b281d','211815','473324'][k]),braided,
                   [.00044+.00199*min(1,j/8)for j in range(len(path))],5)
        for j in range(14):
            l=rand.randint(1,54)
            length=rand.randint(4,12)
            strand((25,rand.choice(('432c21','291e15','211914'))),[p+d*(.0039+.0031*sin(pi*j/length))
                  for j,(p,d) in enumerate(zip(path[l:l+length],basis[l:l+length]))],.000166,3)
    # Smaller intertwined tresses follow the bun and break up the silhouette.
    for i in range(86):
        a=tau*i/86
        path=[]
        for j in range(18):
            u=j/17
            p=a-u*1.76+.081*cos(i+10*u)
            r=.038+.014*sin(pi*u)+.0037*cos(13*a+4*u)
            path.append((r*cos(p),1.603+r*.881*sin(p)-.009*u,.028+.057*u))
        strand((25,rand.choice(('201919','33241c','30221d','4b3932'))),path,
               [.0007+.00161*sin(pi*j/17) for j in range(18)],5)
    for j in range(12):
        a=tau*j/12
        path=[(.028*cos(a),1.608+.021*sin(a),.025),
              (.039*cos(a),1.602+.035*sin(a),.054),
              (.036*cos(a-.65),1.595+.034*sin(a-.65),.082),
              (.015*cos(a-1.3),1.597+.015*sin(a-1.3),.090)]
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


def webbing():
    from tailoring import straps
    straps()
    for s in (-1,1):
        for y in (.703,.755):
            box(WEB,(s*.216,y,.008),(.035,.017,.149))
            box(TRIM,(s*.235,y,.015),(.009,.019,.025))
    for i in range(5):
        x=-.134+.061*i
        z=-.148*sqrt(max(0,1-(x/.189)**2))
        box(WEB,(x,1.001,z-.003),(.018,.081,.012))
    for x in (-.042,.042):
        tube(TRIM,(x,1.005,-.155),(x,1.005,-.162),.0055,8)
