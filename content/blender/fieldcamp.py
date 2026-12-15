"""Rain shelter and ground finds in metres. The open eave faces -Z."""
from math import atan2, cos, exp, pi, sin, sqrt, tau
from random import Random

import geometry as g
from mathutils import Vector as V


_UP = V((0, 1, 0))
_X = V((1, 0, 0))
_Z = V((0, 0, 1))
_WAX = (22, '626347')
_SHADE = (22, '41432f')
_HEM = (22, '777355')
_WEB = (22, 'b28233')
_CORD = (22, '927047')
_TWINE = (22, 'c2a273')
_ASH = (19, '897966')
_GRAIN = (19, '534537')
_SPLIT = (19, 'ad9779')
_IRON = (2, '36312b')
_BRASS = (6, 'ac8045')
_HIDE = (22, '593b28')
_DARK = (22, '26231e')


def _grid(mat, rows, wrap=False, caps=False, flip=False, smooth=True, loop=False):
    """Row strips. Around a closed section the last edge shares its normals."""
    n = len(rows[0])
    pts = [p for row in rows for p in row]
    faces = []
    for offset in range(0, len(pts) if loop else len(pts)-n, n):
        for i in range(n if wrap else n-1):
            a, b = offset+i, offset+(i+1) % n
            faces.append((a, b, (b+n) % len(pts), (a+n) % len(pts)))
    if caps:
        faces.extend((tuple(reversed(range(n))), tuple(range(len(pts)-n, len(pts)))))
    g.geom(mat, pts, [f[::-1] for f in faces] if flip else faces, smooth)


def _basis(axis):
    u = axis.cross(_Z if abs(axis.z) < .9 else _UP).normalized()
    return u, axis.cross(u)


def _turned(mat, base, profile, sides=20, caps=True):
    rows = []
    for y, r in profile:
        rows.append([base + V((r*cos(tau*i/sides), y, -r*sin(tau*i/sides)))
                     for i in range(sides)])
    _grid(mat, rows, True, caps)


def _hoop(mat, center, axis, radius, wire, count=16, sides=5):
    u, v = _basis(axis)
    rows = []
    for i in range(count):
        a = tau*i/count
        radial = u*cos(a)+v*sin(a)
        rows.append([center + radial*(radius+wire*cos(tau*k/sides))
                     - axis*(wire*sin(tau*k/sides)) for k in range(sides)])
    _grid(mat, rows, True, loop=True)


def _piping(mat, path, radius, sides=5):
    """Sweep a closed binding with one shared cross section at the join."""
    normal = sum((p.cross(path[(j+1) % len(path)]) for j, p in enumerate(path)), V()).normalized()
    rows = []
    for j, p in enumerate(path):
        tangent = ((p-path[j-1]).normalized()+(path[(j+1) % len(path)]-p).normalized()).normalized()
        across = tangent.cross(normal).normalized()
        up = across.cross(tangent)
        rows.append([p+radius*(up*cos(i*tau/sides)+across*sin(i*tau/sides)) for i in range(sides)])
    _grid(mat, rows, True, loop=True)


def _line(mat, a, b, radius, sag, steps=10, sides=6):
    path = []
    for i in range(steps+1):
        t = i/steps
        path.append(a.lerp(b, t) - _UP*(4*t*(1-t)*sag))
    g.strand(mat, path, radius, sides)


