"""A double-faced cedar and sailcloth windbreak. Y up, metres, ground origin."""
from math import atan2, cos, exp, pi, sin, tau
from random import Random

import geometry as g
from mathutils import Vector as V


_X, _Y, _Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
_BARK = (5, '42352a')
_RIND = (5, '594937')
_CHECK = (5, '302a24')
_CEDAR = (5, '876f56')
_SILVER = (5, 'a59478')
_SPLIT = (5, 'b5a486')
_TEAL = (3, '426e69')
_CHALK = (3, '6c9285')
_SAIL = (17, '636344')
_MOSS = (17, '51563c')
_KHAKI = (17, '807352')
_HEMP = (22, 'a48455')
_CORD = (22, '726047')
_FLAX = (22, 'c2ac7e')
_IRON = (2, '473b2f')


def _grid(mat, rows, wrap=False, caps=False, flip=False, smooth=True):
    n = len(rows[0])
    pts = [p for row in rows for p in row]
    faces = []
    for k in range(0, len(pts)-n, n):
        for i in range(n if wrap else n-1):
            a, b = k+i, k+(i+1) % n
            faces.append((a, b, b+n, a+n))
    if caps:
        faces.extend((tuple(reversed(range(n))), tuple(range(len(pts)-n, len(pts)))))
    # Preserve the first corner on reversal. Opposite diagonals on the
    # two faces of a gathered fold can put the lining through its surface.
    if flip:
        faces = [(f[0],)+f[:0:-1] for f in faces]
    g.geom(mat, pts, faces, smooth)


def _sample(rows, u, v):
    """Bilinear locations on the actual cloth or timber, including the selvedges."""
    a, b = u*(len(rows)-1), v*(len(rows[0])-1)
    i, j = min(int(a), len(rows)-2), min(int(b), len(rows[0])-2)
    p = rows[i][j].lerp(rows[i][j+1], b-j)
    q = rows[i+1][j].lerp(rows[i+1][j+1], b-j)
    return p.lerp(q, a-i)


def _timber(mat, stations, up, normal, crown=False, endgrain=False):
    """Split planks with a shallow irregular bevel, squared off at the ends."""
    rows = []
    for p, h, d, bevel in stations:
        rows.append([p+up*y+normal*z for y, z in (
            (bevel-h, -d), (h-bevel, -d), (h, bevel-d), (h, d-bevel),
            (h-bevel, d), (bevel-h, d), (-h, d-bevel), (-h, bevel-d))])
    if crown:
        # Leave the two high arrises, with a shallow worn trough between.
        carved = [r[:3]+[r[2].lerp(r[3], t)-up*.004 for t in (.021, .979)]+r[3:]
                  for r in rows]
        _grid(mat, carved, True, True, smooth=False)
    elif endgrain:
        _grid(mat, rows, True, smooth=False)
        for s, rim in ((-1, rows[0]), (1, rows[-1])):
            # The weathered cut retreats from the surrounding arris. Fit
            # shallow growth lines into that recess, inside the full width.
            c = sum(rim, V())/len(rim)
            n = _X*s
            inset = [p.lerp(c, .083)-n*.005 for p in rim]
            _grid(mat, [rim, inset], wrap=True, flip=s < 0, smooth=False)
            face = tuple(range(len(inset)))
            g.geom(_CEDAR if mat == _TEAL else mat, inset, [face if s > 0 else face[::-1]])
            h = (rim[1].y-rim[0].y)*.5
            for k in (-1, 0, 1):
                line = []
                for i in range(8):
                    t = i/7
                    z = .345*(t-.5)
                    y = h*(.31*k+.37*sin(3.7*t+12*c.y+k*.16)+.069*sin(15*t+k))
                    p = c+V((0, y, z))-n*(.0036 if i in range(1, 7) else .006)
                    line.append([p-_Y*.0018, p+_Y*.0018])
                _grid(_SPLIT if k == 0 else _RIND, line, flip=s < 0)
    else:
        _grid(mat, rows, True, True, smooth=False)
    return rows


def _fleck(mat, face, normal, u0, u1, v, half, rng, steps=6):
    # Narrow torn islands run with the grain. Bury their tips back into
    # the plank so the strips taper out on the curved face.
    rows = []
    for j in range(steps+1):
        t = j/steps
        u = u0+(u1-u0)*t
        mid = v+.21*half*sin(6*t+u0*9)
        r = half*(.07+.93*sin(t*pi)**.46)
        lift = .00145 if 0 < j < steps else -.0014
        rows.append([_sample(face, u, mid+s*r*rng.uniform(.46, 1.))
                     + normal*lift for s in (-1, 1)])
    _grid(mat, rows, flip=normal.z > 0)


