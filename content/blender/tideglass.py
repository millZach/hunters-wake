"""Orison and Undertide, shell ornaments in the original glove frames.

Profiles are drawn in millimetres. Positive length follows the hand along
local -Z. Only the shared cuffs and the geometry batches use metres.
"""
from math import cos, exp, pi, sin, tau

import geometry as g
from heirlooms import cuff, samples, carried_shell
from mathutils import Vector as V


_IVORY = (6, 'e2d7b9')
_SILVER = (2, 'd0deda')
_BRONZE = (2, 'ae7845')
_PATINA = (2, '557571')
_INK = (29, '232d34')
_SLATE = (29, '3c4852')
_WEAVE = (22, '383635')
_PEARL = (6, 'd9dbcf')
_ICE = (28, '93fff2')
_TIDE = (28, '36d8dc')
_RESIN = (31, 'da6728')
_EMBER = (28, 'ffad52')
_DAWN = (28, 'ffdc95')
_X = V((1, 0, 0))


def _surface(mat, rows, wrap=False, loop=False, caps=False, reverse=False, smooth=True):
    """Join adjacent sections, sharing the vertices on closed seams."""
    n = len(rows[0])
    pts = [p*.001 for row in rows for p in row]
    faces = []
    for offset in range(0, len(pts) if loop else len(pts)-n, n):
        for i in range(n if wrap else n-1):
            a, b = offset+i, offset+(i+1) % n
            faces.append((a, b, (b+n) % len(pts), (a+n) % len(pts)))
    if caps:
        faces.extend((tuple(reversed(range(n))), tuple(range(len(pts)-n, len(pts)))))
    g.geom(mat, pts, [f[::-1] for f in faces] if reverse else faces, smooth)


def _jewel(mat, p, radii, sides=10, steps=6):
    g.ellipsoid(mat, p*.001, V(radii)*.001, sides, steps)


def _thread(mat, points, radius, sides=6, taper=.80):
    """The ends of an inlay narrow into the shell."""
    n = len(points)-1
    widths = [.001*radius*(1-taper+taper*sin(pi*i/n)**.47) for i in range(n+1)]
    g.strand(mat, [p*.001 for p in points], widths, sides)


def _loop(mat, path, radius, normal, sides=6):
    rows = []
    for i, p in enumerate(path):
        axis = (path[(i+1) % len(path)]-path[i-1]).normalized()
        across = axis.cross(normal).normalized()
        up = across.cross(axis)
        rows.append([p+radius*(cos(tau*j/sides)*up+sin(tau*j/sides)*across)
                     for j in range(sides)])
    _surface(mat, rows, True, True)


def _loft(mat, keys, side=0, sides=16, steps=4):
    """Length, elevation, half breadth, half height and optional centre offset."""
    sections = list(samples(keys, steps))
    rows = []
    for section in sections:
        length, y, w, h = section[:4]
        x = side*section[4] if side else 0.
        rows.append([V((x+w*cos(tau*i/sides), y-h*sin(tau*i/sides), -length))
                     for i in range(sides)])
    _surface(mat, rows, True, caps=True)
    return rows


def _site(rows, t, angle):
    """Sample a loft by fractional station and azimuth, measured up from +X."""
    k = t*(len(rows)-1)
    j = min(int(k), len(rows)-2)
    n = len(rows[0])
    a = (-angle*n/tau) % n
    i, h = int(a), (int(a)+1) % n
    p = rows[j][i].lerp(rows[j][h], a-i)
    q = rows[j+1][i].lerp(rows[j+1][h], a-i)
    return p.lerp(q, k-j)


def _edge(mat, rows, side, start, end, angle, r, steps=19, sides=6):
    path = []
    for j in range(steps+1):
        u = j/steps
        a = angle(u)
        path.append(_site(rows, start+(end-start)*u, a if side > 0 else pi-a))
    _thread(mat, path, r, sides)


