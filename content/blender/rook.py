"""Rook, the first scout. Keep the body and the separate rain cape on the same armature."""
import math
from geometry import V, Random, set_group, strand, ellipsoid, bead, tube, geom, pi, sin, cos, tau, sqrt
from anatomy import face, glove
from tailoring import (coat, coat_shell, straps, belt, sleeve, loop, loft, panel, mark,
                       stitches, closed, pleat, arm_profile)
from footwear import shoe, overtrousers
from roots import edge


def window(a,b,x):
    t=min(1,max(0,(x-a)/(b-a)))
    return t*t*(3.-2.*t)


def bell(q):
    return math.exp(-q*q)


def crop(skin):
    """Cut damp clumps to the surface of the head. Shorter at the temples."""
    rand=Random(315644)
    origin=V((0,1.644,-.046))
    def hairline(a):
        return edge(a)+.041-.068*bell((abs(a)-.586)/.262)+.024*bell(a/.201)+.02*sin(4*a)
    def at(a,t,above=0.):
        d=V((sin(t)*sin(a),cos(t),-sin(t)*cos(a)))
        p=skin.ray_cast(origin,d,.22)[0]
        return (p if p is not None else origin+d*.09)+d*above,d
    def base(a,u):
        grow=.00081+.00141*window(.79,.14,u)+.00033*sin(27*a+6*u)
        return grow-.00218*window(.911,1.,u)
    cap=[]
    for j in range(38):
        row=[]
        for i in range(165):
            a=-pi+tau*i/165
            u=j/37
            row.append(at(a,max(.0005,u*hairline(a)),base(a,u))[0])
        cap.append(row)
    # The cap uses the low-sheen undercoat branch, distinct from
    # individually lit fibres above it, including at the back of the head.
    faces=[]
    for j in range(len(cap)-1):
        for i in range(165):
            k=j*165+i
            l=j*165+(i+1)%165
            faces.append((k,k+165,l+165,l))
    geom((25,'211c19'),[p for row in cap for p in row],faces,True,
         [(.5,.5)]*(len(cap)*165))
    # Comb a damp underlayer against the cap, then build the curl clumps
    # from their roots. Each clump has its own bend and twist. Fine ends
    # drop under their own weight, especially at the forward hairline.
    colors=('271f19','1a1614','2b221d','342a22','171413','24201c','2c251e')
    for k in range(1850):
        a=rand.uniform(-pi,pi)
        u=rand.uniform(.13,1.03)**.594
        t=u*hairline(a)
        root,n=at(a,t,base(a,u)-.00024)
        front=window(1.73,.38,abs(a))
        top=window(1.74,.41,t)
        wave=sin(8.3*a+4.79*t)+.47*sin(12.7*a-13.4*t)
        d=V((-.26-.57*top+.37*wave,-.94+.829*top,.91-.46*front))
        side=n.cross(d)
        if side.length<.03:continue
        along=side.normalized().cross(n)
        length=(.0113+.019*top+.007*front)*rand.uniform(.73,1.31)
        rise=rand.uniform(.083,.185)*length
        pts=[]
        for j in range(6):
            u=j/5
            off=side*(.116*length*sin(5.21*u)*u*wave)
            pts.append(root+along*(u*length)+off+n*(rise*sin(3.14*u)-.104*length*u*u*u))
        w=.00021+.00018*top
        strand((25,rand.choice(colors)),pts,[.36*w,w,w,.84*w,.49*w,.00004],3)
    for k in range(700):
        # Stagger the first row rather than planting a picket fence.
        fringe=k<78
        a=rand.uniform(-1.04,1.11) if fringe else rand.uniform(-pi,pi)
        u=rand.uniform(.716,.974) if fringe else rand.uniform(.03,1.01)**.646
        t=u*hairline(a)
        root,n=at(a,t,base(a,u)-.00035)
        top=window(1.63,.49,t)
        front=window(1.72,.58,abs(a))
        wave=sin(a*8.71+t*4.32)+.49*sin(a*21.-t*9.7)
        d=V((-.24-.46*top+.3*wave,-1.08+top*1.46+.23*wave,.83+wave*.33))
        if fringe:
            d=V((-.58+.48*wave,-.59+.42*wave,-.34+.39*wave))
        side=n.cross(d)
        if side.length<.04:continue
        side.normalize()
        along=side.cross(n)
        lift=(.0058+.0061*top+.002*front)*rand.uniform(.66,1.29)
        span=(.015+.018*top+.007*front)*rand.uniform(.67,1.4)
        if fringe:
            span*=rand.uniform(.33,.866)
            lift*=.687
        phase=rand.uniform(-1.37,1.37)
        bend=rand.uniform(.78,1.19)*(.75+top*.49)
        loops=rand.uniform(.525,1.06)
        shade=rand.choice(colors)
        width=rand.uniform(.000315,.000675)*(1.+.37*top)
        count=5 if top>.61 or fringe else 3
        for j in range(count):
            part=(j+.42)/count-.5
            drift=rand.uniform(-1.,1.)
            strandLength=rand.uniform(.88,1.097)
            radius=width*(1. if j==0 else .224 if j==count-1 else rand.uniform(.43,.812))
            col=shade if j<2 else rand.choice(colors)
            if j==count-1 and k%29==0:col='655745'
            path=[];radii=[]
            steps=12 if count==5 else 9
            for i in range(steps):
                v=i/(steps-1)
                s=v*strandLength
                curl=phase+tau*loops*s
                arc=sin(min(1.,s)*pi)
                across=.139*bend*span*(sin(curl)-sin(phase))*(.52+.48*s)
                across+=.0044*part*(1.-.74*v)+.0039*drift*v*v*v
                forward=span*(s+.126*bend*(cos(phase)-cos(curl))-.244*s**3)
                rise=lift*(.82*arc+.28*s+.182*sin(curl)*s)
                rise+=.00116*drift*arc-(.114 if fringe else .098)*span*s*s
                path.append(root+along*forward+side*across+n*rise)
                radii.append(radius*(.32+.68*window(0.,.31,v))*(1.-.945*window(.39,1.,v)))
            strand((25,col),path,radii,4 if j<2 else 3)
    # Taper the wet curls into short whiskers just in front of each ear.
    for sign in (-1,1):
        for i in range(518):
            t=rand.random()**1.36
            a=1.237+rand.uniform(-.147,.132)*(1.-t*.61)+.046*t
            n=V((sign*sin(a),0.,-cos(a)))
            y=1.667-.059*t-.0045*sin(13.4*a)
            q=skin.ray_cast(V((0,y,-.046))+n*.17,-n,.157)[0]
            if q is None:continue
            length=rand.uniform(.0069,.0143)*(1.-.75*t)
            w=rand.uniform(.000113,.000283)*(1.-.47*t)
            d=V((rand.uniform(-.32,.15)*sign,-1.,-.16+.38*sin(t*9.3)))
            strand((25,rand.choice(colors)),[q-n*.00014,q+d*(.47*length)+n*.0013,q+d*length],
                   [w*.6,w,.000025],3)
    rand=Random(837313)
    # Stubble follows the jaw and upper lip. Leave a gap around the lip seam.
    for k in range(16800):
        x=rand.uniform(-.075,.075)
        y=rand.uniform(1.514,1.621)
        wide=abs(x)
        lip=1.569-.005*window(.016,.026,wide)
        if wide<.024 and abs(y-lip)<.0048:continue
        if wide<.018 and y>1.583:continue
        if y>1.583-.0038*bell((wide-.026)/.012)+.036*window(.038,.071,wide):continue
        q,normal,_,_=skin.ray_cast((x,y,-.345),(0,0,1),.302)
        if q is None or q.z>-.055:continue
        if normal.z>0:normal=-normal
        if wide<.024 and 1.574<y<1.584:weight=1.43
        else:weight=.421+.54*bell((y-1.546)/.014)
        if rand.random()>weight:continue
        d=V((rand.uniform(-.26,.26)+x*8,-.91,.107))+normal*.56
        length=rand.uniform(.00129,.0041)*weight
        width=rand.uniform(.000081,.000177)
        strand((25,rand.choice(colors) if k%17 else '867361'),
               [q-normal*.00018,q+d*length*.47+normal*.00018,q+d*length],
               [width,width*.82,.000025],3)
    # A thin curved ceramic inlay follows the temple to a socket just
    # behind the eye. The two broken arcs sit flush with the cheekbone.
    def inset(u,v=0.):
        a=.566+.449*sin(u*pi)**.82+.014*sin(2*pi*u)
        y=1.662-.0614*u-.0031*sin(2*pi*u)
        w=.00098+.00154*sin(pi*u)+.00162*bell((u-.54)/.074)
        a+=v*w/.082
        y+=v*w*(1.76-3.37*u)
        n=V((sin(a),0.,-cos(a)))
        q=skin.ray_cast(V((0,y,-.046))+n*.19,-n,.168)[0]
        if q is None:raise ValueError("Temple socket out of bounds")
        return q+n*(.00033+.00051*(1.-v*v)),n
    for lo,hi in ((.0,.229),(.246,.501),(.566,.784),(.799,1.)):
        rows=[[inset(lo+(hi-lo)*i/19,j/3-1)[0] for j in range(7)] for i in range(20)]
        panel((6,'665447'),rows)
        panel((10,'433b33'),[[p+V((.00014,0,-.00011)) for p in row[2:-2]] for row in rows[1:-1]])
        for j in (0,-1):
            strand((6,'a69279'),[r[j] for r in rows],.00027,5)
    pin,n=inset(.532)
    side=V((-n.z,0,n.x))
    for radius,high,col in ((.00532,.0,'49423a'),(.00391,.0011,'a48262'),(.00281,.00124,'302a23')):
        path=[pin+radius*(side*cos(i*pi/16)+V((0,sin(i*pi/16),0)))+n*high for i in range(33)]
        strand((6,col),path,.00071,6)
    ellipsoid((10,'47352f'),pin-n*.00014,(.0042,.0045,.0044),18,12)
    ellipsoid((28,'f09238'),pin+n*.00393,(.00133,.00169,.00144),14,8)


