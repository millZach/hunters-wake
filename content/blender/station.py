"""Tide Station, with identical north and south access to the main deck."""
from geometry import *
from yard import glazing, hatch, service_islands
from harbor import intake, service_pier


def dish(at):
    base=V(at)
    axis=V((-.55,.58,.60)).normalized()
    x=axis.cross(V((0,1,0))).normalized()
    y=axis.cross(x)
    tube(STEEL,base,base+V((0,1.45,0)),.29,16)
    tube(TREAD,base+V((0,1.45,0)),base+V((0,1.71,0)),.52,16)
    center=base+V((0,1.84,0))
    def rim(r,t):
        return center+axis*(r*r*.155)+(x*cos(t)+y*sin(t))*r
    for i in range(36):
        a,b=i*tau/36,(i+1)*tau/36
        for j in range(5):
            r1,r2=.025+j*.43,.025+(j+1)*.43
            points=[rim(r1,a),rim(r2,a),rim(r2,b),rim(r1,b)]
            geom((3,'bbbbb0') if i%7 else (3,'979e9c'),points,[(0,1,2,3)],True)
            if i%3==0:
                tube(METAL,rim(r1,a)-axis*.07,rim(r2,a)-axis*.07,.034,6)
        tube(STEEL,rim(2.175,a),rim(2.175,b),.041,6)
        if i%12==0:
            tube(METAL,rim(2.10,a),center+axis*2.03,.031,6)
    tube(DARK,center+axis*1.91,center+axis*2.19,.14,10,.20)
    tube(WHITE,center+axis*2.19,center+axis*2.30,.16,10)


def beacon(x,y,z):
    for i in (-1,1):
        beam(METAL,(x-.65*i,y,z),(x,y+5,z),.083)
        beam(METAL,(x,y,z-.65*i),(x,y+5,z),.083)
    for i in range(7):
        h=y+i*.69; r=.65*(1-i/7)
        tube(TREAD,(x-r,h,z),(x+r,h,z),.033)
        tube(METAL,(x,h,z-r),(x,h,z+r),.033)
        tube(METAL,(x-r,h,z),(x+r*.83,h+.69,z),.024)
        tube(METAL,(x,h,z-r),(x,h+.69,z+r*.83),.024)
    tube(STEEL,(x,y+4,z),(x,y+7.6,z),.05)
    tube((7,'ff7446'),(x,y+7.38,z),(x,y+7.62,z),.094)
    for i in range(5):
        tube(METAL,(x-.8,y+5.1+.27*i,z),(x+.8,y+5.1+.27*i,z),.017,5)


def lamp(x,y,z,s=1,c=AMBER):
    box(DARK,(x,y,z),(.27,.52,.15))
    tube(c,(x,y-.16,z+s*.1),(x,y+.16,z+s*.1),.105,10)
    for oy in (-.18,-.065,.065,.18):
        tube(METAL,(x,y+oy-.011,z+s*.1),(x,y+oy+.011,z+s*.1),.122,10)
    for ox in (-.073,.073):
        tube(DARK,(x+ox,y-.18,z+s*.19),(x+ox,y+.18,z+s*.19),.009,5)