def _woodgrain(rng, rows, side, painted, count):
    face = [[r[0], r[1]] if side < 0 else [r[5], r[4]] for r in rows]
    n = _Z*side
    for i in range(count):
        v = rng.uniform(.07, .93)
        start = rng.uniform(.009, .90)
        length = rng.uniform(.039, .34)
        if i % 6 == 0:
            start = .005 if i % 12 == 0 else .995-length
        half = rng.uniform(.009, .030)
        if painted and i % 3:
            mat = _SILVER if i % 2 else _CHALK
            half *= 2.48
        else:
            mat = rng.choice((_RIND, _CHECK, _SPLIT))
        _fleck(mat, face, n, start, min(.996, start+length), v,
               min(half, .77*min(v, 1-v)), rng)
    # A knot eye surrounded by the pale sweep of the fibres.
    u = rng.uniform(.25, .75)
    v = rng.uniform(.29, .71)
    for j in range(2):
        strips = []
        for i in range(13):
            t = i/12
            a = u+(t-.5)*(.127-.066*j)
            b = v+.041*sin(t*tau+.4)
            r = (.011+sin(pi*t)**1.35)*(.117-.044*j)
            lift = .0014+j*.0011 if 0 < i < 12 else -.0017
            strips.append([_sample(face, a, b+s*r)+n*lift for s in (-1, 1)])
        _grid(_RIND if j else _CEDAR, strips, flip=side > 0)
    return face


def _courses(rng):
    # Overlapping laps and full-depth cross-grain returns close all four
    # elevations. Keep the outer sawn arrises on the placement envelope.
    levels = (0., .160, .291, .453, .602, .795, .935, 1.137, 1.266, 1.438, 1.586, 1.65)
    planks = (_RIND, _TEAL, _SILVER, _CEDAR, _RIND, _SILVER, _CEDAR,
              _TEAL, _SILVER, _RIND, _CEDAR)

    def seam(i, t):
        if i == 0 or i == len(levels)-1:
            return levels[i]
        return levels[i]+.006*sin(6*t+2*i)+.004*cos(13*t+i)

    for k, mat in enumerate(planks):
        stations = []
        for j in range(13):
            t = j/12
            # End cuts meet on an edge. The lap widens away from the
            # cut so neighbouring boards never share a coplanar face.
            lap = .006 if 0 < j < 12 else 0.
            low = seam(k, t)-(lap if k else 0.)
            high = seam(k+1, t)+(lap if k+1 < len(planks) else 0.)
            z = .004*sin(8*t+k)
            depth = .242+.009*cos(7*t+3*k)+.006*sin(1.3*k)
            if k == len(planks)-1:
                depth = .325+.007*sin(8*t)
            p = V((2.4*t-1.2, (low+high)*.5, z))
            stations.append((p, (high-low)*.5, depth, rng.uniform(.007, .014)))
        rows = _timber(mat, stations, _Y, _Z, crown=k == len(planks)-1,
                       endgrain=k < len(planks)-1)
        if k < 7 or k == len(planks)-1:
            for s in (-1, 1):
                _woodgrain(rng, rows, s, mat == _TEAL, 18 if k < 4 else 8)
        if k == len(planks)-1:
            top = [[r[2], r[3]] for r in rows]
            for j in range(27):
                # Incised drying checks in the level crown.
                v = rng.uniform(.04, .96)
                a = rng.uniform(.005, .856)
                b = min(.998, a+rng.uniform(.075, .47))
                strip = []
                for i in range(7):
                    t = i/6
                    p = _sample(top, a+(b-a)*t, v+.007*sin(8*t+j))
                    p.y -= .0028 if 0 < i < 6 else .005
                    strip.append([p+_Z*(s*.0031*sin(.08+3*t)) for s in (-1, 1)])
                _grid(_CHECK if j % 3 else _SPLIT, strip)
    # Split end boards run across the width of the sill. The different
    # joint spacing makes both returns read as reclaimed stock.
    for s in (-1, 1):
        for j, (bottom, top) in enumerate(zip(levels, levels[1:])):
            stations = []
            for k in range(5):
                lap = .005 if 0 < k < 4 else 0.
                low, high = max(0., bottom-lap), min(1.65, top+lap)
                p = V((s*1.148, (low+high)*.5, .1875*k-.375))
                stations.append((p, (high-low)*.5, .045+.002*sin(k+j), .009))
            _timber((_RIND, _CEDAR, _SILVER, _TEAL)[(j+s) % 4], stations, _Y, -_X)


