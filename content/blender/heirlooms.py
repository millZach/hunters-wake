"""The hunters' hollow shell artefacts. Positive lengths point along local -Z."""
from math import cos, sin, pi, tau, copysign
from geometry import geom, set_group, strand, ellipsoid

bone = (6, 'b5ab96')
wear = (6, 'd6c7a5')
smoke = (29, '514944')
root = (29, '2d3031')
amber = (31, 'aa5325')
honey = (31, 'd29050')
bronze = (2, 'a47950')
pale = (2, 'e2bb81')
linen = (22, '595045')
jade = (28, '5cdddc')
ember = (28, 'f9b160')


def samples(points, count=5):
    """Smooth a small series of drawn sections through the original knots."""
    for j in range(len(points)-1):
        a,b,c,d = (points[max(0,min(j+o,len(points)-1))] for o in (-1,0,1,2))
        for i in range(count):
            t=i/count
            yield tuple(B+.5*t*((C-A)+t*((2*A-5*B+4*C-D)+t*(3*(B-C)+D-A)))
                        for A,B,C,D in zip(a,b,c,d))
    yield points[-1]


def shell(mat, sections, sides=18, power=.75, side=0):
    pts=[];faces=[]
    # Each painted profile describes length, centre, half-height, width
    # and optionally the lateral distance of a paired scale.
    for j,section in enumerate(samples(sections)):
        z,h,r,w=section[:4]
        x=side*section[4] if side else 0.
        for k in range(sides):
            angle=k*tau/sides
            u,v=cos(angle),sin(angle)
            pts.append((x+max(.00025,w)*copysign(abs(u)**power,u),
                        h+max(.00025,r)*copysign(abs(v)**power,v),-z))
            if j:
                a=(j-1)*sides+k;b=(j-1)*sides+(k+1)%sides
                faces.append((a,a+sides,b+sides,b))
    faces.extend([tuple(range(sides)),tuple(range(len(pts)-1,len(pts)-sides-1,-1))])
    geom(mat,pts,faces,True)


def vein(mat, line, weight=.0012, side=1, sides=6):
    pts=[(x*side,y,-z) for z,y,x in samples(line,6)]
    radii=[weight*(.117+.883*sin(pi*k/(len(pts)-1))**.49) for k in range(len(pts))]
    strand(mat,pts,radii,sides)


def crossing(start, end, width, height, radius, turns, pitch):
    """Frayed crossed wraps. The two rows of thread drift out of phase."""
    for j in range(turns):
        t=j/(turns-1)
        z=start+(end-start)*t
        centre=height(t)
        paths=[[] for _ in range(3)]
        for k in range(37):
            a=tau*k/36+.37*j
            c,s=cos(a),sin(a)
            w=width(t)+.0006*sin(3*a+j)
            h=radius(t)+.001*cos(2*a-j)
            wave=z+pitch*sin(a+.27*j)
            for strand_id in range(3):
                lift=.0026 if strand_id else 0.
                slide=(.00136 if strand_id==1 else -.0011) if strand_id else 0.
                paths[strand_id].append((c*(w+lift),centre+s*(h+lift),-wave+slide))
        strand((22,['4e483e','61584b','554a3f'][j%3]),paths[0],.0034,10)
        strand((22,'92806a'),paths[1],.00056,5)
        strand((22,'302d2b'),paths[2],.00065,5)


