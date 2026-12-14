"""Station hardware. All customer-facing details use real world dimensions."""
from geometry import *

CASE=(33,"d38c2c")
TRIM=(33,"606a63")
MOUNT=(6,"5d6565")
FILM=(34,"c4c5ae")
INK=(34,"1e2828")
GASKET=(22,"151c1d")
FLOOR=(33,"384440")


def casing(mat,center,dims,r,steps=3):
    """An extruded rounded rectangle with bevels around its top and bottom."""
    x,y,z=center
    w,h,d=V(dims)*.5
    r=min(r,w*.95,d*.95)
    bevel=min(r*.46,.36*h)
    verts=[]
    faces=[]
    n=(steps+1)*4
    for ring,(elevation,rad) in enumerate(((-h,r-bevel),(-h+bevel,r),(h-bevel,r),(h,r-bevel))):
        for corner,(a,b) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(steps+1):
                t=(corner+j/steps)*pi*.5
                verts.append((x+a*(w-r)+cos(t)*rad,y+elevation,z+b*(d-r)+sin(t)*rad))
        if ring:
            for i in range(n):
                a=(ring-1)*n+i;b=(ring-1)*n+(i+1)%n
                faces.append((a,a+n,b+n,b))
    faces.extend((tuple(range(n)),tuple(reversed(range(3*n,4*n)))))
    geom(mat,verts,faces)


def bolt(p,s,r=.012,mat=STEEL):
    p=V(p)
    normal=V((0,0,s))
    tube(DARK,p,p+normal*.004,r*1.42,10)
    tube(mat,p+normal*.004,p+normal*(.004+r*.47),r,6,smooth=False)


def registration(mat,center,s,scale,number):
    # Stencilled physical bay numbers. The gaps between strokes are the bridges
    # that hold a real sheet stencil together.
    segments=('abcdef','bc','abdeg','abcdg','bcfg','acdfg','acdefg','abc','abcdefg','abcdfg')
    cx,y,z=center
    for place,digit in enumerate(f"{number:02d}"):
        x=cx+s*scale*(place-.5)*.78
        for i,(u,v,w,h) in enumerate(((0,.45,.41,.10),(.26,.225,.10,.33),(.26,-.225,.10,.33),
                                      (0,-.45,.41,.10),(-.26,-.225,.10,.33),(-.26,.225,.10,.33),(0,0,.41,.10))):
            if 'abcdefg'[i] in segments[int(digit)]:
                box(mat,(x+s*u*scale,y+v*scale,z),(w*scale,h*scale,.0024))


def tide_beacon(center):
    """Flush bronze deck receiver. Lamps on the two housings guide the approach."""
    set_group('BEAM')
    origin=V(center)
    up=V((0,1,0))
    lens=(46,'d9e7d7')
    brass=(6,'a78354')
    for h,r,mat in ((.006,.637,GASKET),(.011,.614,MOUNT),(.014,.562,brass),
                    (.017,.467,FLOOR),(.021,.351,TRIM),(.024,.236,GASKET),(.026,.182,lens)):
        tube(mat,origin+up*(h-.004),origin+up*h,r,72,smooth=False)
    for j in range(28):
        theta=tau*j/28
        radial=V((cos(theta),0,sin(theta)))
        tangent=V((-sin(theta),0,cos(theta)))
        p=origin+up*.015+radial*.527
        tube(DARK,p,p+up*.003,.019,10)
        tube(STEEL,p,p+up*.0055,.013,6,smooth=False)
        p=origin+up*.018+radial*.404
        beam(DARK,p-tangent*.007-radial*.027,p+tangent*.007+radial*.027,.009,.018)
        p=origin+up*.006+radial*2.08
        beam(MOUNT,p-tangent*.191,p+tangent*.191,.124,.014)
        beam(GASKET,p+up*.006-tangent*.166,p+up*.006+tangent*.166,.081,.009)
        beam(lens,p+up*.009-tangent*.156,p+up*.009+tangent*.156,.049,.008)
        if j%7==0:
            for s in (-1,1):
                beam(CASE,p+radial*.22+up*.005,p+radial*.367+s*tangent*.115+up*.005,.047,.009)
    for s in (-1,1):
        # Directional beacons above the doors at either end of the catwalk.
        x=1.8+2.484*s
        z=-2
        for end in (-1,1):
            p=V((x,6.384,z+end*1.756))
            tube(DARK,p+V((s*.724,0,0)),p,.039,10)
            tube(GASKET,p-up*.245,p-up*.129,.163,24)
            tube(lens,p-up*.129,p+up*.181,.119,32)
            tube(MOUNT,p+up*.181,p+up*.235,.157,24,.138)
            for j in range(7):
                offset=V((cos(j*tau/7)*.137,0,sin(j*tau/7)*.137))
                tube(METAL,p+offset-up*.141,p+offset+up*.19,.008,6)
    set_group('STATION')


