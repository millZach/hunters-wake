"""Dressed service viaduct, elevated surge tanks and rain-catch structures."""
from geometry import *
from outfitting import casing, bolt, registration, FILM, MOUNT, GASKET, INK, TRIM

TEAL=(33,'43585b')
ZINC=(33,'7b827a')
FLAKE=(1,'874931')
STRIPE=(18,'ca9852')


def service_pier():
    # There is no walkable surface beyond the old dock rail. Keep the
    # severed connection physically outside the apron and its spawn route.
    set_group("VIADUCT")
    rand=Random(19371)
    ra=rand.uniform
    z=-13
    for j in (-1,1):
        for y,h,d in ((.92,.08,.25),(1.23,.08,.25),(1.08,.31,.086)):
            box(TEAL,(-26.9,y,z+j*1.245),(21.37,h,d))
    for i in range(6):
        x=-16.42-4.18*i
        box(EARTH,(x,.815,z),(.73,.37,3.28))
        for side in (-1,1):
            p=z+side*1.244
            tube(TEAL,(x,-3,p),(x,.763,p),.283,18)
            for h in (-.57,.43,.656):
                tube(DARK,(x,h-.06,p),(x,h+.06,p),.333,20)
            if i<5:
                beam(FLAKE,(x,.799,p),(x-4.1,-.359,p),.125,.132)
                beam(FLAKE,(x,-.359,p),(x-4.1,.799,p),.125,.132)
                tube(STEEL,(x,.838,p),(x-4.12,.838,p),.092,14)
        if i==5:
            continue
        for k in range(12):
            if (i,k) in ((0,0),(3,2),(3,3),(3,4)): continue
            u=x-(k+.5)*4.18/12
            box((33,rand.choice(('4e514d','52514b','484947'))),(u,1.327,z),(.337,.094,3.286))
            for j in (-1,1):
                box(TRIM,(u,1.389,z+j*1.31),(.128,.027,.429))
        for j in (-1,1):
            for a in (x,x-2.09):
                p=V((a,1.307,z+j*1.503))
                top=p+V((0,1.112,.03*j))
                if i==3 and a!=x:
                    top=p+V((.155,.566,.76*j))
                tube(FLAKE,p,top,.061,12)
                tube(METAL,p,p+V((0,.201,0)),.091,14)
                tube(YELLOW,top-V((0,.163,0)),top-V((0,.043,0)),.066,12)
            if i!=3:
                p=V((x,2.36,z+j*1.52))
                tube(RAIL,p,p-V((4.18,0,0)),.045,12)
                cable(RUBBER,p-V((0,.35,0)),p-V((4.18,.35,0)),ra(.12,.36),.026,14)
            if i in (0,2,4):
                tube(DARK,(x,2.37,z+j*1.52),(x,2.55,z+j*1.52),.134,13)
                tube(AMBER,(x,2.54,z+j*1.52),(x,2.68,z+j*1.52),.094,15)
                tube(TRIM,(x,2.68,z+j*1.52),(x,2.74,z+j*1.52),.14,13)
    rails((-16.419,1.32,z-1.51),(-16.42,1.32,z+1.51),3,TREAD,.046,1.08)
    box(STRIPE,(-16.348,1.882,z),(.12,.265,2.17))
    # A pair of insulated lines, suspended below the broken walkway.
    for side in (-1,1):
        tube(FLAKE if side==1 else DARK,(-16.32,.891,z+.63*side),(-37.31,.891,z+.63*side),.232,18)
    for x in (-27.4,-36.8):
        casing(TEAL,(x,2.02,z),(1.72,1.29,1.48),.061)
        casing(METAL,(x,2.59,z),(1.831,.125,1.57),.041)
        for k in range(6):
            box(TRIM,(x+.875,1.68+.087*k,z+.2),(.045,.038,.768))