def prism():
    set_group('PRISM')
    # A low pale keel below a translucent droplet. Negative space under
    # the raised amber is visible from either player's shoulder.
    shell(root,[(-.204,-.016,.002,.004),(-.178,-.007,.025,.029),(-.151,.001,.031,.034),
                (-.092,.008,.026,.032),(-.036,.013,.022,.03),(.025,.023,.027,.032),
                (.088,.03,.024,.031),(.156,.024,.017,.023),(.259,.022,.006,.012),
                (.412,.026,.001,.002)])
    shell(bone,[(-.025,-.027,.002,.003),(.006,.003,.013,.016),(.048,.019,.011,.029),
                (.111,.014,.021,.035),(.151,.009,.021,.034),(.203,.012,.017,.03),
                (.262,.021,.011,.022),(.37,.021,.007,.015),(.457,.022,.004,.008),
                (.49,.026,.0008,.001)],22,.58)
    shell(smoke,[(.077,-.006,.002,.012),(.135,-.004,.008,.026),(.176,-.005,.008,.028),
                 (.218,.002,.008,.019),(.285,.009,.003,.011),(.397,.013,.002,.006),
                 (.467,.017,.0005,.002)])
    shell(bone,[(-.204,.025,.001,.002),(-.182,.016,.012,.032),(-.157,.006,.023,.037),
                (-.123,.007,.019,.035),(-.059,.019,.012,.031),(-.018,.033,.012,.032),
                (.044,.057,.006,.016),(.077,.063,.001,.001)])
    shell(amber,[(-.026,.053,.0008,.002),(.018,.058,.008,.023),(.069,.067,.016,.031),
                 (.115,.065,.02,.03),(.17,.056,.02,.025),(.239,.043,.014,.019),
                 (.304,.034,.007,.012),(.367,.03,.0007,.002)],24,1.)
    shell(honey,[(.011,.064,.001,.002),(.084,.079,.005,.011),(.121,.078,.004,.013),
                 (.192,.064,.004,.009),(.251,.049,.002,.007),(.344,.032,.0006,.0004)])
    shell(wear,[(-.184,-.039,.001,.002),(-.169,-.038,.006,.016),(-.123,-.038,.005,.02),
                (-.059,-.036,.004,.016),(-.028,-.031,.005,.013),(.004,-.009,.001,.006)])
    for s in (-1,1):
        shell(bone,[(-.196,.026,.002,.003,.017),(-.166,.006,.02,.009,.031),
                    (-.152,-.016,.022,.008,.03),(-.164,-.036,.008,.005,.021),
                    (-.174,-.043,.001,.001,.016)],14,.7,s)
        shell(bone,[(-.035,.062,.0006,.002,.014),(.012,.069,.003,.007,.023),
                    (.062,.06,.007,.007,.03),(.11,.038,.012,.008,.032),
                    (.144,.032,.009,.008,.03),(.239,.028,.007,.006,.022),
                    (.308,.025,.004,.004,.016),(.451,.024,.003,.003,.008),
                    (.49,.026,.0004,.0005,.002)],16,.56,s)
        shell(smoke,[(-.101,.024,.001,.002,.028),(-.052,.032,.009,.004,.033),
                     (-.026,.033,.015,.006,.033),(.033,.024,.014,.007,.035),
                     (.059,.032,.009,.004,.036),(.096,.034,.001,.002,.033)],14,.67,s)
        vein(bronze,[(-.189,.024,.028),(-.166,.008,.04),(-.154,-.015,.039),
                     (-.166,-.034,.026),(-.175,-.04,.016)],.0018,s)
        vein(pale,[(-.034,.063,.014),(.007,.071,.025),(.066,.063,.034),
                   (.108,.043,.039),(.171,.037,.034),(.257,.033,.025),
                   (.346,.028,.017),(.477,.027,.006)],.00125,s)
        vein(jade,[(.081,.026,.037),(.126,.022,.0375),(.165,.022,.0345),
                   (.205,.021,.03),(.25,.023,.024)],.00139,s,8)
        vein(root,[(.157,-.003,.032),(.209,.012,.03),(.261,.018,.025),(.343,.018,.017),
                   (.394,.019,.013),(.418,.021,.012)],.0017,s)
        for j in range(5):
            vein(amber,[(.009+j*.004,.056,.025),(.074,.069+j*.0025,.031-j*.0028),
                        (.136,.062+j*.0034,.029-j*.0022),(.226,.048+j*.001,.021-j*.0019),
                        (.309,.034,.011)],.00066,s)
        for j in range(8):
            z=.267+j*.0127
            vein(bronze,[(z,.022,.024-.0011*j),(z+.003,.026,.023-.0011*j),
                         (z+.008,.03,.021-.0011*j)],.00065,s)
        for j in range(3):
            ellipsoid(bronze,(.04*s,.032-.004*j,.025-.021*j),(.002,.004,.004),10,6)
            ellipsoid(root,(.0416*s,.032-.004*j,.025-.021*j),(.001,.0021,.0021),9,5)
    crossing(-.127,-.056,lambda t:.035-.004*t,lambda t:.007+.008*t,
             lambda t:.024-.003*t,11,.005)
    vein(jade,[(.15,.078,.0),(.193,.068,.0),(.246,.052,.0),(.307,.038,.0)],.00094)
    for z in (.383,.407,.426):
        ellipsoid(jade,(0,.029-(z-.383)*.07,-z),(.0025,.0014,.0043),10,6)