def room(x1,x2,z1,z2,roof,name):
    # The collision envelope includes glazing, rain pipes, sills and the
    # hatch hardware. Recess the wall behind those finishes so a shoulder
    # following the playable boundary has room to clear the frame.
    collider(name,(x1,3.60,z1),(x2,roof,z2))
    box(EARTH,((x1+x2)/2,3.834,(z1+z2)/2),(x2-x1,.468,z2-z1))
    box(METAL,((x1+x2)/2,roof+.08,(z1+z2)/2),(x2-x1+.08,.19,z2-z1+.08))
    for x in (x1+.119,x2-.119):
        for z in (z1+.136,z2-.136):
            box(PAINT,(x,(3.60+roof)/2,z),(.235,roof-3.60,.27))
            for h in (4.11,5.48,6.36):
                box(METAL,(x,h,z),(.239,.046,.278))
    x1+=.35;x2-=.35;z1+=.394;z2-=.394
    slab(PAINT,(x1,3.60,z1),(x2,roof,z2))
    box(EARTH,((x1+x2)/2,3.88,(z1+z2)/2),(x2-x1+.16,.56,z2-z1+.16))
    box(METAL,((x1+x2)/2,roof+.08,(z1+z2)/2),(x2-x1+.5,.19,z2-z1+.5))
    box(STEEL,((x1+x2)/2,roof-.08,(z1+z2)/2),(x2-x1+.18,.23,z2-z1+.18))
    for z,s in ((z2,1),(z1,-1)):
        for j in range(int((x2-x1)/.25)):
            box((20,'707a76'),(x1+.154+j*.25,(roof+4.16)/2,z+s*.019),(.045,roof-4.16,.047))
        for i in range(4):
            x=x1+.36+i*(x2-x1-.72)/3
            box(STEEL,(x,(roof+3.65)/2,z+s*.073),(.135,roof-3.65,.118))
        if x1<0:
            # Intakes with asymmetric broken slats
            x=x1+2.25
            box(DARK,(x,5.54,z+s*.14),(3.21,2,.13))
            for j in range(11):
                box(METAL if j%3 else STEEL,(x,4.67+j*.17,z+s*.22),(3.05,.076,.19))
            for i in (-1,0,1):
                box(PAINT,(x+1.54*i,5.54,z+s*.36),(.065,2,.085))
            start=x1+4.3
        else:
            start=x1+.56
        end=x2-.57
        n=max(2,int((end-start)/1.03))
        for i in range(n):
            width=(end-start)/n
            x=start+(i+.5)*width
            box(METAL,(x,5.48,z+s*.155),(width,1.78,.12))
            glazing(x,z,width,s,(i==2 and x1>0) or (i==0 and x1<0))
            if (i+1)%3==0:
                for row in range(5):
                    box((2,'605e4b'),(x,5.85-.088*row,z+s*.246),(width-.083,.023,.012))
            box(STEEL,(x,5.89,z+s*.25),(width,.051,.05))
        box(TREAD,((end+start)/2,4.58,z+s*.22),(end-start+.2,.085,.34))
        for i in [x1+.25,x2-.27]:
            tube(RUST,(i,3.62,z+s*.172),(i,roof-.2,z+s*.172),.08,22)
            for h in (4.22,5.76,6.39):
                tube(METAL,(i,h,z+s*.172),(i,h+.058,z+s*.172),.091,18)
                box(STEEL,(i,h+.029,z+s*.089),(.188,.052,.164))
        lamp(x2-.45,6.36,z+s*.28,s)
    for x,s in ((x1,-1),(x2,1)):
        box(DARK,(x+s*.041,4.93,-2),( .21,2.65,1.8))
        box((3,'536669'),(x+s*.17,4.91,-2),(.085,2.51,1.62))
        hatch(x,-2,s)
        box(AMBER,(x+s*.21,6.50,-2),(.11,.08,1.2))