def profile(x,y,z):
    """Shape a mature face around the rig's fixed cornea and jaw pivots."""
    front=window(-.044,-.114,z)
    a=abs(x)
    jaw=bell((y-1.554)/.031)
    chin=bell((y-1.541)/.018)*bell(x/.029)
    brow=bell((y-1.649)/.008)*bell((a-.029)/.028)
    root=bell(x/.010)*bell((y-1.638)/.012)
    bridge=bell((x+.0018*bell((y-1.611)/.014))/.0139)*bell((y-1.617)/.028)
    tip=bell((y-1.599)/.009)*bell(x/.015)
    malar=bell((a-.047)/.017)*bell((y-1.609)/.014)
    hollow=bell((a-.047)/.02)*bell((y-1.584)/.014)
    mouth=bell(x/.029)*bell((y-1.57)/.014)
    neck=1.-window(1.493,1.53,y)
    # A shallow unilateral notch at the left brow, prominent nasal
    # bridge and squarer chin. Keep the eyelids aligned across a blink.
    lower=window(1.627,1.596,y)
    x*=1.+.014*lower+.127*jaw+.038*chin+.081*neck+.091*bridge+.018*tip+.112*mouth+.04*malar
    z+=front*(.0011*mouth-.0084*brow-.0137*chin-.0036*bridge+.0046*tip-.0025*root
              -.0038*malar+.0031*hollow+.00165*bell((x+.035)/.003)*brow)
    # Compress the lip loop around the actual meeting line, leaving
    # corners creased and the lower lip free to move on a breath.
    seam=1.5694+.0011*bell((a-.013)/.01)
    y-=front*(.706*(y-seam)*bell((y-seam)/.0096)*window(.031,.018,a)
             +.0012*bell((a-.022)/.008)*mouth+.0007*bridge-.00078*tip+.0019*brow
             +.0031*chin-.0013*jaw)
    z-=.014*neck
    return x,y,z