def spur():
    set_group('SPUR')
    # A cluster of overlapping shell leaves grows into an arched crest.
    shell(root,[(-.207,-.022,.003,.001),(-.186,-.015,.022,.026),(-.15,.0,.028,.026),
                (-.103,.014,.023,.025),(-.05,.023,.023,.024),(-.012,.024,.022,.026),
                (.012,.028,.029,.031),(.061,.064,.024,.021),(.13,.078,.021,.015),
                (.187,.071,.016,.011),(.247,.047,.012,.008),(.303,.01,.008,.005),
                (.335,-.033,.004,.002),(.35,-.061,.0006,.0006)],20,.84)
    shell(smoke,[(-.061,.03,.001,.004),(.0,.016,.03,.028),(.05,.056,.032,.027),
                 (.099,.078,.03,.02),(.17,.084,.022,.014),(.211,.072,.017,.011),
                 (.251,.054,.015,.008),(.297,.023,.008,.006),(.339,-.032,.003,.002),
                 (.35,-.061,.0005,.0005)],20,.65)
    shell(bronze,[(.136,.103,.001,.003),(.196,.095,.002,.007),(.242,.077,.002,.005),
                  (.306,.024,.002,.003),(.339,-.027,.002,.002),(.35,-.061,.0004,.0004)])
    shell(bone,[(-.021,-.039,.0006,.001),(.002,-.022,.006,.014),(.024,.014,.007,.021),
                (.058,.032,.007,.016),(.103,.049,.005,.014),(.149,.056,.003,.012),
                (.208,.049,.004,.009),(.269,.026,.003,.006),(.312,-.006,.002,.004),
                (.35,-.061,.0007,.0006)])
    crossing(-.149,-.061,lambda t:.027-.004*t,lambda t:.001+.021*t,
             lambda t:.029-.006*t,14,.008)
    # Build both faces of the sail. The fluted membrane bows out between
    # each radial pair of raised ribs, like the fan behind Mantle's jaw.
    def ray(t, v, side):
        ripple=sin(12*pi*t)
        d=-.043+.099*t
        e=-.059+.243*t-.027*sin(pi*t)
        h=.021+.046*t
        a=.053+.054*t+.062*sin(pi*t**.81)
        z=d*(1-v)+e*v-.026*v*(1-v)+.003*ripple*v
        y=h+(a-h)*v-.007*v*sin(12*pi*t)**2
        x=(.029-.012*t)*(1-v)+.002+.003*sin(pi*v)*ripple
        return x*side,y,-z
    for s in (-1,1):
        pts=[];faces=[]
        for j in range(97):
            for k in range(12):
                pts.append(ray(j/96,k/11,s))
                if j and k:
                    a=(j-1)*12+k-1
                    f=(a,a+12,a+13,a+1)
                    faces.append(f if s>0 else f[::-1])
        geom((31,'a66943'),pts,faces,True)
        for j in range(13):
            t=j/12
            path=[ray(t,k/20,s) for k in range(21)]
            x,y,z=path[-1]
            path.append((.001*s,y+.004-.002*t,z-.011*t))
            strand(pale if j%3==0 else bronze,path,
                   [.0035-.00265*k/20 for k in range(21)]+[.0003],8)
        for j in range(22):
            path=[ray((j+.5)/22,.16+.75*k/12,s) for k in range(13)]
            strand(honey,path,[.00018+.00029*sin(k*pi/12) for k in range(13)],5)
        vein(amber,[(-.046,.031,.03),(.013,.017,.032),(.05,.061,.027),
                    (.136,.091,.017),(.229,.072,.01),(.298,.027,.005),
                    (.347,-.054,.001)],.0034,s)
        vein(ember,[(.007,.012,.033),(.044,.051,.029),(.082,.071,.024),
                    (.135,.085,.018),(.23,.067,.012),(.284,.039,.006)],.00146,s)
        vein(pale,[(-.055,.037,.024),(-.011,.016,.032),(.008,-.004,.026),
                   (.03,.017,.023),(.082,.049,.019),(.153,.056,.013)],.0017,s)
        for j in range(9):
            t=j/8
            z=.066+.185*t
            y=.061+.021*sin(pi*t)-.012*t
            x=.024-.015*t
            shell((29,['554b42','474441','564f46'][j%3]),[
                (z-.024,y-.018,.001,.0008,x*.82),
                (z-.009,y-.006,.009,.0033,x),
                (z+.011,y+.005,.012-.004*t,.0031,x-.0011),
                (z+.034,y+.012-.016*t,.0006,.0006,x-.004)],10,.85,s)
        for j in range(5):
            z=-.202+.009*j
            shell(smoke,[(z-.009,-.026,.002,.001,.008),
                         (z,-.017+.003*j,.016,.006,.018),
                         (z+.016,.001+.003*j,.011,.006,.024),
                         (z+.039,.022+.003*j,.001,.002,.017)],10,.8,s)
        for k in range(5):
            ellipsoid(bronze,(s*(.021-.001*k),.071+.002*k,-.095-.014*k),
                      (.0037,.0028,.0046),9,5)
    strand(honey,[ray(j/96,1,1) for j in range(97)],.00195,7)