def surge_tank(x,z):
    tube(DARK,(x,5.05,z),(x,5.28,z),1.16,42)
    tube(TEAL,(x,5.24,z),(x,6.78,z),1.064,48)
    tube(ZINC,(x,6.78,z),(x,6.91,z),1.068,48,.81)
    tube(METAL,(x,6.91,z),(x,7.04,z),.495,37)
    tube(TRIM,(x,7.03,z),(x,7.13,z),.53,36)
    for h in (5.28,5.44,6.51,6.72):
        tube(METAL,(x,h,z),(x,h+.047,z),1.092,48)
    for j in range(16):
        a=tau*j/16
        tube(DARK,(x+cos(a)*1.064,5.42,z+sin(a)*1.064),(x+cos(a)*1.064,6.642,z+sin(a)*1.064),.014,5)
    for j in (-1,1):
        p=V((x+.67*j,6.84,z))
        tube(FLAKE,p,p+V((0,.61,0)),.069,14)
        tube(ZINC,p+V((0,.58,0)),p+V((0,.66,0)),.152,14,.11)


def intake(s,z):
    set_group("INTAKE")
    # Topside ducting and an asymmetrical silhouette let players orient
    # themselves by the roof from either end without changing the routes.
    edge=z-3.61*s
    for j in range(18):
        a=-8.08+j*.974
        box(ZINC,(a,5.107,z),(.058,.076,7.25))
        if j%2:
            box(TRIM,(a,4.79,edge-s*.046),(.121,.571,.138))
    for h in (4.62,5.06):
        box(METAL,(.5,h,edge-s*.063),(17.59,.105,.159))
    for x in (-7.573,8.51):
        # The conduit runs along the end face between the wall and apron.
        for j in (-1,1):
            a=x+j*.196
            tube(TEAL,(a,.078,edge),(a,4.61,edge),.057,12)
            for h in (.48,1.98,3.92):
                tube(TRIM,(a,h,edge),(a,h+.086,edge),.074,12)
        for h in (.125,.36,.72,1.274,3.39,4.04):
            box(MOUNT,(x,h,edge+s*.046),(.63,.051,.143))
        box(STRIPE,(x,.953,edge-s*.037),(.263,.936,.045))
        box(TEAL,(x,3.22,edge-s*.057),(.35,.429,.051))
        registration(FILM,(x,3.22,edge-s*.091),-s,.217,1 if s>0 else 2)
        a=x+(.31 if x<0 else -.31)
        beam(TEAL,(a,3.42,edge+.347*s),(a+(1.14 if x<0 else -1.14),4.53,edge+.347*s),.169,.16)
    for lane in (-4.8,.5,5.8):
        for dz in (1.15,3.96):
            p=V((lane,4.244,edge+dz*s))
            box(DARK,p,(1.55,.187,.369))
            for j in (-1,1):
                box((7,'dcd9ac'),p+V((0,-.106,.095*j)),(1.434,.048,.073))
            for j in range(-3,4):
                box(DARK,p+V((j*.228,-.138,0)),(.014,.023,.31))
    for side in (-1,1):
        x=.5+side*6.778
        for k in range(2):
            p=V((x-side*k*.323,4.53,edge+s*.24))
            cable(RUBBER,p,p+V((-side*4.81,0,0)),.68+.22*k,.025,17)
    for j in range(4):
        x=-7.57+j*4.598
        box(TEAL,(x+1.26,5.37,z),(2.341,.52,1.798))
        for k in range(7):
            box(DARK,(x+1.26,5.211+.057*k,z-.915*s),(2.184,.025,.039))
    if s>0:
        surge_tank(-5.88,z-.153)
        surge_tank(-3.455,z-.153)
    else:
        for x in (3.7,5.08,6.46):
            tube(TRIM,(x,5.24,z),(x,6.879,z),.467,28)
            tube(DARK,(x,6.878,z),(x,7.087,z),.546,28)
            tube(FLAKE,(x,7.086,z),(x,7.284,z),.586,28,.516)
        for j in range(2):
            tube(TEAL,(-6.87,5.614,z+.48*j),(6.51,5.614,z+.48*j),.167,18)
    for x1,x2 in ((-7.68,-1.14),(1.65,8.68)):
        rails((x1,5.117,edge+.3*s),(x2,5.117,edge+.3*s),5,RAIL,.031,.97)
    set_group("APRON")