def rain_cape():
    """The left side drops over an arm. The right side folds above the elbow."""
    canvas=(17,'67674a')
    binding=(17,'484735')
    welts=(17,'8a8061')
    set_group('CYB_mack')
    def cape(a,u,rise=0):
        side=sin(a)
        front=cos(a)
        # The pulling point is above the buckle. The front edges overlap
        # only at the neck, leaving the belt and closure accessible.
        left=window(.0,.94,-side)
        back=window(.13,.92,-front)
        drop=.195+.161*left+.185*back+.041*sin(3*a+.92)+.032*sin(5*a-.53)
        fold=.019*sin(9*a-2*u+.73*sin(4*a+u))+.009*cos(16*a+u)
        fold+=.005*cos(25*a-u*4+.44*sin(9*a+3*u))
        fold+=.0034*sin(47*a+u*13+sin(11*a-u*6))
        gather=sin(18.*u+a*3.7+sin(7*a+u*3))
        neck=1.-window(.0,.51,u)
        ease=window(.0,.406,u)**.53
        r=.097+ease*(.208+.017*left)+.007*u*left
        r-=.024*u*window(.22,.85,side)
        d=.114+.067*ease+.014*u+.027*back
        force=fold*(.38+.64*ease)+.0071*neck*gather+rise
        # A ridge scallops the hem. The flyaway corner trails behind the hip.
        x=(r+force)*side-.006*u
        z=-front*(d+force)-.044*(1.-ease)-.012+.021*u*u-.022*front*window(.38,.91,abs(side))
        y=1.491+.049*back-.016*front-.068*ease*abs(side)-drop*u**1.61
        y+=.013*neck*gather+.0082*neck*sin(27*u+4.53*a)+.01*fold
        y+=.0064*sin(7*a+4.*u)*u
        return V((x,y,z))
    for flap in (-1,1):
        def cut(v,u,offset=0):
            begin=(.04*flap-.05)+(.124+.337*(flap>0))*u**1.5
            # The diagonal overlap starts on the narrow side, then divides
            # in front. Carry one continuous sewn seam over the spine.
            a=begin+v*(pi+.012-begin)
            return cape(flap*a+.184-.296*u,u,offset+(.0038 if flap<0 else 0))
        rows=[[cut(i/113,j/72) for i in range(114)] for j in range(73)]
        panel(canvas,rows,False,flap>0)
        for line in (rows[-1], [r[0] for r in rows], [r[-1] for r in rows]):
            strand(binding,line,.00284,7)
        for u in (.972,.988):
            strip=[cut(i/143,u,.0014) for i in range(144)]
            strand(binding,strip,.00086,5)
            stitches(strip,.0065,(.0004,-.00117,.0004),.00049,welts)
        for a in (.013,.476,.878):
            line=[cut(a,t/102,.0015) for t in range(103)]
            strand(binding,line,.0014,6)
            stitches(line,.0064,(flap*.00116,0,-.00053),.00054,welts)
        rand=Random(833+flap)
        for j in range(37):
            q=cut(rand.uniform(.041,.971),rand.uniform(.1,.93),.0027)
            ellipsoid((55,'514e37'),q,(.0014,.0023,.00132),7,5)
        for j in range(9):
            if rand.random()<.45:bead((55,'655f42'),cut((j+.35)/9,1),.0017,.0062)
    # A collapsed hood makes an open, hollow fold at the nape.
    def collar(a,t):
        back=(1.-cos(a))*.5
        q=.012*sin(a*8.+.96*sin(t*11))+.008*sin(4.*a+t*17)
        r=.101+.046*sin(t*pi)+.122*back**3+.027*t+q
        p=V((sin(a)*r,1.506-.141*t+.065*back-.063*back**5*sin(t*pi),-.031-cos(a)*(r*.83)))
        p.y+=.018*sin(2*a+t*5)+.009*sin(11*a+t*8)*sin(t*pi)
        return p
    hood=[[collar(tau*i/128,t/36)for i in range(128)]for t in range(37)]
    panel((17,'595942'),hood,True)
    for i in (0,2,30,36):
        mark(binding,closed(hood[i]),.00283 if not i else .0016,(0,.0017,-.0008))
    tie=[cape(-.39+i*.92/36,.223+.063*i/36,.009) for i in range(37)]
    for j in (-1,1):
        strand((16,'66513c'),[p+V((0,j*.005,0)) for p in tie],.00315,6)
    q=tie[24]
    tube((6,'9b815b'),q+V((0,.012,0)),q-V((0,.012,0)),.0057,12)