def stairs(s):
    z0=2 if s==1 else -6
    z1=z0+8*s
    collider("stair"+str(s),(0,0,min(z0,z1)),(3.6,3.6,max(z0,z1)),'N' if s==1 else 'S')
    for j in range(21):
        h=3.6-(j+.45)*3.6/21
        z=z0+s*(j+.48)*8/21
        box((13,'494643'),(1.8,h-.079,z),(3.54,.109,.368))
        # Real pickets cast through gaps at the tread lip and catch wet light.
        for k in range(61):
            box((33,'636357'),(.063+k*.0579,h-.019,z),(.012,.047,.326))
        for k in (-1,0,1):
            box((33,'4d524e'),(1.8,h-.013,z+k*.112),(3.518,.033,.014))
        box(TREAD,(1.8,h-.067,z+.18*s),(3.6,.14,.055))
        box(RUST if j%5 else YELLOW,(1.8,h+.008,z+.175*s),(3.53,.018,.046))
        for x in (.28,3.32):
            box(STEEL,(x,h+.012,z),(.074,.02,.24))
            for off in (-.074,.074):
                tube(METAL,(x,h+.012,z+off),(x,h+.032,z+off),.024,6)
        for x in (.112,1.8,3.488):
            bolt((x,h-.069,z+s*.213),s,.017)
        for x in (.86,2.74):
            box((33,'373a36'),(x,h+.013,z+.115*s),(.78,.016,.054))
            for k in range(7):
                box((33,'93845e'),(x+(k-3)*.105,h+.022,z+.116*s),(.025,.006,.042))
    for x in (.026,3.574):
        a=V((x,3.6,z0)); b=V((x,0,z1))
        beam(TREAD,a-V((0,.172,0)),b-V((0,.172,0)),.178,.33)
        beam(RAIL,a-V((0,.064,0)),b-V((0,.064,0)),.195,.06)
        rails(a,b,7,RAIL,.046,1.14)
        for k in range(1,4):
            p=a.lerp(b,k/4)
            tube(METAL,p,(p.x,-.18,p.z),.092,9)
        for j in range(8):
            p=a.lerp(b,j/7)
            box(METAL,p+V((0,.018,0)),(.18,.09,.18))
            tube(STEEL,p+V((0,.97,0)),p+V((0,1.04,0)),.058,10)
            for sign in (-1,1):
                foot=p+V((sign*.066,.039,sign*.063))
                tube(STEEL,foot,foot+V((0,.046,0)),.023,6)
    for x in (-.025,3.625):
        collider("handrail"+str(s)+"_"+str(x),(x-.045,-.01,min(z0,z1)+.23),(x+.045,4.64,max(z0,z1)-.23))


def deck():
    slab(CON,(-15,-1.6,-24),(21,0,20),"apron")
    slab(LIGHT,(-11,3.1,-6),(15,3.6,2),"landing")
    # The service tunnel and driver bays stay open all the way through.
    for i,(x1,x2) in enumerate([(-11,-10.22),(-5.48,-4.90),(-.55,.18),(3.55,4.88),(10.16,10.94),(14.12,15)]):
        if i in (3,4):
            slab(CON,(x1,-.05,-6),(x2,3.12,2),'tunnel_'+str(i))
        for z in (1.68,-5.68):
            slab(LIGHT,(x1-.06,-.05,z-.36),(x2+.06,3.19,z+.36),'pier_'+str(i)+'_'+str(z))
            box(EARTH,((x1+x2)/2,.39,z),(x2-x1+.22,.78,.86))
            box(EARTH,((x1+x2)/2,2.89,z),(x2-x1+.4,.43,1.01))
    for s,z in ((1,2),(-1,-6)):
        box(PAINT,(2,3.31,z+s*.03),(26.15,.46,.15))
        for k in range(26):
            box(EARTH,(-10.5+k,3.28,z+s*.114),(.031,.49,.035))
        for a,b in [(-10.9,-.03),(3.63,14.94)]:
            rails((a,3.61,z),(b,3.61,z),9)
            collider(f'deck_edge_{a}_{z}',(a,3.60,z-.04),(b,4.63,z+.04))
        lamp(-5.18,2.25,z+s*.12,s)
        lamp(10.52,2.25,z+s*.12,s,AMBER)
        for x in (4.58,10.35):
            box((18,'d8a343'),(x,1.33,z+s*.135),(.25,1.5,.055))
        stairs(s)
    for x in (-11,15):
        rails((x,3.6,-6),(x,3.6,2),6)
        collider('end'+str(x),(x-.04,3.6,-6),(x+.04,4.64,2))
    room(-10.4,-1.14,-4.63,.42,7.15,"pumps")
    room(4.60,14.43,-4.47,-.03,6.79,"operations")
    dish((-5.51,7.25,-1.8))
    beacon(12.1,6.97,-2.4)
    for x in (-8.7,-8.06,-7.42,6.27,6.83):
        y=7.26 if x<0 else 6.90
        tube(METAL,(x,y,-2.27),(x,y+.87,-2.27),.24,10)
        tube(STEEL,(x,y+.83,-2.27),(x,y+.99,-2.27),.32,12,.29)
    for x in (-9.86,-8.77,-6.2,-3,-2.5,5.12,5.42,5.76,6.13,8.94,9.28,9.66):
        r=rnd(.061,.147)
        tube(rng.choice([TREAD,METAL,STEEL]),(x,2.82,-6.16),(x,2.82,2.16),r,9)
        for z in (-5,0,1.5):
            tube(DARK,(x,2.82,z-.048),(x,2.82,z+.048),r+.045,9)
    for z in (-5.15,-3.04,-.92,1.18):
        beam(METAL,(4.85,2.71,z),(10.18,2.71,z),.19,.13)
        for x in (5.01,10.03):
            tube(RUST,(x,0,z),(x,2.72,z),.084)
        box(RUBBER,(7.5,2.55,z),(1.28,.12,.29))
        box(MINT,(7.5,2.46,z),(1.12,.067,.17))
    for x in (4.95,10.1):
        for h in (.44,1.81,2.15):
            tube(METAL,(x,h,-6),(x,h,2),.066)
    # Cross-deck service lines hang above the playable clearance.
    for j in range(3):
        cable(RUBBER,(-5.5,7.55,-1.9+j*.16),(12,10.9,-2.5+j*.16),2.0+.3*j,.039,24)
    for z in (1.16,-5.26):
        for x in (-9.45,-3.62,7.63,12.76):
            box((19,'ba8b47'),(x,3.609,z),(2.23,.013,.075))