def energy_cell():
    set_group("CELL")
    casing(GASKET,(0,.061,0),(.719,.089,.458),.041)
    casing(TRIM,(0,.205,0),(.681,.294,.427),.035)
    casing(METAL,(0,.322,0),(.737,.052,.473),.049)
    casing(GASKET,(0,.346,0),(.72,.019,.47),.035)
    casing(CASE,(0,.389,0),(.732,.084,.466),.042)
    casing((33,"e2a844"),(0,.427,0),(.566,.027,.354),.019)
    casing(METAL,(0,.443,0),(.287,.011,.119),.023)
    for s in (-1,1):
        # Rubber shock rails, four recessed saddle latches and hinge pins.
        casing(GASKET,(s*.286,.201,0),(.069,.35,.486),.021)
        casing(MOUNT,(s*.286,.221,0),(.043,.33,.491),.014)
        for k in (-1,1):
            casing(RUBBER,(s*.313,.027,k*.189),(.083,.05,.071),.011)
            casing(CASE,(s*.237,.433,k*.069),(.044,.028,.219),.014)
            box(RUBBER,(s*.214,.318,k*.241),(.066,.134,.018))
            box(MOUNT,(s*.214,.32,k*.256),(.054,.092,.014))
            box(CASE,(s*.214,.309,k*.266),(.046,.056,.01))
            tube(STEEL,(s*.214-.034,.351,k*.268),(s*.214+.034,.351,k*.268),.008,10)
            bolt((s*.214,.291,k*.27),k,.004)
            bolt((s*.287,.131,k*.246),k,.008)
            bolt((s*.287,.374,k*.246),k,.008)
        # Folding handle, ribbed grip and stainless pivots.
        casing(DARK,(s*.144,.45,0),(.054,.026,.099),.017)
        tube(STEEL,(s*.144,.453,-.04),(s*.144,.453,.04),.012,12)
        beam(MOUNT,(s*.144,.452,0),(s*.123,.522,0),.026,.041)
        for j in range(4):
            box(DARK,(s*.353,.173+.021*j,0),(.036,.012,.274))
        box(METAL,(s*.354,.282,0),(.033,.076,.292))
        box(SIGNAL,(s*.373,.282,0),(.012,.031,.246))
        for j in (-1,0,1):
            box(STEEL,(s*.38,.282,.066*j),(.01,.056,.008))
        box(INK,(0,.281,s*.226),(.355,.062,.024))
        box((23,'ffb345'),(0,.281,s*.24),(.327,.028,.008))
        for j in range(7):
            box(METAL,((j-3)*.041,.281,s*.245),(.003,.035,.005))
        box((3,"242f2a"),(0,.161,s*.219),(.336,.122,.018))
        registration(FILM,(s*.093,.162,s*.2285),s,.062,7)
        box(FILM,(-s*.055,.189,s*.229),(.093,.016,.003))
        for j in range(19):
            box(FILM,(-s*.092+j*s*.004,.151,s*.229),(.0011+.00034*(j%5),.036,.003))
    tube(RUBBER,(-.128,.521,0),(.128,.521,0),.023,14)
    for i in range(16):
        tube((22,"343533"),(-.114+.014*i,.521,0),(-.108+.014*i,.521,0),.024,10,caps=False)


def inspection_plate(x,y,z,s,width,number):
    """Etched vents, service code, data columns and four domed fasteners."""
    def tag(mat,u,h,w,d,depth=0):
        box(mat,(x+u*width*s,y+h*width,z+s*width*depth),(w*width,d*width,.0021))
    tag((33,'766a4d'),0,0,1,.564)
    tag((33,'c0b989'),0,0,.948,.506,.006)
    tag(INK,0,.156,.943,.166,.012)
    registration(FILM,(x-s*.291*width,y+.159*width,z+s*.0182*width),s,.119*width,number)
    for k in range(3):
        tag(FILM,.132,.185-.04*k,.48-.127*k,.016,.019)
        tag(INK,-.289,-.019-k*.083,.209,.027,.013)
        tag(INK,-.083,-.019-k*.083,.145-.023*k,.023,.013)
    for k in range(24):
        tag(INK,.092+k*.013,-.077,.004+.0021*((k*number)%3),.21-.022*(k%3),.013)
    for sign in (-1,1):
        for dy in (-.197,.189):
            bolt((x+sign*.443*width,y+dy*width,z+s*.018*width),s,.019*width)


