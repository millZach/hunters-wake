"""Surface construction in metres. Rigid hardware is kept off soft-joint folds."""
from geometry import *
from pathlib import Path
import json
from face_detail import eyes, auricle, vertebrae
from roots import coverage, edge, plait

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
    # Round the lobe back into the cheek below the concha. Preserve a
    # shallow cleft for the ceramic hook to seat behind the outer helix.
    pinna=math.exp(-((abs(x)-.084)/.0154)**2-((z+.042)/.026)**2)
    lower=math.exp(-((y-1.580)/.014)**2)
    helix=math.exp(-((y-1.621)/.013)**2)
    lobe=math.exp(-((abs(x)-.081)/.0119)**2-((z+.051)/.0147)**2)
    x*=1.-pinna*(.029+.036*lower-.007*helix)-.046*lower*lobe
    y+=pinna*(.0024*lower+.00104*helix)+lobe*lower*.00271
    z+=.0016*lobe*lower-.00112*pinna*helix
    if z>-.027 or y<1.495:return (x,y,z)
    fade=min(1.,(-.027-z)/.085)*min(1.,(y-1.495)/.026)
    def falloff(a,b,w,h):
        return math.exp(-((abs(x)-a)/w)**2-((y-b)/h)**2)*fade
    bridge=falloff(0,1.615,.0087,.0206)
    tip=falloff(0,1.601,.0123,.0098)
    wing=falloff(.0133,1.595,.0085,.0064)
    mouth=falloff(0,1.565,.036,.0191)
    groove=falloff(.021,1.586,.0041,.009)
    arch=falloff(.031,1.646,.021,.0062)
    hollow=falloff(.041,1.579,.018,.017)
    malar=falloff(.041,1.609,.018,.012)
    chin=falloff(.008,1.541,.028,.0148)
    jaw=falloff(.039,1.551,.029,.031)
    # Crisp bridge, lean cheeks, softened lower lid and slightly asymmetric
    # nasolabial folds. All heights are in the same metres as the eyelid rig.
    brow=falloff(.022,1.644,.0168,.0067)
    fold=falloff(.017+.33*max(0,1.596-y),1.58,.00365,.0154)
    subnasal=falloff(.008,1.589,.017,.0035)
    temple=falloff(.064,1.645,.014,.024)
    philtrum=falloff(0,1.581,.0037,.007)
    cup=falloff(0,1.554,.024,.00356)
    z+=.00461*mouth+.00165*hollow+.00068*groove+.00315*chin
    z+=.00106*fold+.00316*subnasal+.00131*philtrum+.00241*cup+.0009*temple
    z-=.00265*bridge+.00205*tip+.00076*wing+.00051*arch+.00137*malar+.00093*brow
    y+=.00251*tip-.00014*chin+.00109*malar+.00094*mouth-.00113*brow
    # Keep the nasal root recessed under the glabella. The bridge broadens
    # into the tip below it, with a narrow valley over the lateral cartilage.
    z+=.00152*falloff(0,1.635,.011,.009)+.00115*falloff(.0092,1.606,.0038,.0065)
    z-=.00163*falloff(.002,1.615,.0075,.0107)
    z+=.00128*falloff(.0114,1.603,.0091,.0077)
    z+=.00102*falloff(.017,1.596,.0045,.0073)
    y+=.00074*falloff(.0098,1.593,.006,.0031)
    # Lift the underside of the nasal rim and preserve the opening
    # between the lateral wing and septum when smoothing the head.
    rim=falloff(.0097,1.595,.0074,.0036)
    notch=falloff(.0158,1.591,.0047,.0056)
    z-=.0014*rim
    z+=.00087*notch
    y-=.00132*notch+.00058*wing
    y+=math.tanh(x/.012)*(.00051*mouth+.00046*arch)
    # Round the lip line instead of dragging the mouth corners down.
    y+=.0022*falloff(.022,1.569,.008,.007)
    z-=.00309*falloff(.006,1.564,.016,.0048)
    z-=.00277*falloff(.0063,1.573,.0098,.0043)
    z+=.00049*falloff(.024,1.568,.0055,.0039)
    y+=.00084*falloff(.0079,1.575,.0089,.0037)
    y-=.00078*falloff(.021,1.575,.0061,.0038)
    # Flatten the infraorbital shelf and soften the edge of the cheek.
    z-=.00124*falloff(.029,1.623,.023,.0056)
    z+=.00089*falloff(.05,1.611,.016,.009)
    # Turn the lower vermilion back towards the chin. The centre lip
    # rolls out more than the ends. Define the two peaks above it with
    # a shallow trough instead of one smooth bulge into the philtrum.
    z+=.00273*falloff(.003,1.556,.019,.0058)+.00105*falloff(.018,1.562,.009,.0055)
    z+=.00315*falloff(.006,1.581,.015,.0065)+.00079*falloff(0,1.575,.004,.004)
    z-=.00088*falloff(.008,1.573,.0075,.003)+.00105*falloff(.004,1.540,.015,.008)
    y+=.00033*falloff(.004,1.561,.015,.0067)-.00103*falloff(0,1.573,.012,.0036)
    y+=.00076*falloff(.023,1.569,.0067,.0043)
    # A soft plane between the infraorbital rim and the cheek. The
    # nasolabial crease begins beside the alar wing and fades into it.
    z-=.00156*falloff(.028,1.589,.0125,.022)
    z+=.00072*falloff(.017+.48*max(0,1.595-y),1.588,.0031,.0108)
    # Shape the mandibular body behind the chin separately from the
    # masseter near the ear. Lift its lower surface to meet the neck.
    jowl=falloff(.031,1.53,.025,.016)
    y+=.00173*jowl+.00078*jaw+.00117*falloff(.008,1.523,.018,.009)
    z+=.0014*jowl+.0011*jaw
    x*=1.-.121*jaw-.021*jowl+.009*mouth-.078*wing-.017*hollow+.016*malar
    x+=.00049*tip-.00066*bridge+.00061*mouth
    # Roll the upper lip out on either side of the central notch. Keep
    # the contact line behind the two lips and the corners in the cheek.
    mid=falloff(.0065,1.5705,.014,.00145)
    upper=falloff(.0067,1.5756,.0098,.00311)
    lower=falloff(.005,1.565,.013,.00348)
    column=falloff(.0051,1.5814,.00197,.0061)
    z+=.00149*mid-.00183*upper-.00254*lower-.00081*column
    z+=.00131*falloff(.021,1.569,.0062,.0068)+.00135*falloff(.0,1.5795,.003,.004)
    y+=.00046*upper-.00078*lower-.00029*mouth
    # A high malar plane and the hollow running back below it. Bring
    # the angle of the mandible forward to meet the tip of the chin.
    cheekbone=falloff(.044,1.608,.013,.0101)
    buccal=falloff(.041,1.578,.013,.015)
    gonion=falloff(.044,1.554,.017,.019)
    z+=.00112*buccal-.00079*cheekbone-.00301*chin+.00114*falloff(.004,1.5525,.018,.004)
    x*=1.+.025*gonion-.013*buccal+.006*cheekbone
    y-=.00246*gonion+.00101*chin
    # Break the curve at the nostril sill. The outer wing turns back
    # into a small recess above the lip.
    alar=falloff(.014,1.597,.0046,.0052)
    nare=falloff(.0094,1.5937,.0047,.00258)
    z+=.00248*nare-.00076*tip-.00076*alar
    y+=.00156*nare-.00098*tip+.00057*alar
    x*=1.-.042*alar-.041*tip
    # Sweep the brow into the temple and round the plane below each eye.
    # Leave space for the lid to roll over the ball as it closes.
    z+=.00224*falloff(.014,1.649,.03,.013)-.00103*falloff(.032,1.624,.019,.006)
    z-=.00167*falloff(.009,1.624,.009,.014)
    x*=1.-.041*falloff(.032,1.541,.029,.023)-.035*falloff(.019,1.599,.013,.012)
    y+=.00087*falloff(.049,1.559,.012,.018)
    # Preserve a trace of left-right asymmetry in the corners and nose.
    y+=math.tanh(x/.012)*(.00046*mouth+.00054*wing)
    x+=.00052*tip+.00038*mouth
    # Model the two planes either side of the nasal bridge. The alar
    # wing turns into the cheek at a steeper angle than the nasal tip.
    alarRim=falloff(.0131,1.5955,.0053,.0042)
    root=falloff(.0107,1.6105,.0066,.0155)
    apex=falloff(.0016,1.6003,.0085,.0056)
    sidewall=falloff(.0147,1.6002,.0056,.0053)
    base=falloff(.009,1.59,.0142,.00376)
    x*=1.-.081*sidewall-.073*root-.027*apex
    z+=.00178*root+.00158*sidewall-.00061*alarRim+.00108*base-.00097*apex
    y+=.00096*alarRim-.00048*apex+.00072*base
    # Curve the vermilion around the teeth. The underside of the upper
    # lip rests just ahead of the lower lip, with a raised central bow.
    width=falloff(.004,1.568,.025,.012)
    bow=falloff(.0068,1.5752,.0067,.00361)
    lobe=falloff(.005,1.564,.0157,.00453)
    x*=1.+.041*width
    y+=.00064*bow-.00072*lobe
    z-=.00018*lobe+.00151*bow+.00119*falloff(0,1.574,.014,.0051)
    z+=.00093*falloff(.004,1.54,.016,.009)+.00117*falloff(.036,1.565,.019,.024)
    y+=.00185*falloff(.022,1.532,.025,.011)-.00096*falloff(.009,1.542,.017,.009)
    # Let the temple and zygoma keep a firm edge above the masseter.
    x*=1.+.017*falloff(.049,1.612,.014,.013)-.024*falloff(.043,1.552,.021,.014)
    z-=.00039*falloff(.034,1.613,.013,.009)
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


