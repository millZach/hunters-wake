"""Station hardware. All customer-facing details use real world dimensions."""
from geometry import *

CASE=(54,"e79c2f")
TRIM=(33,"606a63")
MOUNT=(6,"5d6565")
FILM=(34,"c4c5ae")
INK=(34,"1e2828")
GASKET=(22,"151c1d")
FLOOR=(33,"384440")


def painted_case(mat,center,w,h,d,r,bevel,steps):
    """Rounded casting. Its chart stores distances to a corner and a rolled edge."""
    x,y,z=center
    verts=[];faces=[];chart=[]
    # Subdivide the straight runs only within reach of the exposed corners.
    # No face-wide perspective projection or per-fragment curvature estimate.
    perimeter=[]
    for corner,(a,b) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
        for j in range(steps+1):
            t=(corner+j/steps)*pi*.5
            perimeter.append((a*(w-r),b*(d-r),cos(t),sin(t),0.))
        half=(d if corner%2 else w)-r
        for delta in ((.12,2*half-.12) if half>.128 else (half,)):
            if corner%2:edge=(a*(w-r),b*(half-delta),a,0.)
            else:edge=(a*(half-delta),b*(d-r),0.,b)
            perimeter.append((*edge,min(delta,2*half-delta)))

    # The top and bottom bevels are tangent to both faces. End the bevel
    # on a flat inset loop so the wide lid doesn't shade like a cushion.
    n=len(perimeter)
    inset=min(.12,.61*(min(w,d)-bevel))
    def ring(elevation,radius,lip,flat=0.):
        start=len(verts)
        u=1.-flat/(w-bevel)
        v=1.-flat/(d-bevel)
        for cx,cz,nx,nz,corner in perimeter:
            verts.append((x+u*(cx+radius*nx),y+elevation,z+v*(cz+radius*nz)))
            chart.append((min(1.,(corner+flat+.13*radius)/.12),lip))
        if start:
            for j in range(n):
                a=start+j;b=start+(j+1)%n
                faces.append((a-n,a,b,b-n))
    turns=3 if bevel>.009 else 2
    def arc(side,j):
        t=pi*.5*j/turns
        ring(side*(h-bevel*(1.-cos(t))),r-bevel*(1.-sin(t)),.5+.5*side)
    ring(-h,r-bevel,min(.5,inset/.24),inset)
    for j in range(turns+1):arc(-1,j)
    span=h-bevel
    if span>.127:
        for dy in (-span+.12,span-.12):ring(dy,r,.5)
    else:ring(0.,r,.5)
    for j in reversed(range(turns+1)):arc(1,j)
    ring(h,r-bevel,max(.5,1.-inset/.24),inset)
    faces.extend((tuple(range(n)),tuple(reversed(range(len(verts)-n,len(verts))))))
    geom(mat,verts,faces,True,chart)


def casing(mat,center,dims,r,steps=3):
    """An extruded rounded rectangle with bevels around its top and bottom."""
    x,y,z=center
    w,h,d=V(dims)*.5
    r=min(r,w*.95,d*.95)
    bevel=min(r*.46,.36*h)
    if mat[0]==54:
        return painted_case(mat,center,w,h,d,r,bevel,steps)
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


def registration(mat,center,s,scale,number,across=False):
    # Stencilled physical bay numbers. The gaps between strokes are the bridges
    # that hold a real sheet stencil together.
    segments=('abcdef','bc','abdeg','abcdg','bcfg','acdfg','acdefg','abc','abcdefg','abcdfg')
    cx,y,z=center
    for place,digit in enumerate(f"{number:02d}"):
        x=cx+s*scale*(place-.5)*.78
        for i,(u,v,w,h) in enumerate(((0,.45,.41,.10),(.26,.225,.10,.33),(.26,-.225,.10,.33),
                                      (0,-.45,.41,.10),(-.26,-.225,.10,.33),(-.26,.225,.10,.33),(0,0,.41,.10))):
            if 'abcdefg'[i] in segments[int(digit)]:
                if across:
                    box(mat,(cx,y+v*scale,z-(x-cx)-s*u*scale),(.0024,h*scale,w*scale))
                else:
                    box(mat,(x+s*u*scale,y+v*scale,z),(w*scale,h*scale,.0024))