def cuff(alien):
    """Raised root nestled in the glove. Leave the palm and fingers free."""
    w=.052 if alien else .042
    height=-.077 if alien else -.056
    hide=(29,'3d3330') if alien else (22,'383636')
    trim=bronze if alien else smoke
    for band in (-1,1):
        z=.006+.031*band
        path=[]
        for i in range(27):
            arc=-.21+3.56*i/26
            x=cos(arc)*(w+.005*cos(2*arc))
            y=height+w*.91*sin(arc)+.005*cos(3*arc)
            path.append((x,y,-z+.003*sin(4*arc)))
        strand(hide,path,.0105,11)
        strand(trim,[(x*1.084,y+.007,z) for x,y,z in path],.003,8)
    for side in (-1,1):
        shell(trim,[(-.061,height+.017,.001,.001,w),(-.04,height+.021,.013,.01,w*.9),
                    (-.012,height+.026,.025,.012,w*.86),(.018,height+.029,.026,.014,w*.86),
                    (.038,height+.023,.014,.011,w*.91),(.063,height+.007,.001,.001,w*.88)],12,.69,side)
        for j in range(4):
            veil=(29,'655242') if alien else (6,'918673')
            shift=.017*j-.037
            vein(veil,[(shift,height+.049,.014),(shift+.012,height+.038,w*.73),
                       (shift+.015,height+.023,w*1.063),(shift+.018,height+.004,w*1.083)],
                 .0043,side)
        ellipsoid(bronze,(side*(.006+w),height+.025,-.003),(.0045,.012,.013),12,8)
        ellipsoid(ember if alien else jade,(side*(.009+w),height+.025,-.003),(.002,.0062,.0061),12,8)
    shell(hide,[(-.075,height+.028,.001,.001),(-.045,height+.03,.019,w*.78),
                (-.012,height+.041,.029,w),(.026,height+.043,.032,w),
                (.064,height+.036,.02,w*.77),(.081,height+.036,.001,.002)])


def carried_shell():
    """Seat either crest beyond the curled knuckles on the same dark stem."""
    import geometry as g
    # Geometry is already in Blender space. Gather the old tail scales above
    # the thumb and leave the whole spiral visible above the fingers.
    for (group,_),(points,_,_) in g.groups.items():
        if group==g.prefix:
            points[:]=[(x,.201+y*(.32 if y<0 else 1.),z) for x,y,z in points]
    shell(root,[(-.165,0,.003,.003),(-.154,0,.032,.032),(-.133,0,.039,.039),
                (-.119,0,.035,.035),(.12,0,.035,.035),(.149,0,.039,.039),
                (.17,.002,.034,.034),(.19,.012,.023,.023),(.203,.015,.01,.01)],28,1.)
    crossing(-.124,.135,lambda t:.035,lambda t:0.,lambda t:.035,23,.004)
    for top in (-.134,.142):
        for k in (-1,0,1):
            t=top+.006*k
            shell(bronze if k else ember,[(t-.003,0,.035,.035),(t,0,.041,.041),
                  (t+.003,0,.035,.035)],26,1.)
    # The same three enamel notches are visible below each little finger.
    for i in range(3):
        a=i*tau/3
        ellipsoid(pale,(.028*cos(a),.028*sin(a),.152),(.006,.006,.0035),10,6)


def hunt_gear():
    prism()
    cuff(False)
    spur()
    carried_shell()