def _brace(rng, side):
    # A bowed salvage batten under each hanging hem.
    start = V((-.986, .485 if side < 0 else .157, side*.283))
    end = V((.985, .157 if side < 0 else .433, side*.282))
    along = (end-start).normalized()
    up = _Z.cross(along).normalized()
    stations = []
    for i in range(13):
        t = i/12
        p = start.lerp(end, t)+up*(.013*sin(pi*t))-_Z*(side*.009*sin(4*t))
        stations.append((p, .077+.005*sin(i*1.51), .034+.004*cos(i), .007))
    mat = _TEAL if side < 0 else _SILVER
    rows = _timber(mat, stations, up, _Z)
    face = _woodgrain(rng, rows, side, side < 0, 36)
    for u in (.07, .48, .941):
        for v in (.25, .71):
            p = _sample(face, u, v)
            g.tube(_IRON, p-_Z*(side*.006), p+_Z*(side*.005), .011, 8, .009)


def _axis(side, hand, y):
    x = .978+.022*sin(y*2.11+side*hand)+.008*cos(8*y+side)
    return V((hand*x, y, side*(.266+.007*sin(6*y+hand))))


def _post(rng, side, hand):
    # Almost a whole young trunk on one face, deeply stripped on the other.
    rows = []
    for j in range(14):
        t = j/13
        p = _axis(side, hand, 1.611*t)
        row = []
        for i in range(16):
            a = tau*i/16+.074*sin(7*t+side)
            r = .076-.015*t+.003*cos(13*t+hand)
            r += .004*sin(5*a+side*t)+.0027*cos(7*a-3*t)+.0016*sin(31*t+i)
            q = p+V((r*cos(a), 0., -r*sin(a)))
            if j == 13:
                q.y += .017*cos(3*a+side)+.006*sin(5*a)
            row.append(q)
        rows.append(row)
    _grid(_BARK, rows, wrap=True)
    g.geom(_CHECK, rows[0], [tuple(reversed(range(16)))])
    end = rows[-1]
    centre = sum(end, V())/16
    cut = [p.lerp(centre, .16)+_Y*.003 for p in end]
    _grid(_RIND, [end, cut], wrap=True)
    g.geom(_CEDAR, cut, [tuple(range(16))])

    # Long ridges throw real narrow shadows. Their ends feather back into
    # the grooves, with bare cedar showing under a few torn flakes.
    for j in range(22):
        i = (j*7+3) % 16
        start = rng.randrange(10)
        count = rng.randint(3, min(8, 13-start))
        ridge = []
        for k in range(count+1):
            row = rows[start+k]
            a, b = row[i], row[(i+1) % 16]
            d = (b-a).cross(_Y).normalized()
            t = k/count
            h = sin(pi*t)
            mid = .48+.122*sin(k*1.9+side)
            w = .029+.377*h
            ridge.append([a.lerp(b, mid-w)-d*.002,
                          a.lerp(b, mid)+d*(.009*h-.001),
                          a.lerp(b, mid+w)-d*.002])
        _grid((_RIND, _CHECK, _RIND, _CEDAR, _BARK)[j % 5], ridge, smooth=False)
    # Uneven old branch scars. The light cut is inset in a ring of bark.
    for y in (.187+.043*hand, 1.121-.071*side*hand):
        c = _axis(side, hand, y)
        d = V((.57*hand, .37, .61*side)).normalized()
        g.tube(_RIND, c+d*.046, c+d*.105, .037, 10, .019)
        g.tube(_CEDAR, c+d*.104, c+d*.106, .016, 10, .013)