from outfitting import cargo as crate, bolt, registration, FILM, TRIM, MOUNT


def details():
    service_islands()
    for x,z,w,h in ((-7.3,5.7,2.21,1.47),(-9.47,5.7,1.8,.97),(12.4,8.8,2.15,1.62),
                    (14.25,8.66,1.33,1.22),(11.7,-13.1,2,1.42),(-7.8,-9.62,2.28,1.73),
                    (-9.94,-10.05,1.72,1.02),(16.4,-18,1.85,1.38)):
        crate(x,z,0,w,h,1.56)
    for z in (-18,-9,4,14):
        x=18.3
        slab(CON,(x-.44,-.15,z-.43),(x+.44,5.34,z+.43),f'pylon_{z}')
        box(EARTH,(x,4.86,z),(1.3,.62,1.2))
        lamp(x,2.6,z+.49)
    for i in range(3):
        x=17.4+.86*i
        tube(TREAD if i==0 else METAL,(x,5.36,-28),(x,5.36,27),.32,16)
        for j in range(14):
            z=-25+4*j
            tube(DARK,(x,5.36,z),(x,5.36,z+.18),.375,16)
    for s in (-1,1):
        z=19.72 if s==1 else -23.72
        for a,b in ((-15,-7.6),(8.56,20.85)):
            rails((a,0,z),(b,0,z),7,METAL,.051)
        # Open-sided shelter at each spawn.
        for x in (-7.57,8.51):
            slab(CON,(x-.31,-.1,z-3.5),(x+.31,4.74,z+3.5),'spawn'+str(x)+str(z))
            lamp(x,2.47,z-s*3.5,-s)
        box(EARTH,(.5,4.86,z),(17.57,.47,7.24))
        for j in range(6):
            box(METAL,(.5,4.45,z-3.37+j*1.36),(16.1,.39,.17))
        for x in (-6.5,-6.22,6.54):
            tube(RUST,(x,4.09,z-3.57),(x,4.09,z+3.57),.121,12)
        intake(s,z)
    # Quayside paint, bollards, broken pickets and shore fenders.
    for z in range(-23,20,4):
        x=-14.73
        tube(DARK,(x,.01,z),(x,.51,z),.19,12)
        tube(RUST,(x,.48,z),(x,.58,z),.26,12)
        if z%3!=0:
            rails((x,0,z+.27),(x,0,z+3.62),3,METAL,.038,.92)
    for z in (-22,17,8,-10):
        for side in (-1,1):
            x=16.4 if side==1 else -13.8
            tube(RUBBER,(x,.032,z),(x,.15,z),.47,16)
            tube(YELLOW,(x,.15,z),(x,.44,z),.36,16,.28)
            ellipsoid(YELLOW,(x,.45,z),(.275,.247,.275),12,7)
    for x in (-12.5,16.1):
        for j in range(16):
            box((19,'b3a974'),(x,.009,-22.45+2.62*j),(.078,.012,1.65))
    service_pier()
    set_group("APRON")
    # Lamps, panel markers and a sealed pump cabinet in the lower bay.
    for x in (-9.3,12.8):
        slab(METAL,(x-.74,0,-4.2),(x+.74,2.26,-3.40),'cabinet'+str(x))
        box(PAINT,(x,1.15,-3.36),(1.32,1.95,.12))
        for j in range(5):
            box(DARK,(x,1.52+j*.094,-3.27),(.92,.032,.06))
        box(AMBER,(x+.28,1.3,-3.24),(.094,.081,.073))
    waterline()