def tide_beacon(center):
    """Flush bronze deck receiver. Lamps on the two housings guide the approach."""
    set_group('BEAM')
    origin=V(center)
    up=V((0,1,0))
    lens=(46,'d9e7d7')
    brass=(49,'aa8854')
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
            root=p+V((s*(.82 if s<0 else .69),0,0))
            casing((54,'697573'),root-V((s*.041,.119,0)),(.193,.451,.136),.038,3)
            tube(DARK,root,p,.039,10)
            tube(MOUNT,root,root-V((s*.089,0,0)),.108,16)
            beam(TRIM,root-up*.29,p+V((s*.36,-.032,0)),.041,.036)
            tube(GASKET,p-up*.245,p-up*.129,.163,24)
            tube(lens,p-up*.129,p+up*.181,.119,32)
            tube(MOUNT,p+up*.181,p+up*.235,.157,24,.138)
            for j in range(7):
                offset=V((cos(j*tau/7)*.137,0,sin(j*tau/7)*.137))
                tube(METAL,p+offset-up*.141,p+offset+up*.19,.008,6)
    set_group('STATION')


def energy_cell():
    set_group("CELL")
    # Guide rams travel with the case. Their lower sections pass through
    # the two dark collars in the fixed deck plate at high water.
    steel=(49,"89887d")
    for s in (-1,1):
        x=s*.239
        tube(steel,(x,-.729,0),(x,.035,0),.039,12)
        tube(TRIM,(x,-.191,0),(x,.024,0),.057,12)
        tube(GASKET,(x,-.174,0),(x,-.148,0),.061,12)
        for k in range(3):
            tube(steel,(x,-.122+.022*k,0),(x,-.115+.022*k,0),.061,12)
        beam(MOUNT,(x,-.116,0),(x-s*.102,.022,0),.034,.04)
        tube(FLOOR,(x,-.022,0),(x,.023,0),.094,14)
    casing(TRIM,(0,.012,0),(.634,.025,.241),.036)
    casing(GASKET,(0,.061,0),(.719,.089,.458),.041)
    casing((54,"58605a"),(0,.205,0),(.681,.294,.427),.035)
    casing(METAL,(0,.322,0),(.737,.052,.473),.049)
    casing(GASKET,(0,.346,0),(.72,.019,.47),.035)
    casing(CASE,(0,.389,0),(.732,.084,.466),.042)
    casing((54,"edb34c"),(0,.427,0),(.566,.027,.354),.019)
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


def cap_anchor(paint,worn):
    """Pump grilles and service hatch fitted inside the upper lip."""
    casing(MOUNT,(0,1.58,0),(2.363,.067,.713),.034)
    casing(GASKET,(0,1.616,0),(2.289,.014,.671),.022)
    casing(paint,(0,1.629,0),(.711,.024,.591),.019)
    casing(GASKET,(0,1.64,0),(.289,.006,.157),.013)
    for z in (-.056,.056):
        tube(worn,(-.116,1.643,z),(.116,1.643,z),.006,8)
    for j in (-1,1):
        box(MOUNT,(j*.126,1.644,0),(.024,.009,.141))
        for k in (-1,1):
            p=V((j*.292,1.638,k*.252))
            tube(DARK,p,p+V((0,.006,0)),.023,12)
            tube(worn,p+V((0,.006,0)),p+V((0,.011,0)),.015,6,smooth=False)
            box((48,'c28335'),(j*.212,1.642,k*.156),(.198,.003,.036))
    for s in (-1,1):
        x=s*.777
        casing(paint,(x,1.623,0),(.592,.026,.593),.022)
        casing(GASKET,(x,1.636,0),(.504,.008,.493),.023)
        for i in range(13):
            z=(i-6)*.036
            box(MOUNT,(x,1.641,z),(.446,.009,.016))
            box(worn,(x,1.645,z+.005),(.448,.005,.005))
        for j in (-1,1):
            box(METAL,(x+j*.126,1.644,0),(.022,.011,.478))
        for u in (s*.421,s*1.106):
            casing((49,'666456'),(u,1.621,0),(.084,.028,.694),.018)
            for z in (-.286,.286):
                tube(INK,(u,1.634,z),(u,1.64,z),.027,10)
                tube(worn,(u,1.639,z),(u,1.649,z),.019,6,smooth=False)
        # Keep the end plates and their recessed grips inside the same
        # width as the cast feet. The plate on each side faces outward.
        for y in (.514,.961,1.389):
            height=.38 if y<1.3 else .197
            casing(paint,(s*1.17,y,0),(.029,height,.574),.011)
            for j in (-1,1):
                for k in (-1,1):
                    p=V((s*1.184,y+j*(height*.5-.038),k*.236))
                    tube(worn,p,p+V((s*.009,0,0)),.013,6,smooth=False)
        box(GASKET,(s*1.185,.961,0),(.011,.169,.375))
        tube(MOUNT,(s*1.185,.979,-.174),(s*1.185,.979,.174),.014,12)
        for z in (-.163,.163):
            box(worn,(s*1.188,.947,z),(.02,.101,.03))
        for j in range(7):
            box(INK,(s*1.185,.398+j*.035,0),(.003,.016,.389))
        for j in range(5):
            z=(j-2)*.069
            box((48,'b07633'),(s*1.185,1.39,z),(.002,.047,.053))