def _wrapping(root, alien):
    # Uneven lacings with a second fine thread crossing the broad textile.
    first, last = ((.156, .298) if alien else (.207, .377))
    for i in range(9):
        phase = i*.407
        t = first+(last-first)*i/8
        path = []
        for k in range(24):
            a = tau*k/24
            p = _site(root, t+.008*sin(a+phase), a)
            path.append(p+V((cos(a), sin(a), 0))*.8)
        _loop(_WEAVE if i % 3 else (22, '574d41'), path, 2.35, V((0, 0, 1)))
    for side in (-1, 1):
        for j in range(3):
            path = []
            for k in range(15):
                t = k/14
                a = side*(t-.5)*2.5+pi*.5
                p = _site(root, first+.012+j*.051+.033*t, a)
                path.append(p+V((cos(a), sin(a), 0))*(3.25*sin(pi*t)**.58))
            _thread((22, '92836c') if j == 1 else _INK, path, .94, 5, .48)


def _orison_base():
    saddle = _loft(_INK, [
        (-204, -12, 4, 3), (-189, -6.6, 24, 20), (-162, 0, 32, 28),
        (-132, 4, 32, 27), (-92, 8, 30, 26), (-52, 12, 29, 22),
        (-16, 13, 31, 22), (14, 14, 32, 18), (60, 13, 29, 14),
        (103, 9, 26, 14), (167, 5, 22, 13), (219, 10, 18, 10),
        (283, 15, 11, 6), (341, 17, 3, 2)], sides=18)
    _wrapping(saddle, False)
    # The ivory mantle cups the wrist. Its two ridges part at the glass,
    # then join again around a small round window at the far end.
    mantle = _loft(_IVORY, [
        (-203, 14, 4, 2), (-189, 11, 25, 10), (-166, 11, 34, 15),
        (-148, 10, 32, 13), (-127, 10, 27, 9)], sides=20)
    _loft(_BRONZE, [(-194, -19, 8, 3), (-166, -31, 22, 8), (-141, -33, 21, 8),
                    (-111, -32, 17, 6), (-69, -27, 16, 5), (-31, -15, 9, 3)])
    pedestal = _loft(_IVORY, [
        (-53, 24, 13, 4), (-30, 28, 25, 12), (4, 24, 32, 9),
        (51, 16, 33, 11), (109, 10, 32, 14), (155, 7, 29, 13),
        (214, 11, 23, 11), (282, 15, 16, 7), (343, 17, 10, 6),
        (399, 20, 5, 3), (425, 22, 2, 1)], sides=20)
    for s in (-1, 1):
        _edge(_BRONZE, mantle, s, .07, .96, lambda t: .29+.66*sin(pi*t), 1.8)
        heel = _loft(_IVORY, [
            (-199, 12, 2, 3, 12), (-181, 6, 6, 15, 26), (-163, -1, 8, 23, 31),
            (-143, -12, 6, 18, 31), (-119, -24, 5, 8, 26), (-86, -29, 2, 3, 17)], s)
        _edge(_SILVER, heel, s, .03, .957, lambda t: .65-.97*t, 1.3)
        _edge(_PATINA, heel, s, .08, .932, lambda t: .31-1.02*t, 1.6)
        frond = _loft(_IVORY, [
            (-67, 18, 2, 3, 22), (-38, 28, 6, 12, 30), (-10, 41, 6, 13, 32),
            (16, 46, 6, 9, 33), (47, 38, 5, 7, 34), (87, 25, 6, 8, 33),
            (133, 16, 7, 10, 30), (186, 14, 6, 9, 26), (248, 16, 5, 7, 21),
            (315, 19, 4, 5, 17), (378, 21, 4, 4, 12), (423, 22, 3, 3, 9),
            (455, 23, 3, 3, 9), (478, 24, 3, 3, 6), (490, 25, 2, 2, 1)], s, 14)
        _edge(_BRONZE, frond, s, .02, .993, lambda t: .59+.50*sin(2*pi*t), 1.92, 62, 8)
        _edge(_SILVER, frond, s, .093, .98, lambda t: 1.3+.41*sin(2*pi*t), 1.16, 55)
        _edge(_TIDE, frond, s, .205, .893, lambda t: -.51+.16*sin(3*pi*t), 1.20, 46)
        _edge(_PATINA, pedestal, s, .043, .912, lambda t: -.37-.34*sin(t*pi), 1.33, 38)
        _edge(_BRONZE, pedestal, s, .13, .965, lambda t: 1.20+.15*cos(3*pi*t), 1.27, 45)
        # Scallop engraving. The spurs of silver grow out of the long inlay.
        for i in range(13):
            t = .268+i*.035
            _edge(_SILVER if i % 4 else _BRONZE, frond, s, t, t+.028,
                  lambda u: -.58+1.64*u+.08*sin(pi*u), .68, 7, 5)
        for i in range(4):
            t = .381+.071*i
            p = _site(frond, t, -.1 if s > 0 else pi+.1)
            _jewel(_BRONZE, p, (1.74, 2.7, 3.9), 9, 5)
            _jewel(_ICE, p+_X*(s*1.42), (.86, 1.46, 2.3), 8, 5)
    for i in range(7):
        a = i*.09
        _thread(_SILVER if i % 2 else _PATINA, [
            _site(pedestal, .35+t*.51, pi*.5+(a-.27)*sin(pi*t))
            for t in (j/21 for j in range(22))], .53, 5)
    _jewel(_BRONZE, V((0, 22, -423)), (9, 4.1, 10), 14, 8)
    _jewel(_TIDE, V((0, 25, -423)), (6, 2.1, 7.5), 12, 7)


