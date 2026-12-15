"""Gloam, the melanistic stalker of the inner headland.

Rest coordinates in metres. The eye line is down -Z. The shoulder, wrist
and hock stations also locate the joint centres in the game rig.
"""
from math import cos, exp, pi, sin, tau
from random import Random

from mathutils import Vector as V

import geometry as g
import pelt
import gloam_face

FUR = tuple((17, c) for c in (
    '121115', '18171a', '1f1e21', '282729', '323135', '403e3e', '565053'))
HIDE = (22, '211d1e')
HORN = (22, '685a50')
IRON = (6, '584e48')
RIM = (6, '9a8e81')
DARK = (6, '2f2927')
BOOT = (22, '302827')


def _bell(x):
    return exp(-x*x)


def _shade(rng, base):
    return min(len(FUR)-1, max(0, round(rng.gauss(base, 1.08))))


# Each section describes the transversus, sternum and spinal ridge in profile.
# Tuck the flank behind the rib cage. The raised withers belong to the legs.
_TRUNK = (
    # z      y      half width   depth
    (-1.060, .702, .095, .118),
    (-.976, .745, .159, .174), (-.899, .761, .179, .192),
    (-.805, .787, .191, .218), (-.704, .782, .210, .265),
    (-.568, .756, .239, .313), (-.443, .732, .258, .323),
    (-.327, .716, .256, .317), (-.203, .705, .246, .302),
    (-.077, .701, .224, .269), (.044, .709, .205, .230),
    (.170, .737, .184, .185), (.294, .758, .167, .156),
    (.436, .767, .181, .170), (.571, .776, .198, .192),
    (.672, .771, .185, .188), (.760, .740, .155, .170),
    (.850, .716, .109, .136), (.909, .712, .053, .086),
    (.939, .716, .010, .032),
)


def _torso(rng):
    def section(z, dims, angle):
        y, width, depth = dims
        c, s = cos(angle), sin(angle)
        back = _bell(c/.30)*max(0., s)
        rib = _bell((z+.172+.105*s)/.213)*(1.-.8*s*s)
        girdle = _bell((z-.147+.16*s)/.053)*_bell((s+.26)/.62)
        neck = _bell((z+.811+.137*s)/.15)
        flank = _bell((z-.312-.12*s)/.17)*_bell((s+.42)/.32)
        width += rib*(.007+.006*sin((z+.095*s)*70.)) + .013*girdle
        width += .023*neck*_bell((s-.34)/.23)-.014*flank
        width += .005*cos(7*angle+1.5*sin(z*14))*neck
        return V((width*c, y+s*depth+.012*back-.009*flank, z))

    def comb(p, n):
        side = abs(n.x)
        collar = _bell((p.z+.76)/.242)
        stream = V((p.x*.74, -.29-.51*side-.26*collar+.16*sin(p.z*14), .90))
        length = .047+.027*collar+.025*max(0., -n.y)
        return stream, length, _shade(rng, 2.1+n.y*.69)

    rows = pelt.skin(FUR[2], _TRUNK, section, 48)
    pelt.groom(rows, rng, 3651, comb, coat=FUR)


def _spine():
    # A broken row of paired saddles over an insulated dorsal line. The
    # exposed parts follow the spine rather than spanning the rib cage.
    def ridge(z):
        y, _, depth = pelt.profile(_TRUNK, z)
        return y+depth+.012
    zs = [-.452+i*.029 for i in range(33)]
    for x in (-.011, .011):
        g.strand(BOOT, [(x, ridge(z)+.006, z) for z in zs], .012, 9)
    for j in range(9):
        z = -.369+j*.096
        y = ridge(z)
        angle = (ridge(z+.026)-ridge(z-.026))/.052
        k = 1.-.041*j
        def point(x, h, t):
            return V((x*k, y+h*k+t*k*angle, z+t*k))
        for sign in (-1, 1):
            def half(x, h, t):
                return point(x*sign, h, t)
            g.strand(DARK, [half(x, h, 0) for x,h in (
                (.004,.023), (.028,.014), (.049,-.002), (.067,-.041))],
                [.021,.019,.017,.012], 8)
            g.strand(IRON, [half(x, h, 0) for x,h in (
                (.048,-.019), (.032,.020), (.025,.044), (.017,.046), (0.,.045))],
                [.012,.014,.018,.018,.016], 6)
            g.strand(RIM, [half(x, h, -.012) for x,h in (
                (.044,-.008), (.031,.026), (.025,.05), (.004,.053))],
                [.002,.0026,.0023,.001], 5)
            g.tube(DARK, half(.028,.031,0), half(.043,.031,0), .009*k, 10)
            g.tube(RIM, half(.043,.031,0), half(.045,.031,0), .005*k, 6)


