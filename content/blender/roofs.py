"""The intake's service gantry and the weather instruments on the east roof."""
from geometry import (V, cos, sin, tau, box, beam, tube, strand, cable, rails, ellipsoid, geom,
                      METAL, STEEL, DARK, RUST)
from outfitting import casing, GASKET, TRIM

ZINC=(49,'8b8b7c')
FLAKE=(48,'b65e2e')
STONE=(54,'96978a')
MARINE=(54,'425957')
WHITE=(54,'d8d5bf')
SEAL=(22,'222522')


def mast(x,y,z):
    """Sonic head, shielded temperature probe, junction box and guy wires."""
    def p(u,h,d):
        return V((x+u,y+h,z+d))
    casing(MARINE,p(0,.151,0),(.812,.323,.852),.065)
    tube(DARK,p(0,.296,0),p(0,.402,0),.301,17)
    tube(ZINC,p(0,.4,0),p(0,3.56,0),.072,16,.047)
    for h in (.412,1.122,1.873,2.76,3.312):
        tube(SEAL,p(0,h,0),p(0,h+.085,0),.092,14)
    for i in range(3):
        a=tau*i/3-.25
        c,d=cos(a),sin(a)
        base=p(c*1.16,.071,d*1.16)
        box(METAL,base,(.19,.159,.24))
        beam(TRIM,base,p(c*.043,.911,d*.043),.054,.033)
        tube(ZINC,base,p(c*.048,2.818,d*.048),.011,5)
        # Pairs of piezoelectric sensors sit across an open measuring volume.
        u,w=.18*c,.18*d
        strand(ZINC,[p(0,3.39,0),p(.142*c,3.39,.142*d),p(u,3.445,w),
                     p(u,3.827,w),p(.144*c,3.867,.144*d),p(0,3.867,0)],.018,7)
        tube(GASKET,p(u,3.437,w),p(u,3.52,w),.037,9)
        tube(GASKET,p(u,3.757,w),p(u,3.832,w),.037,9)
    tube(WHITE,p(0,3.13,0),p(0,3.379,0),.089,16,.105)
    tube(WHITE,p(0,3.362,0),p(0,3.411,0),.134,16)
    tube(TRIM,p(0,3.854,0),p(0,3.919,0),.096,16,.066)
    beam(ZINC,p(0,1.888,0),p(1.173,1.888,0),.078,.074)
    beam(ZINC,p(0,1.148,0),p(.865,1.875,0),.045,.045)
    tube(DARK,p(1.,1.874,0),p(1.,2.471,0),.107,12)
    for k in range(9):
        h=1.924+.067*k
        tube(WHITE,p(1.,h,0),p(1.,h+.042,0),.239,22,.168)
    tube(WHITE,p(1.,2.52,0),p(1.,2.554,0),.242,22,.162)
    casing(STONE,p(0,1.236,.188),(.361,.561,.241),.035)
    for k in range(2):
        u=(-1 if k else 1)*.076
        strand(SEAL,[p(u,1.05,.19),p(u,.818,.192),p(u,.702,.148),
                     p(u,.644,.087),p(u,.321,.087)],.016,7)
    cable(SEAL,p(.168,1.422,.171),p(1.,1.961,0),.208,.016,10)


def weather_roof():
    """Pressure dome, sensor head and gutter on the exposed weather room."""
    y=6.959
    mast(8.94,y,-1.504)
    # A cream radome and short plinth, visible over the glazing from both spawns.
    x,z=6.47,-2.735
    tube(TRIM,(x,y-.023,z),(x,y+.37,z),.608,32,.565)
    tube(DARK,(x,y+.32,z),(x,y+.48,z),.685,40)
    ellipsoid(WHITE,(x,y+.69,z),(.684,.724,.684),32,14)
    for h in (.428,.586):
        tube(ZINC,(x,y+h,z),(x,y+h+.036,z),.693,40)
    for j in range(12):
        a=j*tau/12
        a0=V((x+.66*cos(a),y+.469,z+.66*sin(a)))
        tube(METAL,a0,a0+V((0,.103,0)),.027,6)
    tube(SEAL,(x,y+.185,z),(8.803,y+.186,-1.503),.056,10)
    for s in (-1,1):
        z=-2.25+s*2.126
        box(TRIM,(9.52,y-.124,z),(9.805,.19,.134))
        for j in range(12):
            x=4.91+.831*j
            box(STEEL,(x,y-.15,z+.052*s),(.048,.256,.08))
    # Duct cap with two louvred sides in the shadow of the lattice tower.
    casing(MARINE,(13.487,y+.327,-1.559),(1.235,.66,1.442),.071)
    casing(ZINC,(13.487,y+.65,-1.559),(1.34,.077,1.567),.044)
    for j in range(6):
        box(TRIM,(13.487,y+.139+j*.079,-.815),(1.163,.046,.096))