def _drop(a, b):
    """Glass around an open centre. Both rims follow their own droplet outline.

    Angle a runs around the long silhouette, b around the bevel. Bank the
    window towards the eye so its opening survives foreshortening.
    """
    u = .5-.5*cos(a)
    v = .5+.5*cos(b)
    length = 70+220*u+v*(78*u-26)
    height = 58.5-24*max(0., (length-122)/220)**1.40-4*max(0., (111-length)/67)**2
    bank = .754+.105*sin(pi*u)
    across = V((-cos(bank), sin(bank), 0))
    normal = V((sin(bank), cos(bank), 0))
    w = (18.7+13.5*v)*sin(a)*(1+.431*cos(a))
    depth = sin(b)*(6.61-2.99*u+.51*cos(3*a))
    return V((0, height, -length))+across*w+normal*depth


def _orison_glass():
    # Glossy petrol facets, a milky edge and a luminous interior. There
    # is no sheet over the aperture and no hidden connection to the cuff.
    lagoon = (31, '198491')
    sea = (31, '46cbd2')
    pool = (28, '2aa8b6')
    bands = ((0, 2, lagoon), (2, 5, sea), (5, 7, pool), (7, 9, _ICE),
             (9, 12, lagoon), (12, 15, _TIDE), (15, 16, sea))
    angles = [tau*i/112 for i in range(112)]
    for first, last, mat in bands:
        rows = [[_drop(a, tau*j/16) for j in range(first, last+1)] for a in angles]
        _surface(mat, rows, loop=True)
    normal = V((.717, .697, 0))
    for b, mat, radius in ((.39, _SILVER, .81), (2.65, _ICE, .97), (4.46, pool, .94)):
        _loop(mat, [_drop(a, b) for a in angles], radius, normal, 5)
    # Fine branching light flows around the aperture. Forks follow the
    # bevel rather than cutting straight across the open water inside.
    for s in (-1, 1):
        def root(t):
            return 1.53+.46*sin(4.4*t-.3*s)+.169*sin(13*t+.8*s)

        _thread(_ICE, [_drop(s*a, root(a)) for a in (.048+(pi-.19)*i/60 for i in range(61))],
                1.06, 5, .84)
        for j in range(8):
            a = .219+.288*j+.038*sin(2*j+s)
            end = 2.61 if (j+(s>0)) % 2 else .41
            spread = .208+.081*sin(1.15*j)

            def fork(t):
                return _drop(s*(a+t*spread), root(a)*(1-t)+end*t+.121*sin(t*tau))

            _thread(_ICE, [fork(i/11) for i in range(12)], .72, 5, .78)
            _thread(_TIDE, [_drop(s*(a+spread*(.5+.73*t)),
                                  .5*(root(a)+end)+(.32 if end < 1 else -.32)*t)
                            for t in (i/7 for i in range(8))], .52, 5)
            if j % 2 == 0:
                _jewel(_ICE, fork(0.), (1.39, 1.32, 1.92), 8, 5)

    # A separate seed of light floats near the broad end of the opening.
    _loft(_TIDE, [(92, 60, 1.1, 1), (100, 60, 5, 5), (112, 60, 6.4, 6.4),
                  (124, 60, 4, 4), (147, 59, .52, .52)], sides=12, steps=3)
    _jewel(_ICE, V((1, 61, -109)), (6.2, 6.2, 8.2), 12, 7)
    for length in (104, 115):
        _loop(_SILVER, [V((6.7*cos(a), 60+6.7*sin(a), -length+2.2*sin(a)))
                        for a in (tau*j/16 for j in range(16))], .74, V((0, 0, 1)), 5)