# Heights increase from the pastern through the elbow to the shoulder.
# An asymmetric section puts the extensor crest outside the wrist. The
# haunch folds in the opposite direction at the stifle.
_FRONT = (
    # y      x     z    lateral  sagittal
    (.048, .233, -.740, .065, .081), (.108, .232, -.686, .076, .082),
    (.162, .228, -.649, .069, .072), (.227, .230, -.602, .067, .075),
    (.299, .237, -.539, .073, .092), (.375, .245, -.469, .084, .114),
    (.454, .252, -.399, .096, .132), (.510, .249, -.369, .102, .135),
    (.589, .246, -.408, .111, .152), (.664, .233, -.463, .132, .178),
    (.768, .209, -.530, .149, .215), (.858, .185, -.534, .144, .228),
    (.949, .148, -.511, .134, .213), (1.026, .107, -.464, .104, .159),
    (1.071, .083, -.436, .043, .084), (1.076, .073, -.425, .014, .024),
)
_HIND = (
    (.052, .192, .768, .058, .072), (.100, .191, .809, .064, .069),
    (.164, .187, .847, .057, .064), (.228, .185, .883, .060, .065),
    (.285, .184, .887, .068, .074), (.336, .187, .825, .072, .102),
    (.386, .195, .726, .080, .139), (.433, .208, .612, .089, .181),
    (.481, .211, .509, .102, .176), (.555, .212, .496, .118, .187),
    (.650, .194, .56, .134, .205), (.734, .174, .617, .133, .225),
    (.815, .145, .634, .127, .224), (.899, .095, .613, .100, .173),
    (.944, .079, .578, .061, .101), (.958, .071, .574, .033, .057),
)


def _leg(rng, sign, front):
    keys = _FRONT if front else _HIND
    cyber = front and sign < 0

    def section(y, dims, a):
        x, z, w, d = dims
        c, s = cos(a), sin(a)
        if front:
            fold = _bell((s-.06-1.14*(y-.83))/.19)*_bell((y-.82)/.184)
            bulge = _bell((y-.719-.105*s)/.128)*_bell((s+.46)/.38)
            groove = _bell((s+.09+1.8*(y-.402))/.132)*_bell((y-.423)/.157)
            w += .026*bulge-.023*fold-.009*groove
            # The scapular fan flattens into the ribs behind the crest.
            blade = _bell((y-.866+.16*s)/.167)*_bell((s-.642)/.438)
            x -= .041*blade
            z += .042*blade
        else:
            w += .016*_bell((s-.35-1.22*(y-.675))/.31)
            w -= .021*_bell((s+.193-.69*(y-.634))/.13)*_bell((y-.731)/.182)
            haunch = _bell((y-.795-.071*s)/.138)*_bell((s+.61)/.41)
            x -= .028*haunch
            z -= .021*haunch
        if cyber:
            w *= 1.-.29*_bell((y-.283)/.153)
            d *= 1.-.24*_bell((y-.305)/.162)
        return V((sign*(x+w*c), y, z+d*s))

    def comb(p, n):
        if p.y < (.435 if cyber else .109):
            return None
        angle = -.61 if p.y < .42 and front else .83 if p.y < .48 else .19
        direction = V((sign*.19, -.86, angle+.13*sin(p.y*12)))
        return direction, .044+.02*p.y, _shade(rng, 2.16+n.y*.67)

    rows = pelt.skin(FUR[2], keys, section, 27, reverse=sign > 0)
    pelt.groom(rows, rng, 616 if not cyber else 431, comb, sign > 0, coat=FUR)
    # Extra guard hairs sweep back over the shoulder, breaking the seam
    # between the moving limb and the shorter pelt over the ribs.
    fringe = Random((49 if front else 84)+sign)
    for _ in range(253):
        y = fringe.uniform(.564,.987) if front else fringe.uniform(.612,.884)
        angle = fringe.uniform(.335,1.422) if front else fringe.uniform(-1.32,-.31)
        p = section(y,pelt.profile(keys,y),angle)
        v = V((sign*.006,-fringe.uniform(.017,.059),fringe.uniform(.039,.089)))
        n = V((sign*cos(angle),.22,sin(angle))).normalized()
        pelt.lock(FUR[_shade(fringe,2.53)],p-n*.006,p+v*.55+n*.004,p+v-n*.007,n,
                  fringe.uniform(.0011,.0031),.0031,fringe.uniform(-.71,.81))
    if cyber:
        _splint(section)
    _paw(rng, sign, front, cyber)


def _splint(section):
    # A torn gap in the left foreleg shows tendons and crimped ferrules.
    def at(y, a, rise=.003):
        p = section(y, pelt.profile(_FRONT, y), a)
        return p+V((-cos(a)*rise, 0, sin(a)*rise))
    for j in range(9):
        theta = -2.34+j*.385
        path = [at(.139+.023*i, theta+.11*sin(i*.69)+.072*cos(i*1.43+j),
                   -.017 if i==16 else .004) for i in range(17)]
        g.strand((DARK, IRON, BOOT, DARK)[j%4], path, .008 if j%3 else .010, 8)
        if j%3:
            g.strand(RIM, [p+V((-.005, .002, -.005)) for p in path], .0013, 4)
    for y, width in ((.138, .023), (.193, .011), (.396, .014)):
        for h, lift, radius, mat in ((0., .008, width, IRON),
                                     (width*.72, .022, .0035, RIM),
                                     (-width*.64, .023, .004, DARK)):
            g.strand(mat, [at(y+h,tau*j/30, lift) for j in range(31)], radius, 6)
        for a in (-1.82,-1.12,-.35,.38,.89):
            g.tube(DARK, at(y,a,.016), at(y,a,.031), .009, 8)
            g.tube(RIM, at(y,a,.031), at(y,a,.034), .005, 6)