def _lash(side, hand, eye, high):
    y = eye.y+(.034 if high else -.032)
    mat = _HEMP if (side == hand) != high else _CORD
    turns = 3 if (hand > 0) == high else 4
    r = .081-.007*y
    # Keep the turns aligned with the crooked staff, including the return
    # strand crossing over them on the side of the knot.
    path = []
    for i in range(12*turns+1):
        a = side*pi*.5+tau*i/12
        h = y+.017*(i/12-turns*.5)+.0025*sin(2*a+side)
        path.append(_axis(side, hand, h)+V((r*cos(a), 0, -r*sin(a))))
    g.strand(mat, path, .0072, 6)
    p = _axis(side, hand, y)
    q = p+V((-.039*hand, .004, side*(r-.005)))
    n = _Z*side
    g.strand(mat, [eye-n*.009, eye+n*.018, q+n*.008,
                   p+V((.025*hand, .015, side*r)), p+_X*(r*hand)], .0071, 6)
    for k in (-1, 1):
        a = q+V((.019*k, .028, 0))
        b = q+V((-.014*k, -.021, .005*side))
        tip = q+V((.027*k, -.106+.023*k*side, .003*side))
        g.strand(_HEMP if k > 0 else mat,
                 [a-n*.019, a, q+n*(.013+.004*k), b,
                  b.lerp(tip, .5)+_X*.005, tip], [.006, .008, .008, .007, .006, .004], 6)
        g.tube(mat, tip+_Y*.005, tip-_Y*.002, .0047, 6, .004)
        for j in (-1, 0, 1):
            g.tube(_FLAX if j == 0 else mat, tip,
                   tip+V((.007*j, -.014-.002*j, .004*k)), .0016, 4, .00046)


def _cloth_point(side, u, v):
    # Lower hems have different falls. The front is gathered at the left
    # foot, while the back has been hauled higher over the second batten.
    x = (2*u-1)*(.931-.055*sin(pi*v))+.014*side*sin(pi*u)
    if side < 0:
        low = .633+.231*u-.158*sin(pi*u)+.021*sin(12*u)
    else:
        low = 1.016-.366*u-.102*sin(pi*u)+.015*cos(14*u)
    high = 1.527-.048*sin(pi*u)+.012*sin(9*u+side)
    y = low+(high-low)*v+.007*cos(33*u+.4)*exp(-v*13)
    # Broad billow under the wet weight, then narrower radial pleats
    # pulled towards each tie and a few creases along the cloth bias.
    relief = .011*sin(pi*v)*sin(pi*u)+.007*sin(22*u+5*v+side)
    relief += .005*sin(35*u-8*v+1.2*sin(4*v))+.003*cos(41*v+16*u)
    for i in (0, 1):
        for j in (0, 1):
            dx, dy = 1.85*abs(u-i), (high-low)*abs(v-j)
            theta = atan2(dy, dx)
            r = (dx*dx+dy*dy)**.5
            relief += .032*min(1., r*14)*exp(-3.6*r)*(
                sin(12*theta+2*side+j+3*r)+.44*sin(19*theta+i))
    return V((x, y, side*(.301+relief)))


def _stitches(line, n, spacing, rng):
    # Interrupted hand stitching, both ends passing back through the hem.
    pts, faces = [], []
    for a, b in zip(line, line[1:]):
        d = b-a
        width = d.cross(n).normalized()*.0013
        along = d.normalized()
        count = max(1, round(d.length/spacing))
        for j in range(count):
            if rng.random() < .075:
                continue
            c = a.lerp(b, (j+rng.uniform(.38, .62))/count)
            half = along*min(d.length*.38/count, .007)+width*rng.uniform(-.8, .8)
            k = len(pts)
            for p in (c-half-n*.003, c+n*.0026, c+half-n*.003):
                pts.extend((p-width, p+width))
            faces.extend(((k, k+1, k+3, k+2), (k+2, k+3, k+5, k+4)))
    g.geom(_FLAX, pts, faces, True)


def _patch(rng, cloth, side, mat, u, v, w, h, skew):
    n = _Z*side
    patch = []
    for i in range(11):
        row = []
        for j in range(8):
            a, b = i/10, j/7
            x = u+w*(a+.024*sin(9*b+a)+skew*b)
            y = v+h*(b+.028*sin(11*a+b)-skew*a)
            relief = .004+.003*sin(pi*a)*sin(pi*b)+.0015*sin(5*j+i)
            row.append(_sample(cloth, x, y)+n*relief)
        patch.append(row)
    _grid(mat, patch, flip=side > 0)
    for outer, inner in ((0, 1), (-1, -2)):
        _stitches([a.lerp(b, .34) for a, b in zip(patch[outer], patch[inner])], n, .027, rng)
        _stitches([row[outer].lerp(row[inner], .39) for row in patch], n, .027, rng)
    # The sides of the repair curl under rather than ending in a paper-thin edge.
    edge = _perimeter(patch)
    _grid(_MOSS, [edge, [p-n*.009 for p in edge]], wrap=True, flip=side > 0)