def anchor():
    set_group("COVER")
    paint=(54,'596d68')
    worn=(49,'727268')
    casing((54,'424a45'),(0,.814,0),(2.30,1.56,.606),.074)
    for x in (-1.11,-.427,.427,1.11):
        casing(METAL,(x,.807,0),(.102,1.59,.716),.032)
        casing((48,'8c4827'),(x,.074,0),(.174,.148,.749),.029)
        for y in (.25,1.238,1.54):
            casing(TRIM,(x,y,0),(.126,.091,.726),.022)
    cap_anchor(paint,worn)
    # One continuous set of panel covers spans the front and back.
    for x in (-.779,.779):
        for y in (.214,.762,1.308):
            casing(paint,(x,y,0),(.548,.284,.656),.024)
    for s in (-1,1):
        inspection_plate(-.77*s,1.306,s*.332,s,.276,71)
        for x in (-.779,.779):
            for y in (.214,.762,1.308):
                for k in (-1,1):
                    bolt((x+k*.197,y,s*.329),s,.018)
            for y in (.49,1.043):
                box(GASKET,(x,y,s*.306),(.475,.23,.045))
                for k in range(6):
                    v=y-.097+k*.037
                    box(paint,(x,v,s*.336),(.463,.019,.028))
                    box(worn,(x,v-.009,s*.352),(.461,.007,.008))
            for edge in (-1,1):
                u=x+.263*edge
                for v in (.413,1.166):
                    tube(worn,(u,v,s*.34),(u,v+.096,s*.34),.012,7)
            box((18,'b09253'),(x,1.502,s*.346),(.443,.084,.026))
        # Recess the centre escutcheon so the rotary lock and sliding
        # retaining vanes remain inside the collision envelope.
        box(RUBBER,(0,.89,s*.309),(.7,.88,.025))
        box(paint,(0,.89,s*.325),(.63,.83,.012))
        for side in (-1,1):
            for y in (.521,1.24):
                bolt((side*.249,y,s*.331),s,.016)
        for u in (-.425,.425,-1.109,1.109):
            for v in (.25,1.238,1.54):
                bolt((u,v,s*.364),s,.013,worn)
        for j in (-1,1):
            for v in (.318,1.434):
                u=j*.33
                casing(worn,(u,v,s*.337),(.06,.109,.051),.015,2)
                bolt((u,v,s*.362),s,.014)
        box(METAL,(0,1.451,s*.341),(.696,.105,.036))
        for k in (-1,0,1):
            box((58,'88c7b2'),(k*.178,1.451,s*.361),(.142,.038,.008))
        for side in (-1,1):
            p=V((side*.276,1.34,s*.326))
            box(METAL,p,(.061,.108,.055))
            bolt(p+V((0,.017,s*.028)),s,.015)
            tube(STEEL,p+V((0,-.023,.039*s)),p+V((0,-.31,.039*s)),.009,8)
        for i in range(3):
            box(INK,(0,.542+.031*i,s*.332),(.257,.013,.003))