def _paw(rng, sign, front, cyber):
    x = sign*(.232 if front else .191)
    z = -.747 if front else .747
    def at(a, h, t):
        return V((x+sign*a, h, z+t))
    g.ellipsoid(FUR[1], at(0,.067,.01), (.109,.069,.119), 19, 10)
    fringe = Random((761 if front else 386)+sign)
    for toe, offset in enumerate((-.088, -.031, .029, .086)):
        dz = .018 if toe in (0, 3) else -.009
        g.ellipsoid(FUR[2], at(offset,.054,dz-.081), (.039,.053,.075), 13, 8)
        for k in range(14):
            t = rng.uniform(-1.,1.)
            p = at(offset+.026*t,.097-t*t*.011,dz-.099+rng.uniform(-.02,.022))
            pelt.lock(FUR[_shade(rng,2)], p, p+V((.001,-.004,-.013)),
                      p+V((.002,-.017,-.026)), V((0,1,-.4)), .0016,.0023,.24)
        if cyber:
            g.strand(IRON, [at(a,h,t+dz) for a,h,t in (
                (offset*.56,.153,.046), (offset*.83,.120,-.018),
                (offset,.114,-.074), (offset,.081,-.123))],
                [.013,.015,.012,.009], 7)
            g.ellipsoid(DARK, at(offset,.113,dz-.067), (.018,.012,.018), 10, 6)
        if not cyber:
            # Tendons fan over the wrist, each terminating in its own toe.
            path = [at(offset*f,h,dz+t) for f,h,t in
                    ((.23,.162,.069),(.68,.125,.006),(.91,.116,-.046),
                     (1.,.101,-.094),(1.034,.082,-.12))]
            g.strand(FUR[3],path,[.008,.018,.021,.015,.006],8)
            for _ in range(37):
                u=fringe.random()*3.86
                k=int(u)
                v=path[k].lerp(path[k+1],u-k)
                v.x+=fringe.uniform(-.021,.021)
                end=v+V((sign*offset*.084,-.019,-fringe.uniform(.019,.034)))
                pelt.lock(FUR[_shade(fringe,2.38)],v,v.lerp(end,.56)+V((0,.012,0)),
                          end,V((0,1,-.43)),.0021,.0026,fringe.uniform(-.63,.72))
        # Hook points emerge individually between the guard hairs.
        g.strand(HORN, [at(offset*(1.+j*.034), y, dz+t) for j,(y,t) in enumerate((
            (.073,-.12), (.066,-.144), (.055,-.158), (.036,-.166),
            (.021,-.171), (.005,-.174)))], [.014,.012,.009,.006,.003,.0005], 8)


def _tail(rng):
    # Starting in the pelvis, the weight hangs below the hock before
    # curving back upwards. Carry the basis around the bend continuously.
    keys = tuple((i, *p) for i,p in enumerate((
        (.000,.757,.758,.094), (.006,.740,.894,.108), (.032,.682,1.045,.089),
        (.102,.574,1.203,.065), (.192,.449,1.381,.059), (.271,.352,1.580,.055),
        (.306,.333,1.771,.052), (.283,.381,1.956,.050), (.200,.469,2.088,.047),
        (.092,.595,2.110,.044), (-.027,.685,2.031,.040), (-.142,.724,1.908,.032),
        (-.206,.713,1.802,.019), (-.242,.692,1.741,.004))))
    path = [pelt.profile(keys, i/4) for i in range(4*(len(keys)-1)+1)]
    points = [V(p[:3]) for p in path]
    rows = []
    u = V((1,0,0))
    for i,p in enumerate(points):
        tangent = (points[min(len(points)-1,i+1)]-points[max(0,i-1)]).normalized()
        u = (u-u.dot(tangent)*tangent).normalized()
        v = tangent.cross(u)
        rows.append([p+path[i][3]*(u*cos(a*tau/16)+v*sin(a*tau/16)) for a in range(16)])
    pelt.rings(FUR[2], rows)

    def comb(p, n):
        if p.z < 1.68:
            flow = V((.36,-.68,1))
        elif p.y > .55:
            flow = V((-.92,.48,-.96))
        else:
            flow = V((-.27,.61,2.04-p.z))
        return flow, .043, _shade(rng,2.3)
    pelt.groom(rows, rng, 566, comb, coat=FUR)


def build():
    rng = Random(427225)
    previous = g.prefix
    try:
        g.set_group('GLOAM_body')
        _torso(rng)
        _spine()
        g.set_group('GLOAM_tail')
        _tail(rng)
        for sign, suffix in ((-1, 'L'), (1, 'R')):
            for front, pair in ((True, 'F'), (False, 'B')):
                g.set_group('GLOAM_'+pair+suffix)
                _leg(rng, sign, front)
        gloam_face.build(rng, FUR)
    finally:
        g.set_group(previous)