def face(groom=None,*,scout=False):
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
        # Rook has a lower, fuller brow. Kestrel has her own temple trace.
        rand=Random(791+side)
        def brow(t,offset=0,lift=.00031):
            x=.0116+.0448*t
            y=1.64307+.00737*sin(t*2.8)-.00387*t**4+.00116*side*t+offset
            if scout:
                y-=.0019*sin(t*pi)+.00061*side*t
            return skin_point(side*x,y,lift)
        for i in range(526 if scout else 379):
            t=rand.uniform(.0,1.)
            q=t**1.5
            slope=.006+.073*t+rand.uniform(.003,.035)
            root=rand.gauss(-.00111,.00165)*(1.-.55*q)
            span=rand.uniform(.00254,.00463)*(1.-.94*q)-.00138*q
            radius=rand.uniform(.000045,.000103)*(1.-.43*q)
            if scout:
                root*=1.16
                radius*=1.21
                span+=.0014*(1.-q)
            strand((25,rand.choice(('443024','35241a','251914','3c2c20'))),
                   [brow(t,root,.000079),brow(t+slope*.43,root+span*.66,.00054),
                    brow(t+slope,root+span,.00027)],
                   [radius,radius*.81,.000015],3)
        if not scout:
            # Fine inlaid copper trace between the outer brow and a small implant.
            trace=[skin_point(side*(.052+.013*t/18),1.628-.0028*sin(t*pi/18)+.005*t/18,.00039)
                   for t in range(19)]
            strand((6,'714834'),trace,[.000088+.00017*t/18 for t in range(19)],6)
            pt=trace[-1]
            ellipsoid((6,'5e4532'),pt,(.00151,.00204,.00195),14,9)
            ellipsoid((6,'b78b5c'),pt+V((side*.00068,0,-.00187)),(.00045,.00089,.00031),10,6)
        auricle(side,skin,strand)
    # Loose drops catch the light on the cheek and at the hairline.
    # Keep the brow and eyelid deformation zones free of rigid lenses.
    for x,y,r,h in [(.0413,1.6134,.00045,.00092),(-.0128,1.6738,.00054,.00107),
                    (.0312,1.6669,.00047,.00107),(-.052,1.607,.00052,.00085)]:
        p=skin_point(x,y,.00017)
        ellipsoid((55,'9e654e'),p,(r,h,r*.73),10,7)
    # Dark mouth interior is visible through the lip line in profile.
    ellipsoid((24,'381a16'),(.0005,1.5693,-.147),(.0211,.0046,.0051),28,12)
    vertebrae(skin,strand)
    (groom or hair)(skin)