def _orison():
    cuff(False)
    _orison_base()
    _orison_glass()


def _undertide_base():
    # The lower contour follows the arch over the fingers. The top falls
    # away below the returning wave, leaving daylight through its curl.
    spine = _loft(_INK, [
        (-211, -20, 2, 2), (-193, -14, 21, 17), (-166, -4, 25, 24),
        (-145, 1, 25, 26), (-105, 12, 23, 23), (-65, 20, 22, 21),
        (-32, 20, 24, 21), (-8, 16, 27, 27), (15, 23, 29, 26),
        (42, 44, 25, 23), (73, 57, 21, 17), (97, 63, 18, 15),
        (131, 68, 15, 12), (163, 68, 14, 12), (196, 62.3, 12, 13),
        (229, 56.3, 11, 16), (259, 44.5, 9, 14), (291, 23.8, 7, 13),
        (312, 3.4, 5, 10), (336, -33.2, 3.5, 5), (347, -54.3, 2.6, 4),
        (350, -60, 1.2, 1.1)], sides=20, steps=3)
    _wrapping(spine, True)
    for s in (-1, 1):
        # Nested, asymmetric bivalve plates behind the wrist.
        for i in range(5):
            l = -210+9*i
            plate = _loft(_SLATE if i % 2 == 0 else (29, '453e41'), [
                (l, -20+2*i, 1, 2, 6), (l+10, -15+3*i, 5, 12, 18),
                (l+23, -4+4*i, 6, 14, 23), (l+39, 7+4*i, 4, 10, 22),
                (l+55, 16+3*i, 1, 1, 16)], s, 10, 3)
            _edge(_BRONZE, plate, s, .12, .96, lambda t: -.71+1.60*t, 1.04, 12, 5)
        _edge(_PEARL, spine, s, .293, .97, lambda t: -.90-.27*sin(t*pi), 1.83, 56)
        _edge(_RESIN, spine, s, .305, .968, lambda t: -.53-.21*sin(t*pi), 1.52, 57)
        _edge(_EMBER, spine, s, .349, .926, lambda t: .233+.61*sin(4*t-1), 1.11, 42)
        # Porcelain margins overlap like a row of small gill covers. Draw
        # them on the curved shell itself to keep the underside clear.
        for j in range(11):
            a = .452+j*.0371
            rows = []
            for k in range(9):
                t = k/8
                row = []
                for h in range(5):
                    u = h/4
                    phi = -.65+u*1.81-.21*t
                    at = a+.032*u+.041*t-.011*sin(pi*u)
                    p = _site(spine, at, phi if s > 0 else pi-phi)
                    rise = (.42+2.39*sin(pi*u)**.72)*sin(.14+2.53*t)-.42
                    row.append(p+V((s*cos(phi), sin(phi), 0))*rise)
                rows.append(row)
            _surface(_SLATE if j % 3 else (29, '47424a'), rows, reverse=s>0)
            _thread(_PEARL if j % 3 == 2 else _BRONZE, rows[-1], .83, 5)
            _thread(_RESIN, [r[3] for r in rows], .71, 5)