def legs(s):
    set_group('CYB_leg')
    overtrousers(s)
    # A gaiter with loose folds sits over the heel of a high boot.
    form=[(.076,.145,.019,.049,.067),(.126,.146,.023,.055,.064),
          (.157,.143,.017,.06,.063),(.207,.145,.011,.057,.062),
          (.295,.145,.006,.067,.075),(.354,.141,.003,.072,.084),
          (.406,.135,-.009,.068,.08),(.475,.132,-.038,.068,.083)]
    def surface(a,y):
        x,z,w,d=loft(form,y)
        bunch=bell((y-.175)/.08)+.54*bell((y-.409)/.071)
        q=.0027*sin(a*8-y*9)+.00196*cos(13*a+y*34)
        q+=bunch*(.00652*cos(114*y+sin(a*2.3+y*23))+.0024*cos(215*y+sin(a*3)))
        q+=.0023*sin(a*5.1+y*17)*cos(a*9-y*5)
        return V((s*(x+sin(a)*(w+q)),y,z-cos(a)*(d+q)))
    rows=[loop(surface,.082+.408*t/74,52)for t in range(75)]
    panel((17,'454343'),rows,True,s<0)
    for i in (4,9,16,60,68):
        mark((17,'302e2c'),closed(rows[i]),.0023,(0,.0012,0))
    for i in (10,39):
        mark((17,'524f45'),[r[i]for r in rows],.0021,(.0011*s,0,-.0005))
    shoe(s)