def hair(skin):
    origin=V((0,1.644,-.046))
    coverage()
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
            t=(j+.05)/32.05*(edge(a)-.34)
            taper=max(0,min(1,(abs(a)-.89)*1.86))
            vs.append(at(a,t,-.00079+.00203*min(1,(32-j)*.21)))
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
    # Short rooted fibres are stored as continuous coverage. Only the long
    # damp curls that rise away from the skin need to survive as geometry.
    for side in (-1,1):
        for j in range(36):
            a=side*rand.uniform(.63,1.34)
            t=edge(a)-rand.uniform(.024,.146)
            length=rand.uniform(.11,.398)
            if j<6:
                a=side*rand.uniform(.53,.83)
                t=edge(a)-.11
                length=rand.uniform(.456,.663)
            sway=rand.uniform(.011,.047)
            omega=rand.uniform(5.,10.)
            az=rand.uniform(-.064,.073)
            for k in range(rand.randint(1,3)):
                path=[];radii=[]
                for i in range(20):
                    u=i/19
                    x=a+side*(az*u+sway*sin(u*omega+.23*j)+k*.0022*(1.+sin(7*u)))
                    path.append(at(x,t+length*u,.00046+(.00184 if j<6 else .00079)*sin(pi*u)))
                    radii.append((.000216-.000174*u)*(1. if k==0 else .59))
                strand((25,rand.choice(('31211c','412719','231915'))),path,radii,4)
    for _ in range(57):
        a=rand.uniform(-1.12,1.12)
        t=edge(a)-.104
        h=rand.uniform(.098,.226)
        reach=rand.uniform(.017,.116)*(1 if a>0 else -1)
        curl=rand.uniform(-.057,.057)
        path=[]
        for j in range(14):
            u=j/13
            path.append(at(a+reach*u+curl*sin(u*4.68),t+h*u,.00049+.00126*sin(u*pi)))
        strand((25,'3b2420'),path,[.000144-.000128*j/13 for j in range(14)],4)
    for i in range(-5,6):
        a=i*.216+.019*sin(i*3.74)+.013*sin(i*8.19)
        t=edge(a)-.036*sin(i*2.95)-.029*abs(sin(a))**2
        path=[]
        basis=[]
        theta=math.atan2(sin(t)*cos(a),cos(t))
        for j in range(72):
            u=j/71
            side=sin(a)*sin(t)*(.983-.877*u**3)+.014*sin(u*12.16+i*3.42)*sin(u*pi)
            radius=sqrt(max(.015,1.-side*side))
            phi=-theta+(2.098+theta)*u
            d=V((side,radius*cos(phi),radius*sin(phi)))
            p=surface(d,-.00156+(.00304+.00068*sin(14*u+i))*min(1.,u*8.1))
            path.append(p)
            basis.append(d)
        strand(HAIR,path,[.000161+.00238*min(1,j/8)for j in range(len(path))],7)
        plait(i,path,basis)
        # Root fibres drawn into the plait from each side leave a narrow,
        # non-uniform parting. Keep them very close to the skull.
        for j in range(2,104,2):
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
                       [.000071,.000162,.000211,.00023,.000172],4)
        for j in range(29):
            l=rand.randint(1,54)
            length=rand.randint(4,12)
            strand((25,rand.choice(('432c21','291e15','211914'))),[p+d*(.00311+(.00376+.00137*sin(l))*sin(pi*j/length))
                  for j,(p,d) in enumerate(zip(path[l:l+length],basis[l:l+length]))],.000127,3)
        # Larger beads pool in the braids. The skin shader handles mist.
        beads=Random(5102+i)
        for j in range(7):
            q=beads.randrange(7,61)
            p=path[q]+basis[q]*beads.uniform(.00311,.00455)
            r=beads.uniform(.00068,.00161)
            ellipsoid((55,'332318'),p,(r,r*1.2,r),8,5)
    # Smaller intertwined tresses follow the bun and break up the silhouette.
    for i in range(111):
        a=tau*i/111
        path=[]
        for j in range(18):
            u=j/17
            p=a-u*1.76+.081*cos(i+10*u)
            r=.0338+.0085*sin(pi*u)+.0039*cos(11*a+4*u)-.025*u**4
            path.append((r*cos(p),1.617+r*.91*sin(p)+.0061*u,.028+.062*u))
        strand((25,rand.choice(('201919','33241c','30221d','4b3932'))),path,
               [.00054+.00132*sin(pi*j/17) for j in range(18)],5)
    for j in range(12):
        a=tau*j/12
        path=[(.028*cos(a),1.608+.021*sin(a),.025),
              (.028*cos(a),1.602+.023*sin(a),.054),
              (.024*cos(a-.65),1.602+.023*sin(a-.65),.079),
              (.012*cos(a-1.3),1.62+.012*sin(a-1.3),.088)]
        strand((25,'241b18' if j%3 else '372923'),path,[.007,.011,.012,.007])
    for j in range(4):
        a=pi*(1.31+.42*j/4)
        r=.035
        p=(r*cos(a),1.605+r*.89*sin(a),.047+.0052*j)
        bead((55,'483424'),p,.00135+.00059*sin(52*j),.0042+.0037*cos(j*2.12)**2)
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