def _branch(rng, a, b, r0, r1, bow, *, steps=11, sides=11, ground=False, marks=8, bark=False):
    """Salt-bleached timber with meandering splinters and an exposed end cut."""
    axis = (b-a).normalized()
    u, v = _basis(axis)
    phase = rng.uniform(0, tau)
    rows = []
    for i in range(steps+1):
        t = i/steps
        mid = a.lerp(b, t) + bow*sin(pi*t) + v*(.18*r0*sin(3*pi*t)*sin(pi*t))
        row = []
        for j in range(sides):
            angle = tau*j/sides+.144*sin(phase+5*t)
            radius = r0+(r1-r0)*t
            radius *= 1+.065*sin(3*angle+phase+t)+.039*sin(5*angle-4*t)+.037*cos(12*t)
            p = mid + (u*cos(angle)+v*sin(angle))*radius
            if i == steps:
                p += axis*(r1*(.23*cos(3*angle+phase)+.15*sin(2*angle)))
            if ground and not i:
                p.y = 0.
            row.append(p)
        rows.append(row)
    _grid((19,'604937') if bark else _ASH, rows, True)
    for end, sign in ((rows[0], -1), (rows[-1], 1)):
        c = sum(end, V())/sides
        inset = [c.lerp(p, .82)+axis*(sign*.001) for p in end]
        if ground and sign < 0:
            for p in inset:
                p.y = 0
        _grid(_GRAIN, [end, inset], True, flip=sign < 0)
        face = tuple(range(sides))
        g.geom((19,'bc8958') if bark else _SPLIT, inset, [face if sign > 0 else face[::-1]])
        if bark:
            # Broken growth rings in the cut, plus one radial split.
            for t in (.21,.42,.58,.73,.917):
                rings=[]
                for d in (-.013,.013):
                    rings.append([c.lerp(p,t+d+.025*sin(2*j+phase))+axis*(sign*.0016)
                                  for j,p in enumerate(inset)])
                _grid((19,'84522f'),rings,True,flip=sign>0)
            j=rng.randrange(sides)
            inside=c.lerp(inset[j],.21)
            g.geom(_GRAIN,[p+axis*(sign*.0021) for p in
                    (inside,inset[j],inset[j].lerp(inset[(j+1)%sides],.26))],
                   [(0,1,2) if sign>0 else (2,1,0)])
    if bark:
        for j in range(sides):
            width=rng.uniform(.18,.45)
            first=rng.randrange(max(1,steps//2))
            last=rng.randrange(max(first+1,steps-4),steps+1)
            flute=[]
            for i in range(first,last+1):
                p,q=rows[i][j],rows[i][(j+1)%sides]
                f=(i-first)/(last-first)
                m=.39+.14*sin(i*.78+j)
                h=max(.0005,.0047*sin(f*pi))
                peel=(q-p).cross(axis).normalized()
                flute.append([p.lerp(q,m-width)+peel*.0004,p.lerp(q,m)+peel*h,
                              p.lerp(q,m+width)+peel*.0008])
            _grid((19,rng.choice(('624f3e','5a4031','82694c','49392b'))),flute)
    for k in range(marks):
        j = (k*5+int(phase)) % sides
        start = rng.randrange(steps-1)
        length = rng.randint(2, steps-start)
        streak = []
        for i in range(length+1):
            row = rows[start+i]
            p, q = row[j], row[(j+1) % sides]
            across = .45+.13*sin(2*i+phase)
            w = .014+.26*sin(pi*i/length)
            d = (q-p).cross(axis).normalized()*(.0015 if 0 < i < length else -.0015)
            if ground and not (start+i):
                d.y = 0
            streak.append([p.lerp(q, across-w)+d, p.lerp(q, across+w)+d])
        _grid(_GRAIN if k % 3 else _SPLIT, streak)


def _lashing(p, axis, r, turns=4):
    """Spiralling turns, a crossing tuck and a short pair of frayed ends."""
    u, v = _basis(axis)
    path = []
    for i in range(12*turns+1):
        a = tau*i/12+.6
        h = .026*(i/12-turns*.5)+.003*sin(a*2)
        path.append(p+axis*h+(u*cos(a)+v*sin(a))*r)
    g.strand(_CORD, path, .0106, 6)
    for k in (-1, 1):
        q = p+v*(r+.008)
        path = [p+u*(k*r)-axis*.040, q+u*(k*.022)-axis*.019,
                q+v*.014-u*(k*.014)+axis*.028, p-u*(k*r)+axis*.049]
        g.strand(_TWINE if k > 0 else _CORD, path, .009, 6)
        end = q + V((.036*k, -.144+.042*k, -.038))
        loop = q+u*(k*.023)-_UP*.048
        g.strand(_CORD, [q, loop, end], [.011, .009, .007], 6)
        g.tube(_CORD, end.lerp(loop, .055), end-_UP*.003, .008, 6, .006)
        for n in range(3):
            g.tube(_TWINE, end, end+V(((n-1)*.006, -.016-.004*n, -.006)), .0021, 4, .0007)


def _ridge(u):
    return V((2.035*u, 2.46+.151*u-.103*(1-u*u), -.208+.045*u))


def _spar(u):
    # Offset towards the open eave, away from the steeper fall of the back.
    return _ridge(u)-V((0., .099+.022*u, .026))


def _fly(u, v):
    """Two spans meet on a bowed ridge. Each tie pulls a fan of folds into the wax."""
    p = _ridge(u)
    t = abs(v)
    if v < 0:
        end = V((2.105*u, 2.006-.235*u+.039*(1-u*u)-.215*max(0., 2*u-1)**2,
                 -1.430+.089*(1-u*u)))
        sag = .070+.024*sin(3*u+.7)
    else:
        end = V((2.119*u, .267+.046*u+.022*sin(4*u), 1.400-.070*(1-u*u)))
        sag = .060+.034*cos(4*u)
    p = p.lerp(end, t)
    p.y -= 4*t*(1-t)*sag
    p.x -= u*sin(pi*t)*.064
    # Low ridges in the bias of the cloth, stronger at the bunched corners.
    folds = .013*sin(14*u+4*v+.8*sin(10*v))+.0075*cos(31*u-7*v+sin(9*u))
    folds += .0039*sin(56*u+11*v+.9*cos(18*v))+.0041*cos(39*v-13*u)
    for side in (-1, 1):
        x = 2.04*(1-u*side)
        for y, scale in ((t*1.49, .041), ((1-t)*1.49, .026)):
            d = sqrt(x*x+y*y)
            angle = atan2(y, x)
            folds += scale*exp(-1.51*d)*min(1., 8*d)*(
                sin(13*angle+side+d*2.3)+.55*cos(23*angle+d))
    folds *= min(1., t*5.5)
    p.y += folds
    p.z += folds*(.73 if v > 0 else -.43)
    return p


def _frame(rng):
    # The raked fork and the short front staff are deliberately outside the opening.
    for side in (-1, 1):
        joint = _spar(side)
        foot = V((side*2.137, 0., (.302 if side < 0 else -.681)))
        tip = joint+(joint-foot).normalized()*(.198 if side < 0 else .275)
        _branch(rng, foot, tip, .089, .055, V((-.032*side, 0, .039)), ground=True)
        axis = (tip-foot).normalized()
        _lashing(joint, axis, .077)
        spur = foot.lerp(tip, .76)+V((-.031*side, 0, .030))
        _branch(rng, spur, joint+V((-.182*side, -.022, .002)), .050, .029,
                V((.034*side, .008, -.018)), steps=6, sides=8, marks=3)
        _branch(rng, foot.lerp(tip, .43)+V((-.027*side, 0, .036)),
                foot.lerp(tip, .48)+V((.099*side, .061, .092)), .038, .018,
                V((0, .016, 0)), steps=4, sides=7, marks=2)
        # The rear edge is raised clear of the wet ground.
        corner = _fly(side, 1)
        end = V((side*2.16, .449, 1.454))
        _branch(rng, V((side*2.08, 0., 1.354)), end, .046, .035, V((.009, 0, 0)),
                ground=True, steps=5, sides=8, marks=3)
        _lashing(corner+V((side*.014, 0, .023)), (end-V((side*2.08, 0., 1.354))).normalized(),
                 .049, 3)
        _line(_CORD, joint, corner, .011, .102)

    # Crossbeam follows the same arc as the cloth. The lamp hangs from this spar.
    spar = []
    for i in range(-17, 18):
        p = _spar(i/16)
        r = .048+.004*cos(i*1.7)
        spar.append([p+V((0, r*cos(j*tau/11), r*sin(j*tau/11))) for j in range(11)])
    _grid(_GRAIN, spar, True)
    g.geom(_SPLIT, spar[0], [tuple(reversed(range(11)))])
    g.geom(_SPLIT, spar[-1], [tuple(range(11))])
    corner = _fly(-1, -1)
    foot = V((-2.161, 0., -1.322))
    tip = corner+V((.013, .303, -.022))
    _branch(rng, foot, tip, .093, .058, V((.067, 0, .013)), ground=True, marks=13)
    _lashing(corner+_X*.026, (tip-foot).normalized(), .082)
    _line(_CORD, corner, _ridge(-1), .013, .072)
    # The low windward corner is tensioned down to a short driftwood peg.
    corner = _fly(1, -1)
    peg = V((2.163, .246, -1.452))
    _branch(rng, V((2.124, 0., -1.393)), peg+V((.018, .083, -.016)), .043, .034,
            V((0., 0., .012)), steps=4, sides=8, ground=True, marks=3)
    _lashing(peg, _UP, .046, 3)
    _line(_CORD, corner, peg, .012, .052)
    _line(_CORD, _ridge(1), corner, .011, .093)


def _canvas(rng):
    # A separate dark lining gives the thin fabric a readable edge from below.
    nx, front, back = 80, 26, 30
    top = [[_fly(i*2/nx-1, j/(front if j < 0 else back)) for i in range(nx+1)]
           for j in range(-front, back+1)]
    bottom = [[p-_UP*.013 for p in row] for row in top]
    _grid(_WAX, top, flip=True)
    _grid(_SHADE, bottom)
    for edge in (lambda a: a[0], lambda a: [row[-1] for row in a],
                 lambda a: a[-1][::-1], lambda a: [row[0] for row in a[::-1]]):
        upper, lower = edge(top), edge(bottom)
        _grid(_HEM, [upper, lower])
        g.strand(_HEM, upper, .009, 6)

    def sample(u, v):
        x = (u+1)*nx*.5
        y = front+v*(front if v < 0 else back)
        i, j = min(nx-1, int(x)), min(front+back-1, int(y))
        a, b = top[j][i:i+2]
        c, d = top[j+1][i:i+2]
        p = a.lerp(b, x-i).lerp(c.lerp(d, x-i), y-j)
        normal = (c+d-a-b).cross(b+d-a-c).normalized()
        return p, normal

    def tape(mat, uv, half, rise, sewn=False):
        # Work in cloth coordinates so the tape follows ridges and gathers.
        panels = []
        for u, v, du, dv in uv:
            row = []
            for s in (-1., 0., 1.):
                p, n = sample(u+du*s*half, v+dv*s*half)
                row.append(p+n*(rise-.002*abs(s)))
            panels.append(row)
        _grid(mat, panels, flip=True)
        if sewn:
            stitches, faces = [], []
            for side in (0, 2):
                for a, b in zip(panels, panels[1:]):
                    p, q = a[side].lerp(a[1], .08), b[side].lerp(b[1], .08)
                    across = (a[1]-a[0]).normalized()*.0013
                    n = (q-p).cross(across).normalized()
                    for j in range(2):
                        start = len(stitches)
                        for t, height in ((.03, -.0035), (.20, .0026), (.37, -.0035)):
                            c = p.lerp(q, .5*j+t)+n*height
                            stitches.extend((c-across, c+across))
                        for k in (start, start+2):
                            faces.append((k, k+2, k+3, k+1))
            g.geom(_TWINE, stitches, faces, True)
        return panels

    # Turned hems and the two sewn joins of the salvaged panels.
    for sign in (-1, 1):
        tape(_HEM, [(i*2/nx-1, sign*.982, 0, -1) for i in range(nx+1)], .018, .005, sign < 0)
        tape(_HEM, [(sign*.989, j/(front if j < 0 else back), 1, 0)
                    for j in range(-front, back+1)], .011, .005)
    for center in (-.49, .221):
        tape(_SHADE, [(center+.009*sin(4*j/back), j/(front if j < 0 else back), 1, 0)
                      for j in range(-front, back+1)], .0048, .004, True)

    # Ochre load tapes splay out of the high corner. A rolled brass eye
    # finishes the longest tape just above the dripping front lip.
    for sign in (-1, 1):
        for v in (-1, 0, 1):
            patch = []
            for k in range(6):
                t = k/5
                row = []
                for j in range(6):
                    u = sign*(1-(.005+.136*(1-t))*j/5)
                    p, n = sample(u, v+(-.177 if v == 1 else .177)*t)
                    row.append(p+n*.008)
                patch.append(row)
            _grid(_SHADE, patch, flip=(sign < 0) != (v == 1))
    strap = tape(_WEB, [(.584+.382*i/39, -1+i/39, 1, 0)
                        for i in range(40)], .024, .013, True)
    for edge in (0, 2):
        g.strand(_CORD, [row[edge] for row in strap], .0036, 5)
    tape(_WEB, [(-.976+.131*i/20, -1+i/20, 1, 0) for i in range(21)], .013, .012)
    for u, v in ((.598, -.974), (-.973, -.966), (.974, -.959),
                 (-.972, .971), (.972, .971), (.963, -.026), (-.973, -.026)):
        p, n = sample(u, v)
        p += n*.015
        _hoop(_BRASS, p, n, .021, .0055, 14)
        g.tube(_DARK, p-n*.035, p+n*.0006, .0185, 12)
        if u == .598:
            g.strand(_CORD, [p, p-_Z*.047-_UP*.019, p-_Z*.061-_UP*.118,
                             p-_Z*.058-_UP*.215], [.005, .005, .004, .0025], 5)
            end = p-_Z*.058-_UP*.215
            g.ellipsoid(_CORD, end, (.004, .003, .004), 7, 4)
            g.bead((10, 'a4a898'), end, .0052)
        else:
            corner = _fly(1 if u > 0 else -1, 0 if abs(v) < .1 else (1 if v > 0 else -1))
            g.strand(_CORD, [p-n*.025, p+n*.010, p.lerp(corner, .5)+n*.026, corner], .008, 6)
    # Water collects under the binding and around the lower eyelets.
    for i in range(17):
        u = rng.uniform(-.97, .98)
        p, _ = sample(u, -1)
        g.bead((10, '9caa9a'), p-_UP*.010, rng.uniform(.0036, .0085), rng.uniform(.012, .031))


def _lamp():
    # The handle, bail and crossbeam loop share a single hanging point.
    anchor = _spar(-.67)
    c = V((anchor.x, 1.116, anchor.z-.016))
    _hoop(_CORD, anchor, _X, .058, .010)
    _line(_CORD, anchor-_UP*.051, c+_UP*.589, .008, .002, 4)
    _hoop(_BRASS, c+_UP*.568, _Z, .023, .005, 13)
    handle = [c+V((.139*cos(pi*i/18), .377+.182*sin(pi*i/18), 0)) for i in range(19)]
    g.strand(_IRON, handle, .0068, 7)
    _turned(_IRON, c, ((0, .081), (.007, .103), (.024, .105), (.029, .098),
                      (.062, .092), (.080, .069), (.087, .072), (.094, .106)))
    _turned(_BRASS, c, ((.019, .105), (.025, .106), (.032, .101)))
    # The lower and upper mantle are honey-coloured with a hotter centre.
    _turned((7, 'ef932f'), c, ((.093, .059), (.113, .079), (.138, .087)), 18)
    _turned((7, 'ffd98c'), c, ((.138, .087), (.174, .092), (.215, .089),
                              (.254, .080), (.291, .071)), 18)
    _turned((7, 'fbb454'), c, ((.291, .071), (.315, .065), (.329, .064)), 18)
    _turned(_IRON, c, ((.318, .083), (.326, .104), (.338, .107), (.349, .101),
                       (.363, .065), (.392, .064), (.399, .079), (.408, .077),
                       (.423, .050), (.429, .034), (.442, .033)))
    for y, r in ((.095, .101), (.207, .118), (.331, .105), (.402, .078)):
        _hoop(_BRASS if y != .207 else _IRON, c+_UP*y, _UP, r, .005, 22)
    for i in range(8):
        a = tau*i/8+.36
        d = V((cos(a), 0, sin(a)))
        g.strand(_IRON, [c+_UP*y+d*r for y, r in ((.086, .093), (.124, .112),
                  (.184, .119), (.226, .118), (.302, .102), (.336, .095))], .0041, 5)
        g.tube(_DARK, c+d*.061+_UP*.377, c+d*.066+_UP*.377, .008, 7)
    for s in (-1, 1):
        path = [c+V((s*r, y, 0)) for r, y in ((.088, .034), (.133, .068),
                (.146, .156), (.141, .284), (.130, .376), (.076, .386))]
        g.strand(_IRON, path, .012, 7)
        g.tube(_BRASS, path[-2]-_X*.016, path[-2]+_X*.016, .014, 10)
    g.tube(_BRASS, c+V((.034, .055, -.077)), c+V((.041, .055, -.111)), .014, 11)


def _rounded(mat, c, profile, radius, sag=0.):
    """Soft rectangular sections with rolled corners and a little edge compression."""
    rows = []
    for y, w, d in profile:
        row = []
        for i in range(4):
            for j in range(5):
                a = (i+j/4)*pi*.5
                x = ((w-radius) if i in (0, 3) else (radius-w))+radius*cos(a)
                z = ((radius-d) if i < 2 else (d-radius))-radius*sin(a)
                row.append(c+V((x+sag*sin(32*y+z*6), y+sag*cos(5*a+8*y), z)))
        rows.append(row)
    _grid(mat, rows, True, True)
    return rows


def _pack():
    c = V((-1.172, .003, .365))
    sail = (19, 'ad9871')
    lid = (19, 'bca784')
    rows = _rounded(sail, c, ((.000, .316, .189), (.019, .353, .212),
                    (.067, .369, .223), (.253, .367, .216), (.334, .356, .212),
                    (.379, .351, .202)), .052, .003)
    flap = _rounded(lid, c, ((.329, .365, .224), (.347, .380, .232), (.393, .378, .230),
                    (.422, .360, .216), (.435, .313, .187)), .051, .003)
    for edge in (rows[1], flap[0], flap[3]):
        _piping(_HIDE, edge, .007, 6)
    # Turned leather corners and two long saddle straps.
    for side in (-1, 1):
        inset = c+_X*(.207*side)
        path = [(-.207, .012), (-.225, .046), (-.225, .207), (-.235, .350),
                (-.233, .403), (-.209, .433), (-.176, .444), (.176, .444),
                (.217, .432), (.233, .399), (.234, .344), (.221, .277), (.220, .043)]
        band = [[inset+V((dx, y, z)) for dx in (-.023, .023)] for z, y in path]
        _grid(_HIDE, band, flip=True)
        for edge in (0, 1):
            g.strand(_CORD, [row[edge] for row in band], .0035, 5)
        for x in (-.029, .029):
            g.box(_BRASS, inset+V((x, .292, -.242)), (.009, .074, .012))
        for y in (.255, .328):
            g.box(_BRASS, inset+V((0, y, -.242)), (.066, .009, .012))
        g.box(_BRASS, inset+V((0, .303, -.247)), (.007, .048, .009))
        for h in (.131, .167, .202):
            p = inset+V((0, h, -.225))
            g.tube(_DARK, p, p-_Z*.003, .0042, 7)
        for j in range(5):
            p = c+V((side*.294, .064+j*.057, -.222+.0014*j))
            g.tube(_BRASS, p+_Z*.006, p-_Z*.004, .005, 7)
        g.box(_HIDE, c+V((side*.114, .441, 0)), (.072, .014, .057))
    handle = [c+V((x, y, 0)) for x, y in ((-.125, .433), (-.098, .490), (-.076, .508),
              (.073, .508), (.101, .494), (.125, .433))]
    g.strand(_HIDE, handle, .015, 8)
    g.box(_IRON, c+V((0, .337, -.236)), (.091, .070, .015))
    g.box(_BRASS, c+V((0, .324, -.246)), (.057, .092, .014))
    g.box(_HIDE, c+V((0, .323, -.256)), (.034, .029, .009))
    g.box(_BRASS, c+V((0, .333, -.264)), (.037, .009, .014))


def _bed():
    wool = (22, '514537')
    tweed = (22, '73634c')
    c = V((1.199, .308, .577))
    # A rippled groundsheet with an uneven leading edge and turned binding.
    sheet = []
    for j in range(23):
        t = j/22
        row = []
        for k in range(13):
            u = k/6-1
            x = 1.187+.537*u+.022*cos(11*t+u)
            z = -.993+1.88*t+.059*sin(7*u+.3)*(1-t)**7
            y = .020+.005*cos(23*u+12*t)+.004*sin(35*t+5*u)
            y += abs(u)**5*(.016+.010*sin(27*t))+.026*(1-t)**12*(.8+.5*sin(9*u))
            row.append(V((x, y, z)))
        sheet.append(row)
    _grid(_HIDE, sheet, flip=True)
    _grid(_DARK, [[V((p.x, 0, p.z)) for p in row] for row in sheet])
    edge = sheet[0]+[row[-1] for row in sheet[1:]]+sheet[-1][-2::-1]+[row[0] for row in sheet[-2::-1]]
    _grid(_HIDE, [edge, [V((p.x, 0, p.z)) for p in edge]])
    _piping(_CORD, edge[:-1], .006)
    folded = _rounded(wool, c-_UP*.278, ((0, .481, .247), (.028, .538, .271),
                      (.074, .536, .266), (.108, .491, .231)), .097, .008)
    _piping(tweed, folded[2], .007, 6)

    def blanket(x, a):
        pinch = exp(-((abs(x)-.321)/.046)**2)
        radius = .213-.021*pinch+.007*sin(13*a+5*x)+.004*cos(21*a-18*x)
        radius -= .017*(abs(x)/.568)**12
        return c+V((x, .884*radius*cos(a)+.010*sin(6*x), radius*sin(a)))

    rows = [[blanket((j/26-.5)*1.136, tau*k/32) for k in range(32)] for j in range(27)]
    _grid(wool, rows, True, True)
    for side in (-1, 1):
        # Spiral of exposed blanket on both ends, raised nap at the selvage.
        path = []
        for j in range(77):
            a = tau*j/20
            r = .017+.172*j/76
            x = side*(.576+.002*sin(a*3))
            path.append(c+V((x, .876*r*cos(a)+.010*sin(6*x), r*sin(a))))
        g.strand(tweed, path, .0126, 5)
        band = []
        for dx in (-.034, -.028, .028, .034):
            row = []
            for i in range(32):
                a = tau*i/32
                p = blanket(.321*side+dx, a)
                row.append(p+V((0., cos(a), sin(a)))*.009)
            band.append(row)
        _grid(_HIDE, band, True)
        for loop in (band[0], band[-1]):
            _piping(_CORD, loop, .0036)
        buckle = c+V((.321*side, .023, -.204))
        for s in (-1, 1):
            g.box(_BRASS, buckle+_X*(s*.038), (.008, .083, .018))
            g.box(_BRASS, buckle+_UP*(s*.038), (.080, .008, .018))
    for a in (1.81, 4.56, 4.62):
        g.strand(tweed, [blanket(.565*(j/13-1), a+.024*sin(j*.63))
                         for j in range(27)], .005, 5)


def _tin():
    tin = (6, '888980')
    c = V((-1.572, 0, -.379))
    _turned(tin, c, ((0, .086), (.012, .094), (.023, .091), (.203, .097),
                    (.209, .102), (.215, .101), (.215, .094), (.204, .091),
                    (.020, .087), (.017, .080)), 22)
    _hoop(g.STEEL, c+_UP*.213, _UP, .099, .0055, 22)
    _hoop(_IRON, c+_UP*.016, _UP, .093, .0037, 20)
    path = [c+V((x, y, 0)) for x, y in ((.091, .165), (.135, .164), (.158, .148),
            (.163, .115), (.157, .085), (.129, .056), (.088, .050))]
    g.strand(tin, path, .008, 7)
    g.tube((10, '373128'), c+_UP*.110, c+_UP*.113, .089, 18)


def _wood(rng):
    # Driftwood arcs outward a little when wet. Leave bark on the back
    # and expose the broken heartwood under the two salvage bands.
    sticks=((-0.668,.562,.052,-.116,.063),(-.621,.677,.053,.002,.066),
            (-.546,.586,.056,.118,.056),(-.578,.648,.151,-.062,.064),
            (-.643,.545,.141,.059,.059),(-.496,.513,.227,-.011,.047))
    for i,(x0,x1,y,z,r) in enumerate(sticks):
        a=V((x0,y+.005*sin(i),z+.011*cos(i)))
        b=V((x1,y+.008*cos(i),z-.018*sin(i)))
        _branch(rng,a,b,r,r*.91,V((0.,-.003,.009*sin(i))),steps=12,sides=16,marks=14,bark=True)
        if i in (0,2,4,5):
            p=a.lerp(b,(.14,.5,.83,.5,.17,.58)[i])
            out=V((.098,.087,-.107 if i in (0,5) else .11))
            _branch(rng,p,p+out,r*.61,r*.26,_UP*.014,steps=6,sides=10,marks=4,bark=True)
        if i in (2,4,5):
            for j in range(9):
                p=a.lerp(b,rng.uniform(.36,.66))
                p+=V((0,r*(.54 if i!=5 else .81),r*(.69 if i!=5 else .36)))
                a0=rng.uniform(.36,1.33)
                drift=V((.029*cos(j),.019*sin(a0),.018*cos(a0)))
                g.strand((19,'59623d' if j%3 else '717148'),
                         [p,p+drift,p+drift*1.34+_X*.025],[.008,.006,.001],5)

    # The outside of both bindings follows the convex hull of the
    # six cross sections. It stays tight even against the smallest twig.
    for side in (-1,1):
        x=.303*side
        hull=[]
        for k in range(36):
            c,s=cos(tau*k/36),sin(tau*k/36)
            h=max((y-.127)*c+z*s+r*(.977-side*.051) for _,_,y,z,r in sticks)
            hull.append((c,s,h+.004))
        def wrap(u,a):
            c,s=cos(a),sin(a)
            r=min(h/(j*c+k*s) for j,k,h in hull if j*c+k*s>.15)
            return V((u+.014*s,.127+c*r,s*r))

        rows=[[wrap(x+du,tau*k/36) for k in range(36)] for du in (-.031,.031)]
        _grid((11,'c48324'),rows,True)
        for du in (-.028,-.019,.023,.029):
            path=[wrap(x+du,tau*k/36) for k in range(37)]
            _piping(_CORD if du<0 else _TWINE,path,.0039,6)
        center=wrap(x,0)
        g.box(_IRON,center+_UP*.007,(.077,.014,.038),.08)
        g.box(_BRASS,center+_UP*.016,(.054,.007,.023),.08)
        g.strand(_TWINE,[center+V((-.033,-.009,-.042)),center+V((.016,.024,-.027)),
                 center+V((.037,.012,0)),center+V((.022,.008,.023)),
                 center+V((-.045,.011,.046)),center+V((-.084,-.038,.093))],.0075,6)
        for j in range(4):
            p=center+V((-.084,-.038,.093))
            g.tube(_TWINE,p,p+V((-.018,-.027+.007*j,.009+j*.0018)),.002,5,.00052)


def _blade(mat, root, a, reach, high, arch, w, drift, count):
    """A folded, closed leaf with a raised keel and a curling tip."""
    outward = V((cos(a), 0., sin(a)))
    lateral = outward.cross(_UP)
    path = []
    for i in range(count+1):
        t = i/count
        path.append(root+outward*(reach*t**1.62)+_UP*(high*t+arch*sin(pi*t))
                    +lateral*(drift*t*t))
    rows = []
    for i, p in enumerate(path):
        t = i/count
        tangent = (path[min(count, i+1)]-path[max(0, i-1)]).normalized()
        width = w*(.031+.41*(1-t)+.76*sin(pi*t)**.77)
        d = (lateral+tangent.cross(lateral)*(.43*sin(t*4+a))).normalized()
        across = (d-tangent*d.dot(tangent)).normalized()*width
        keel = tangent.cross(across)
        rows.append([p+across, p+keel*.36, p-across, p-keel*.106])
    _grid(mat, rows, True, True, smooth=False)


def _fibre(rng):
    greens = ((19, '436237'), (19, '617d3a'), (19, '82994b'), (19, '34553a'))
    for i in range(21):
        a = i*2.39996
        t = i/20
        root = V((.044*cos(a), .023, .044*sin(a)))
        _blade(greens[i % 4], root, a, .447-.32*t+rng.uniform(-.05, .05),
               .102+.771*t, .19-.097*t, rng.uniform(.025, .044),
               rng.uniform(-.093, .093), 8)
    _turned(greens[0], V(), ((0, .079), (.038, .086), (.134, .042)), 10)
    flower = V((.054, .943, -.043))
    g.strand(greens[2], [V((0, .032, 0)), V((-.034, .367, .022)),
             V((.009, .723, .014)), flower], [.022, .016, .012, .011], 8)
    # Two ranks of silver tepals around a warm seed head.
    for i in range(15):
        a = (i % 9)*tau/(9 if i < 9 else 6)+(.23 if i < 9 else .61)
        outer = i < 9
        _blade((6, 'b6c9bc') if outer else (19, 'e4e7cd'), flower, a,
               .167 if outer else .091, (.072 if outer else .141)+.015*sin(a*3),
               -.010 if outer else .013, .036 if outer else .028, .022, 6)
    g.ellipsoid((6, 'd4aa59'), flower+_UP*.061, (.045, .065, .044), 10, 6)
    for i in range(6):
        d = V((cos(i*tau/6), 0, sin(i*tau/6)))
        p = flower+d*.043+_UP*(.116+.017*sin(i*4))
        g.tube(_TWINE, flower+_UP*.026, p, .0035, 5, .002, False)
        g.ellipsoid((19, 'f1e7bd'), p, (.008, .014, .008), 6, 4)


def _glass(rng):
    charcoal = (22, '27282a')
    nacre = (6, '675a47')
    amber = (7, 'f6a054')
    # The broken shell cradles an asymmetric, twisted lens. Alternating
    # reflective and luminous facets leave the edge visible in daylight.
    _turned(charcoal, V(), ((0, .174), (.023, .247), (.099, .288),
                            (.155, .246), (.182, .160)), 15)
    rows = []
    for y, x, r, twist in ((.087, -.028, .097, 0), (.211, -.032, .171, .09),
                           (.368, -.011, .198, .34), (.520, .033, .162, .57),
                           (.681, .066, .111, .79), (.797, .055, .053, .96),
                           (.851, .031, .012, 1.02)):
        row = []
        for j in range(12):
            a = j*tau/12+twist
            R = r*(1 if j % 2 else .84)
            row.append(V((x+R*cos(a), y, -.82*R*sin(a))))
        rows.append(row)
    for i in range(12):
        mat = (amber, (10, 'ad592d'), (7, 'ffce78'), (6, 'b77740'))[i % 4]
        _grid(mat, [[row[i], row[(i+1) % 12]] for row in rows], smooth=False)
        if i % 3 == 1:
            g.strand((7, 'ffdb93'), [row[i] for row in rows], .004, 5)
    g.geom(amber, rows[-1], [tuple(range(12))])
    for i in range(9):
        a = i*tau/9
        height = rng.uniform(.23, .47)+.10*max(0, -sin(a))
        outer, inner = [], []
        chip = rng.uniform(-.21, .21)
        for j, (r, t, w) in enumerate(((.209, .0, .35), (.306, .23, .343),
                                       (.337, .57, .288), (.303, .86, .219),
                                       (.268, 1., .107))):
            layer, lining = [], []
            for k in range(5):
                u = (k-2)/2
                b = a+u*w+.19*t
                d = V((cos(b), 0., -sin(b)))
                y = .054+height*t
                if j == 4:
                    y += height*(chip*u-.12*(k % 2))
                p = d*(r-.015*u*u+.02*sin(4*a)*t)+_UP*y
                layer.append(p)
                lining.append(p-d*(.011+.026*(1-t)))
            outer.append(layer)
            inner.append(lining)
        _grid((2, '323839') if i % 2 else charcoal, outer)
        _grid(nacre, inner, flip=True)
        _grid(nacre, [outer[-1], inner[-1]])
        for k in (0, -1):
            _grid(charcoal, [[r[k] for r in wall] for wall in (outer, inner)], flip=k==-1)
        g.strand(nacre, [row[2] for row in outer], [.014, .017, .013, .008, .003], 5)
        if i % 2:
            g.strand(amber, [row[1] for row in inner], .005, 4)


def _ring():
    # A low, ornamental halo. Each brass setting interrupts the light twice.
    cold = (8, '53bfb9')
    bronze = (6, '987345')
    patina = (2, '30423f')
    _turned(patina, V(), ((0., .721), (0., .757), (.010, .774), (.035, .780),
                         (.056, .766), (.064, .742), (.060, .722), (.036, .702),
                         (.009, .706), (0., .721)), 72, False)
    _turned(cold, V(), ((.063, .728), (.059, .717), (.049, .711)), 72, False)

    def arc(mat, angle, sweep, section, count):
        rows = []
        for i in range(count+1):
            a = angle+sweep*(i/count-.5)
            d = V((cos(a), 0., -sin(a)))
            rows.append([d*r+_UP*y for r, y in section])
        _grid(mat, rows, True, True, flip=True)

    for i in range(6):
        a = i*pi/3+.19
        arc(bronze, a, .094, ((.701, .027), (.777, .027), (.777, .050),
                              (.760, .068), (.716, .068), (.701, .050)), 4)
        arc(cold, a, .038, ((.719, .067), (.751, .067), (.742, .071), (.725, .071)), 3)
        for s in (-1, 1):
            arc(bronze, a+s*.083, .016, ((.716, .045), (.767, .045),
                                        (.759, .065), (.722, .066)), 2)
        arc((8, '358d89'), a+pi/6, .342, ((.752, .059), (.762, .056),
                                         (.761, .060), (.754, .064)), 6)


def build():
    """Append the shelter and four independent ground-centred finds."""
    previous = g.prefix
    try:
        g.set_group('CAMP_frame')
        _frame(Random(30471))
        g.set_group('CAMP_tarp')
        _canvas(Random(7209))
        g.set_group('CAMP_lamp')
        _lamp()
        g.set_group('CAMP_gear')
        _pack()
        _bed()
        _tin()
        g.set_group('CACHE_wood')
        _wood(Random(16530))
        g.set_group('CACHE_fibre')
        _fibre(Random(32094))
        g.set_group('CACHE_glass')
        _glass(Random(1837))
        g.set_group('CACHE_ring')
        _ring()
    finally:
        g.set_group(previous)