def arm(s):
    set_group('CYB_arm')
    if s<0:
        sleeve(s)
    else:
        def outer(a,y):
            x,z,w,d=loft(arm_profile,y)
            q=.0025*sin(8*a+14*y)+.0027*sin(13*a-22*y)
            q+=(.0095*sin(128*y+1.17*cos(a*3.3+y*12))+.0023*cos(14*a+y*44))*bell((y-1.195)/.078)
            return V((x+sin(a)*(w+q),y,z-cos(a)*(d+q)))
        rows=[loop(outer,1.133+.319*j/77,48)for j in range(78)]
        panel((40,'494945'),rows,True)
        for i in (0,1,3,6,10,19,57):
            mark((17,'343434'),closed(rows[i]),.0025,(.0012,0,-.0013))
        def case(a,y,lift=0.):
            x,z,w,d=loft(arm_profile,y)
            taper=.776+.152*window(.891,.959,y)
            return V((x+sin(a)*(w*taper+lift),y,z-cos(a)*(d*taper+lift)))
        rows=[loop(case,.879+.27*t/46,56)for t in range(47)]
        panel((22,'262624'),rows,True)
        for i in (0,2,6,12,15,17,36,37,40,43,45):
            mark((6,'676661'),closed(rows[i]),.0029)
        for j in range(5):
            rows=[]
            for k in range(35):
                t=k/34
                row=[]
                for i in range(17):
                    u=i/16
                    a=tau*(j-.24+.89*u)/5+.187*t
                    y=.898+.207*t+.022*sin(a+.4)*t+.006*sin(u*pi)
                    row.append(case(a,y,.0037+.0027*sin(u*pi)**.47))
                rows.append(row)
            panel((41,'97948b') if j!=3 else (6,'77736a'),rows)
            for path in ([r[0]for r in rows],rows[0],rows[-1]):
                strand((6,'494745'),path,.0016,5)
            for y in (3,-4):
                for x in (3,-4):
                    q=rows[y][x]
                    ellipsoid((6,'635d52'),q,(.0023,.0024,.0028),9,5)
        strip=[case(1.36+.19*i/30,.909+.151*i/30,.0071)for i in range(31)]
        strand((6,'393833'),strip,.00214,6)
        strand((28,'d98a48'),[p+V((.0018,0,0))for p in strip],.00079,5)
        ellipsoid((6,'5f5950'),(.317,1.116,.02),(.011,.036,.034),26,14)
    set_group('CYB_glove')
    glove(s)


def rook():
    set_group('CYB_body')
    coat()
    straps(coat_shell())
    belt()
    rain_cape()
    set_group('CYB_head')
    face(crop,scout=True)
    for s in (-1,1):
        arm(s)
        legs(s)