# Inner and outer stations of a fan gathered at the wrist, then spread
# into a returning lip. Last two columns are the widths of the two edges.
_FAN = (
    (-46, 23, -63, 54, 28, 10), (-24, 28, -58, 74, 30, 11),
    (-7, 33, -46, 94, 29, 10), (7, 37, -28, 110, 27, 10),
    (18, 42, -3, 122, 26, 9), (28, 49, 22, 132, 25, 8.2),
    (38, 54, 47, 138, 24, 7.8), (47, 57, 70, 140, 22, 7),
    (58, 61, 90, 140.8, 21, 6.8), (73, 65, 106, 141, 19, 6.5),
    (91, 74, 121, 141.2, 17, 6.3), (109, 91, 131, 141, 13, 5),
    (126, 113, 139, 140.8, 9, 4.2), (145, 124.1, 145, 140.5, 6.4, 3.7))


def _wave_stations():
    yield from samples(_FAN, 8)
    # An elliptic spiral, broad enough to read from both banked wrists.
    for j in range(1, 57):
        a = 2.37*pi*j/56
        r = exp(-.207*a)
        inner = .51+.17*j/56
        dl, dy = 66*r*sin(a), 33.5*r*cos(a)
        yield (145+inner*dl, 107+inner*dy, 145+dl, 107+dy,
               1.2+5.2*r, .76+2.94*r)


def _wave(side):
    rows = []
    for j, (li, yi, lo, yo, wi, wo) in enumerate(_wave_stations()):
        # Each scallop thins towards its lip, with a groove between rays.
        valley = sin(pi*j/8)**2
        fan = min(1., max(0., (104-j)/38))
        row = []
        for k in range(8):
            v = k/7
            curl = sin(pi*v)
            r = v-(.038+.031*fan)*v**3*valley
            length = li+(lo-li)*r-4.9*fan*curl
            height = yi+(yo-yi)*r-1.88*fan*valley*v*v
            half = wi+(wo-wi)*r+(.069-.15*valley)*wi*curl
            row.append(V((side*half, height, -length)))
        rows.append(row)
    return rows


def _undertide_wave():
    left, right = _wave(-1), _wave(1)
    edge = (31, 'f8aa59')
    for rows, s in ((left, -1), (right, 1)):
        for low, high, mat in ((0, 1, (31, 'a64828')), (1, 6, _RESIN), (6, 7, edge)):
            _surface(mat, [row[low:high+1] for row in rows], reverse=s>0)
        for j in range(0, len(rows), 8):
            fan = max(0., 1.-max(0., j-80)/55)
            r = .54+1.32*fan
            # Moon-pale ribs taper into a bright translucent fringe. Between
            # them the light follows a finer set of bowed, orange gill rays.
            _thread(_PEARL, rows[j], r, 6, .54)
            if j+4 < len(rows):
                _thread(_EMBER if j % 16 else _DAWN, rows[j+4], .51+1.15*fan, 5, .60)
            if j < 96:
                _thread(edge, rows[j+2][2:], .73, 5, .52)
                _thread((31, '853d25'), rows[j+6][1:6], .84, 5, .63)
                p = rows[j][6]
                _jewel(_DAWN, p, (1.93, 1.61, 1.86), 8, 5)
        _thread(_PEARL, [row[-1] for row in rows], 1.13, 6, .75)
        _thread(_EMBER, [row[1] for row in rows[::2]], 1.11, 5, .86)
    # Close both banks along the rolled lip, throat and terminal of the curl.
    for k in (0, -1):
        _surface(edge if k else _INK, [[a[k], b[k]] for a, b in zip(left, right)], reverse=k==0)
        _surface(_RESIN, [[a, b] for a, b in zip(left[k], right[k])], reverse=k==-1)
    p = (left[-1][4]+right[-1][4])*.5
    _jewel(_DAWN, p, (3.42, 2.15, 2.32), 12, 7)


def _undertide():
    _undertide_base()
    _undertide_wave()
    carried_shell()


def build():
    """Append one local-space ornament per role without disturbing other batches."""
    previous = g.prefix
    try:
        g.set_group("ORISON")
        _orison()
        g.set_group("UNDERTIDE")
        _undertide()
    finally:
        g.set_group(previous)