def cargo(x,z,y,w,h,d):
    """Stackable wet-store with a stiff lid, captured latches and skids."""
    collider(f'crate{x}_{z}',(x-w*.5,y,z-d*.5),(x+w*.5,y+h,z+d*.5))
    number=int((abs(z*8+x*5))%89)+8
    banded=(int(abs(z*13))%3)!=1
    # The dark runners are continuous underneath, where a pallet jack bears
    # against the case. Corner feet remain inside the existing collision box.
    tint=(54,('637065','446469','556666','6a6b56')[number%4])
    rim=(54,'454d46')
    wear=(49,'6d6f65')
    cast=(54,'323836')
    amber=(48,'c08f42')
    casing(tint,(x,y+.5*h,z),(w-.084,h-.149,d-.11),.072,4)
    for oy in (.124,h-.125):
        casing(cast,(x,y+oy,z),(w-.012,.093,d-.023),.061,3)
    for sx in (-1,1):
        u=x+sx*(.5*w-.118)
        casing(cast,(u,y+.053,z),(.174,.106,d-.037),.046,3)
        for side in (-1,1):
            front=z+side*(d*.5-.071)
            casing(rim,(u,y+h*.5,front),(.147,h-.081,.132),.036,2)
            casing(GASKET,(u,y+.056,z+side*(.5*d-.143)),(.194,.112,.231),.024,2)
            casing(cast,(u,y+h-.067,front),(.171,.129,.136),.033,3)
            for oy in (.184,.246,h-.256,h-.073):
                bolt((u,y+oy,front+side*.067),side,.013,wear)
            # Cast shoulders take the impact when sliding cases into a rack.
            for oy in (.18,h-.184):
                casing(rim,(x+sx*(w*.5-.056),y+oy,front-side*.092),(.11,.179,.27),.023,2)
                box(amber,(u,y+oy,front+side*.068),(.111,.021,.004))
        # A recessed end handle and two banks of pressed stiffeners.
        q=x+sx*(w*.5-.042)
        for j in (-1,1):
            for k in range(3):
                t=z+j*(.337+k*.084)
                casing(cast,(q+sx*.009,y+.466*h,t),(.031,h*.46,.059),.009,2)
                box(tint,(q+sx*.026,y+.466*h,t),(.009,h*.448,.044))
        box(GASKET,(q+sx*.007,y+.564*h,z),(.026,.215,.519))
        box(rim,(q+sx*.019,y+.562*h,z),(.011,.169,.46))
        for j in (-1,1):
            box(wear,(q+sx*.03,y+.592*h,z+j*.18),(.044,.103,.048))
        tube(wear,(q+sx*.048,y+.604*h,z-.198),(q+sx*.048,y+.604*h,z+.198),.018,10)
        tube(GASKET,(q+sx*.048,y+.604*h,z-.143),(q+sx*.048,y+.604*h,z+.143),.024,10)
        for j in range(4):
            box(cast,(q+sx*.011,y+.303*h+j*.029,z),(.018,.016,.32))
        # The base is offset above the fork openings, with the two ends
        # reinforced by a single strip of repaired paint.
        box(amber,(q+sx*.036,y+h-.117,z),(.005,.044,d*.616))
    casing(GASKET,(x,y+h-.091,z),(w-.042,.033,d-.069),.039,3)
    casing(rim,(x,y+h-.054,z),(w-.015,.064,d-.023),.045,3)
    for k in range(5):
        casing(tint,(x,y+h-.019,z+(k-2)*d*.142),(w-.354,.037,.114),.023,3)
    for s in (-1,1):
        front=z+s*(d*.5-.055)
        def pt(u,v,a):
            return V((x+u,y+v,front+s*a))
        for j in range(5):
            u=(j-2)*w*.132
            casing(rim,pt(u,h*.448,.003),(.069,h*.519,.051),.023,2)
            box(tint,pt(u,h*.448,.031),(.042,h*.493,.009))
        for side in (-1,1):
            u=side*w*.303
            v=h-.179
            box(GASKET,pt(u,v,.019),(.127,.252,.044))
            casing(wear,pt(u,v,.043),(.104,.21,.024),.01,2)
            for k in (-1,1):
                bolt(pt(u+.034*k,v-.083,.055),s,.01,cast)
                tube(wear,pt(u+k*.054,v+.026,.068),pt(u+k*.054,v+.108,.059),.009,7)
            tube(wear,pt(u-.063,v+.022,.068),pt(u+.063,v+.022,.068),.017,9)
            casing(rim,pt(u,v-.009,.074),(.069,.101,.027),.011,2)
            box(amber,pt(u,v-.047,.09),(.057,.016,.005))
            tube(cast,pt(u-.056,v+.103,.067),pt(u+.056,v+.103,.067),.015,8)
        # Stencils sit on a welded pad clear of each vertical stiffening rib.
        box((18,'c2a15f'),pt(0,h-.238,.008),(w*.365,.075,.018))
        box(rim,pt(0,h-.33,.024),(w*.306,.056,.054))
        for i in range(8):
            u=(i-3.5)*.038
            box((34,'bdb99b'),pt(u,h-.33,.052),(.017 if (i+number)%3 else .032,.031,.003))
        x0=x+s*w*.114
        box(INK,(x0,y+h*.438,front+s*.041),(.244,.211,.024))
        registration(FILM,(x0,y+h*.438,front+s*.054),s,.132,number)
        box(rim,pt(-s*.11*w,h*.433,.038),(.26,.165,.023))
        inspection_plate(x-s*.11*w,y+h*.433,front+s*.051,s,.244,int(abs(z)*59+x*7)%84+10)
        if banded:
            for off in (-.209,.212):
                u=off*w
                a,b=.071,h-.054
                # One strap continues over both edges with hardware bearing
                # on the webbing. No detached ends above the fork slots.
                box((17,'897353'),pt(u,(a+b)*.5,.053),(.055,b-a,.013))
                box((17,'897353'),pt(u,h-.018,.028),(.055,.07,.067))
                box((17,'665742'),pt(u,.072,.017),(.055,.028,.077))
                box(cast,pt(u,h*.562,.068),(.078,.151,.023))
                box(wear,pt(u,h*.562,.086),(.049,.109,.014))
                for j in (-1,1):
                    tube(wear,pt(u-.042,h*.562+j*.049,.096),pt(u+.042,h*.562+j*.049,.096),.009,7)
                if s==1:box((17,'897353'),(x+u,y+h+.007,z),(.055,.014,d-.031))