def dish_mount(base,axis,lateral,center,rim):
    """Bearing, inspection deck, rear ribs and elevation pivots."""
    y=7.325
    x,z=base.x,base.z
    for h,r in ((.162,.462),(.317,.341),(1.35,.373)):
        tube(METAL,base+V((0,h,0)),base+V((0,h+.082,0)),r,24)
    for j in range(8):
        a=j*tau/8
        foot=V((x+cos(a)*.741,y+.081,z+sin(a)*.741))
        beam(ZINC,foot,base+V((cos(a)*.224,.857,sin(a)*.224)),.082,.118)
        tube(TRIM,foot-V((0,.114,0)),foot+V((0,.044,0)),.159,9)
    joint=center-.19*axis
    tube(METAL,joint-axis*.238,center,.373,24)
    for s in (-1,1):
        p=joint+s*lateral*.596
        tube(ZINC,joint,p,.172,21)
        tube(FLAKE,p,p+s*lateral*.089,.217,21)
        tube(STEEL,p+s*lateral*.091,p+s*lateral*.134,.102,12)
        beam(METAL,base+lateral*s*.216+V((0,.82,0)),p,.18,.194)
    # The outer ring takes the weight of the segmented petals.
    for r in (.779,1.456,2.082):
        loop=[rim(r,i*tau/36)-axis*.074 for i in range(37)]
        strand(TRIM,loop,.028,6)
    cable(SEAL,center-axis*.27,V((x+.871,y+.173,z-.556)),.67,.034,12)
    tube(SEAL,(x+.872,y+.168,z-.558),(-2.192,y+.159,z-.558),.052,8)
    for s in (-1,1):
        edge=-2.1+s*2.258
        rails((-9.955,y,edge),(-1.618,y,edge),7,METAL,.032,.914)
        # A small number of sleeves have surviving safety paint.
        for j in (0,3,6):
            u=-9.955+j*8.337/7
            tube(FLAKE,(u,y+.523,edge),(u,y+.848,edge),.041,10)
    rails((-9.955,y,-4.363),(-9.955,y,.158),4,METAL,.032,.914)
    # A narrow, folded rectangular exhaust offsets the round dish.
    casing(MARINE,(-2.318,y+.548,-2.88),(1.016,1.122,1.68),.06)
    for j in range(5):
        box(DARK,(-2.318,y+.46+j*.113,-2.032),(.857,.059,.037))
        box(TRIM,(-2.318,y+.501+j*.113,-2.),(.909,.038,.152))
    casing(ZINC,(-2.318,y+1.102,-2.878),(1.163,.121,1.903),.041)
    tube(RUST,(-2.316,y+.798,-2.926),(-2.316,y+1.376,-2.926),.243,18)
    tube(METAL,(-2.316,y+1.351,-2.926),(-2.316,y+1.487,-2.926),.332,18,.272)


def intake_grille(x,z,s):
    """Folded vanes riding on a pair of return channels in front of the fans."""
    def p(u,h,d):
        return V((x+u,h,z+s*d))
    box(DARK,p(0,5.54,.132),(3.208,2.,.089))
    for side in (-1,1):
        u=.78*side
        tube((2,'111819'),p(u,5.529,.167),p(u,5.529,.185),.748,38)
        for k in range(9):
            a=k*tau/9+.41*side
            blade=[]
            for r,b,d in ((.12,-.16,.188),(.668,.03,.189),(.665,.31,.216),(.26,.39,.211),(.12,.35,.201)):
                blade.append(p(u+r*cos(a+b),5.529+r*sin(a+b),d))
            geom((49,'59615a'),blade,[(0,1,2),(0,2,3),(0,3,4)],True)
        tube(METAL,p(u,5.529,.182),p(u,5.529,.218),.182,18,.128)
    for i in (-1,0,1):
        u=1.537*i
        box(ZINC,p(u,5.54,.26),(.079,2.022,.192))
        for j in range(5):
            a=p(u,4.651+j*.43,.353)
            tube(STEEL,a,a+V((0,0,s*.021)),.024,6,smooth=False)
    for i in (-1,1):
        box(ZINC,p(0,5.539+i*.981,.269),(3.23,.07,.208))
    for j in range(11):
        h=4.682+j*.17
        for side in (-1,1):
            a=p(0,h,.295)
            d=-.072 if (j,side,s)==(6,-1,1) else 0.
            b=p(1.522*side,h+d,.295+.38*d)
            beam((49,'7a7d72') if j%4 else (49,'626962'),a,b,.152,.048)
            shift=V((0,-.026,s*.075))
            beam(TRIM,a+shift,b+shift,.021,.044)
    # One heavy weather hood with a thin bright folded lip.
    casing(MARINE,p(0,6.586,.172),(3.481,.124,.338),.044)
    box(ZINC,p(0,6.561,.35),(3.507,.081,.027))