def anchor():
    set_group("COVER")
    casing(FLOOR,(0,.814,0),(2.30,1.56,.606),.074)
    for x in (-1.11,-.427,.427,1.11):
        casing(METAL,(x,.807,0),(.102,1.59,.716),.032)
        casing(TREAD,(x,.074,0),(.174,.148,.749),.029)
        for y in (.25,1.238,1.54):
            casing(TRIM,(x,y,0),(.126,.091,.726),.022)
    casing(MOUNT,(0,1.599,0),(2.363,.081,.713),.034)
    casing(GASKET,(0,1.64,0),(2.28,.018,.67),.028)
    for s in (-1,1):
        inspection_plate(-.77*s,1.306,s*.332,s,.276,71)
        for x in (-.779,.779):
            for y in (.214,.762,1.308):
                casing((33,"586962"),(x,y,0),(.548,.284,.656),.024)
                for k in (-1,1):
                    bolt((x+k*.197,y,s*.329),s,.018)
            for y in (.49,1.043):
                box(GASKET,(x,y,s*.306),(.475,.23,.045))
                for k in range(6):
                    box(MOUNT,(x,y-.097+k*.037,s*.336),(.463,.019,.028))
            box((18,'b09253'),(x,1.502,s*.346),(.443,.084,.026))
        box(RUBBER,(0,.89,s*.31),(.7,.88,.04))
        box(TRIM,(0,.89,s*.338),(.63,.83,.023))
        registration(FILM,(0,.94,s*.351),s,.228,7)
        for side in (-1,1):
            for y in (.521,1.24):
                bolt((side*.249,y,s*.352),s,.016)
        box(METAL,(0,1.451,s*.341),(.696,.105,.036))
        for k in (-1,0,1):
            box(MINT,(k*.178,1.451,s*.361),(.142,.038,.008))
        for side in (-1,1):
            p=V((side*.276,1.34,s*.326))
            box(METAL,p,(.061,.108,.055))
            bolt(p+V((0,.017,s*.028)),s,.015)
            tube(STEEL,p+V((0,-.023,.039*s)),p+V((0,-.31,.039*s)),.009,8)
        for i in range(3):
            box(INK,(0,.662+.034*i,s*.35),(.257,.013,.003))


def cargo(x,z,y,w,h,d):
    collider(f'crate{x}_{z}',(x-w*.5,y,z-d*.5),(x+w*.5,y+h,z+d*.5))
    tint=(33,"525e53") if x<0 else (33,"435552")
    casing(tint,(x,y+.5*h,z),(w-.07,h-.127,d-.07),.066)
    for oy in (.124,h-.116):
        casing(DARK,(x,y+oy,z),(w,.093,d),.053,2)
    for sx in (-1,1):
        u=x+sx*(.5*w-.106)
        casing(METAL,(u,y+h*.5,z),(.106,h-.052,d+.015),.036,2)
        for side in (-1,1):
            casing(GASKET,(u,y+.052,z+side*(.5*d-.153)),(.165,.104,.24),.027,2)
            for oy in (.215,h-.22):
                bolt((u,y+oy,z+side*(d*.5+.009)),side,.019)
        for j in range(8):
            box(METAL,(x+sx*(w*.5-.027),y+.47*h,z+(j-3.5)*.126),(.038,h*.43,.022))
        box(DARK,(x+sx*(w*.5-.016),y+.62*h,z),(.021,.144,.44))
        box(STEEL,(x+sx*w*.5,y+.61*h,z),(.024,.038,.346))
    casing((33,"62695e"),(x,y+h-.046,z),(w-.015,.092,d-.013),.045,3)
    for k in range(5):
        casing(tint,(x,y+h+.01,z+(k-2)*d*.14),(w-.24,.029,.065),.018,2)
    for s in (-1,1):
        front=z+s*(d*.5-.034)
        for j in range(5):
            x0=x+(j-2)*w*.132
            beam(TRIM,(x0,y+.214,front),(x0,y+h*.625,front),.057,.06)
        for side in (-1,1):
            tx=x+side*w*.298
            box(GASKET,(tx,y+h-.186,front+s*.031),(.131,.234,.046))
            box(MOUNT,(tx,y+h-.188,front+s*.062),(.084,.161,.032))
            tube(STEEL,(tx-.067,y+h-.132,front+s*.09),(tx+.067,y+h-.132,front+s*.09),.016,9)
            bolt((tx,y+h-.217,front+s*.08),s)
        box((18,'b9934b'),(x,y+h*.773,front+s*.008),(w*.376,.066,.012))
        x0=x+s*w*.168
        box(INK,(x0,y+h*.426,front+s*.041),(.285,.22,.024))
        registration(FILM,(x0,y+h*.425,front+s*.054),s,.142,int((abs(z*8+x*5))%89)+8)
        inspection_plate(x-s*.16*w,y+h*.48,front+s*.047,s,.184,int(abs(z)*59+x*7)%84+10)
        if (int(abs(z*13))%3)!=1:
            for off in (-.22,.21):
                u=x+off*w
                box((17,'685640'),(u,y+h*.53,front+s*.043),(.045,h*.946,.018))
                box(METAL,(u,y+h*.54,front+s*.061),(.069,.127,.024))
                box(TRIM,(u,y+h*.54,front+s*.076),(.047,.072,.016))
                if s==1:box((17,'685640'),(u,y+h+.029,z),(.045,.019,d+.025))