def waterline():
    """Small-scale tide marks, plant debris, mooring ropes and rubber fenders."""
    # A private seed keeps dressing independent of changes to the landscape.
    rand=Random(16767)
    r=rand.uniform
    set_group('INTERTIDAL')
    for sign in (-1,1):
        z=19.05 if sign==1 else -23.05
        x=-6.36 if sign==1 else 7.27
        box(METAL,(x,.051,z),(1.36,.102,.98))
        tube(RUST,(x,.072,z),(x,.505,z),.222,17,.173)
        tube(DARK,(x,.47,z),(x,.586,z),.327,19)
        for j in range(5):
            t=j/5
            last=None
            for k in range(21):
                a=k*tau/20+.072*j
                p=V((x+cos(a)*(.236+.093*t),.118+.065*j+.013*cos(a),z+sin(a)*(.247+.052*t)))
                if last is not None:tube((17,'a08759'),last,p,.037,7,caps=False)
                last=p
        cable((17,'846642'),(x-.25,.39,z),(x+.18,.1,z-sign*1.78),.09,.043)
        float_pos=V((x+.12,.34,z-sign*1.78))
        ellipsoid((1,'c28520'),float_pos,(.274,.304,.33),18,13)
        for y in (-.12,.12):
            tube(RUBBER,float_pos+V((0,y-.023,0)),float_pos+V((0,y+.023,0)),.295,21)
        for i in range(68):
            p=V((x+r(-.81,.46),.01,z-sign*r(.3,3.1)))
            if i%3:seaweed(p,rand)
        for pier in (-10.61,-5.18,-.19,4.21,10.52,14.58):
            for k in range(45):
                nx=pier+r(-.39,.39)
                h=r(.02,.78)
                nz=-2+sign*4.116
                d=r(.009,.051)
                ellipsoid((4,'9b977d'),(nx,h,nz),(d,d*.73,d*.78),6,4,.25)
            for k in range(9):
                seaweed(V((pier+r(-.6,.6),.013,-2+sign*r(4.15,4.31))),rand)
        for k in range(31):
            seaweed(V((rand.choice([r(-.24,.3),r(3.19,3.86)]),.006,-2+sign*r(11.98,12.59))),rand)
    for i in range(80):
        seaweed(V((r(-14.81,-14.03),.007,r(-22,19))),rand)
    for x in (-14.73,):
        for z in (-18,-11,-4,3,12):
            tube(RUBBER,(x-.294,-1.4,z),(x-.294,.17,z),.271,17)
            for j in range(4):
                tube(TREAD,(x-.294,-1+j*.28,z),(x-.294,-.95+j*.28,z),.294,17)


def seaweed(p,rand):
    a=rand.uniform(-pi,pi)
    d=V((cos(a),0,sin(a)))
    right=V((-sin(a),0,cos(a)))
    length=rand.uniform(.18,.87)
    width=rand.uniform(.019,.071)
    vertices=[]; faces=[]
    for j in range(8):
        t=j/7
        center=p+length*t*d+V((0,.044*abs(sin(5*t)),0))+.092*right*sin(8*t)
        half_width=width*sin(.08+3*t)
        vertices.extend([center-right*half_width,center+right*half_width+V((0,.017,0))])
        if j:faces.append((2*j-2,2*j,2*j+1,2*j-1))
    geom((9,rand.choice(['51411e','705323','4e5522','34361b'])),vertices,faces,True)