def _perimeter(rows):
    return ([r[0] for r in rows]+rows[-1][1:]+[r[-1] for r in rows[-2::-1]]
            +rows[0][-2:0:-1])


def _canvas(rng, side):
    n = _Z*side
    cloth = [[_cloth_point(side, i/40, j/22) for j in range(23)] for i in range(41)]
    _grid(_SAIL if side < 0 else _MOSS, cloth, flip=side > 0)
    _grid(_MOSS, [[p-n*.006 for p in row] for row in cloth], flip=side < 0)
    edge = _perimeter(cloth)
    _grid(_KHAKI, [edge, [p-n*.006 for p in edge]], wrap=True, flip=side > 0)

    # The roll of the lower hem catches the wind. Sparse tags of broken
    # warp remain near old repairs, leaving most of the edge intact.
    for j in (0, -1):
        turn = 1 if j == 0 else -2
        tape = [[r[j]+n*.001, r[j].lerp(r[turn], .43)+n*.005,
                 r[j].lerp(r[turn], .84)+n*.001] for r in cloth]
        _grid(_KHAKI if j == 0 else _MOSS, tape, flip=(side > 0) == (j == 0))
        if j == 0:
            _stitches([r[1] for r in tape], n, .029, rng)
            g.strand(_CORD, [r[0] for r in tape], .0044, 5)
    for i in (0, 11 if side < 0 else 16, 29 if side < 0 else 31, 40):
        k = i+1 if i == 0 else i-1
        seam = [[a+n*.003, a.lerp(b, .46)+n*.0018] for a, b in zip(cloth[i], cloth[k])]
        _grid(_MOSS if side < 0 else _SAIL, seam, flip=(side > 0) != (i == 0))
        if i not in (0, 40):
            _stitches([a.lerp(b, .51) for a, b in seam], n, .032, rng)

    if side < 0:
        _patch(rng, cloth, side, _MOSS, .624, .471, .245, .357, -.085)
        _patch(rng, cloth, side, _KHAKI, .147, .145, .115, .186, .18)
    else:
        _patch(rng, cloth, side, _SAIL, .084, .259, .231, .372, .066)
        _patch(rng, cloth, side, _KHAKI, .691, .148, .157, .166, -.237)

    for u in ((.096, .147, .54, .808) if side < 0 else (.232, .706, .936)):
        for j in range(rng.randint(3, 6)):
            p = _sample(cloth, u+rng.uniform(-.024, .024), 0)
            length = rng.uniform(.019, .073)
            drift = rng.uniform(-.018, .018)
            path = [p+_Y*.003-n*.003, p+V((drift*.31, -length*.33, side*.004)),
                    p+V((drift, -length*.77, side*.007)),
                    p+V((drift-.004, -length, side*.004))]
            g.strand(_FLAX if j == 1 else _KHAKI, path, [.0025, .0022, .0016, .0005], 4)

    # Local reinforcements sit directly under the cord at each pull point.
    for hand in (-1, 1):
        for high in (False, True):
            u, v = (1+hand)/2, float(high)
            tab = []
            for j in range(5):
                t = j/4
                y = v+(.14 if not high else -.14)*t
                tab.append([_sample(cloth, u-hand*(.092-.075*t)*k/4, y)+n*.006
                            for k in range(5)])
            _grid(_KHAKI, tab, flip=(side*hand > 0) != high)
            p = _sample(cloth, u-hand*.021, v+(-.04 if high else .04))
            g.tube(_IRON, p-n*.005, p+n*.010, .017, 12)
            g.tube(_CHECK, p+n*.009, p+n*.012, .010, 10)
            _lash(side, hand, p, high)


def build():
    """Append one complete windbreak to the island geometry batches."""
    previous = g.prefix
    rng = Random(87451)
    try:
        g.set_group('BREAK')
        _courses(rng)
        for side in (-1, 1):
            _brace(rng, side)
            for hand in (-1, 1):
                _post(rng, side, hand)
            _canvas(rng, side)
    finally:
        g.set_group(previous)
